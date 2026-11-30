#include "PursuitGroupSubsystem.h"
#include "SDTAIController.h"
#include "NavigationSystem.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Character.h"
#include "DrawDebugHelpers.h"

void UPursuitGroupSubsystem::Tick(float DeltaTime)
{
	if (PursuitGroup.IsEmpty())
	{
		return;
	}

	// Prune any invalid controllers
	for (auto It = PursuitGroup.CreateIterator(); It; ++It)
	{
		if (!IsValid(It->Get()))
		{
			It.RemoveCurrent();
		}
	}

	if (PursuitGroup.IsEmpty())
	{
		DissolveGroup();
		return;
	}

	UpdateGroupLineOfSightAndLKP(DeltaTime);

	TimeSinceLastTargetUpdate += DeltaTime;
	if (TimeSinceLastTargetUpdate >= TargetUpdateInterval)
	{
		TimeSinceLastTargetUpdate = 0.f;
		ComputeAndAssignFlankingTargets();
	}

	DrawGroupDebug();
}

TStatId UPursuitGroupSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UPursuitGroupSubsystem, STATGROUP_Tickables);
}

void UPursuitGroupSubsystem::AddAgent(ASDTAIController* Controller)
{
	if (!IsValid(Controller))
	{
		return;
	}

	PursuitGroup.Add(Controller);
	TimeSinceLastGroupLoS = 0.f;

	if (!bHasValidLKP)
	{
		if (ACharacter* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0))
		{
			SharedLKP = Player->GetActorLocation();
			SharedPlayerVelocity = Player->GetVelocity();
			bHasValidLKP = true;
		}
	}

	AssignedTargets.Add(Controller, SharedLKP);
	ComputeAndAssignFlankingTargets();
}

void UPursuitGroupSubsystem::DissolveGroup()
{
	if (PursuitGroup.IsEmpty() && AssignedTargets.IsEmpty())
	{
		return;
	}

	TArray<TObjectPtr<ASDTAIController>> Members = PursuitGroup.Array();
	PursuitGroup.Empty();
	AssignedTargets.Empty();
	TimeSinceLastGroupLoS = 0.f;
	TimeSinceLastTargetUpdate = 0.f;
	bHasValidLKP = false;

	for (ASDTAIController* Controller : Members)
	{
		if (IsValid(Controller))
		{
			Controller->ResetToCollect();
		}
	}
}

bool UPursuitGroupSubsystem::IsAgentInGroup(const ASDTAIController* Controller) const
{
	return PursuitGroup.Contains(Controller);
}

FVector UPursuitGroupSubsystem::GetAssignedPursuitLocation(const ASDTAIController* Controller) const
{
	if (const FVector* FoundTarget = AssignedTargets.Find(Controller))
	{
		return *FoundTarget;
	}
	return SharedLKP;
}

void UPursuitGroupSubsystem::UpdateGroupLineOfSightAndLKP(float DeltaTime)
{
	bool bAnyMemberHasLoS = false;
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);

	for (ASDTAIController* Controller : PursuitGroup)
	{
		if (IsValid(Controller) && Controller->HasLoSOnPlayer())
		{
			bAnyMemberHasLoS = true;
			break;
		}
	}

	if (bAnyMemberHasLoS && Player)
	{
		TimeSinceLastGroupLoS = 0.f;
		SharedLKP = Player->GetActorLocation();
		SharedPlayerVelocity = Player->GetVelocity();
		bHasValidLKP = true;

		if (SharedPlayerVelocity.Size2D() > 50.f)
		{
			const FVector TargetDir = SharedPlayerVelocity.GetSafeNormal2D();
			LastValidForwardDir = FMath::VInterpTo(LastValidForwardDir, TargetDir, DeltaTime, 5.f).GetSafeNormal2D();
		}
	}
	else
	{
		TimeSinceLastGroupLoS += DeltaTime;

		// Display countdown until total loss of player dissolves the group
		if (Player)
		{
			FString TimerText = FString::Printf(TEXT("Group LoS Lost: %.1fs / %.1fs"), TimeSinceLastGroupLoS, GroupNoLoSTimeout);
			DrawDebugString(GetWorld(), Player->GetActorLocation() + FVector(0.f, 0.f, 110.f), TimerText, nullptr, FColor::Yellow, 0.f, true);
		}

		if (bHasValidLKP && !SharedPlayerVelocity.IsNearlyZero(10.f) && TimeSinceLastGroupLoS < 1.5f)
		{
			UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			FVector PredictedStep = SharedLKP + SharedPlayerVelocity.GetSafeNormal2D() * (SharedPlayerVelocity.Size2D() * 0.5f * DeltaTime);
			FVector HitLocation;

			if (NavSys && !NavSys->NavigationRaycast(GetWorld(), SharedLKP, PredictedStep, HitLocation))
			{
				SharedLKP = PredictedStep;
			}
		}

		if (TimeSinceLastGroupLoS >= GroupNoLoSTimeout)
		{
			DissolveGroup();
		}
	}
}

void UPursuitGroupSubsystem::ComputeAndAssignFlankingTargets()
{
	if (!bHasValidLKP || PursuitGroup.IsEmpty())
	{
		return;
	}

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	TArray<ASDTAIController*> UnassignedAgents;
	for (ASDTAIController* Controller : PursuitGroup)
	{
		if (IsValid(Controller) && Controller->GetPawn())
		{
			UnassignedAgents.Add(Controller);
		}
	}

	if (UnassignedAgents.IsEmpty())
	{
		return;
	}

	AssignedTargets.Empty();

	if (!NavSys)
	{
		for (ASDTAIController* Agent : UnassignedAgents)
		{
			AssignedTargets.Add(Agent, SharedLKP);
		}
		return;
	}

	// 1. Build candidate points: Slot 0 is always SharedLKP (only the single closest agent gets this)
	struct FFlankPoint
	{
		FVector Location;
		float PriorityCost; // Lower = more important (closer to player)
	};

	TArray<FFlankPoint> CandidatePoints;
	CandidatePoints.Add({ SharedLKP, 0.f });

	const FVector ForwardDir = LastValidForwardDir.IsNearlyZero() ? FVector::ForwardVector : LastValidForwardDir;
	constexpr int32 NumRays = 16;
	const float MinSpacingSq = FMath::Square(MinPointSpacing);

	auto TryAddPoint = [&](const FVector& Point, float ForwardAlignment)
		{
			for (const FFlankPoint& Existing : CandidatePoints)
			{
				if (FVector::DistSquared2D(Existing.Location, Point) < MinSpacingSq)
				{
					return;
				}
			}

			// Closest points to the player are highest priority; small forward bonus favors blocking escape direction
			const float DistToLKP = FVector::Dist2D(SharedLKP, Point);
			const float PriorityCost = DistToLKP - (ForwardAlignment * 60.f);
			CandidatePoints.Add({ Point, PriorityCost });
		};

	for (int32 i = 0; i < NumRays; ++i)
	{
		const float AngleDeg = i * (360.f / NumRays);
		const FVector RayDir = ForwardDir.RotateAngleAxis(AngleDeg, FVector::UpVector);
		const FVector DesiredEnd = SharedLKP + RayDir * FlankSearchRadius;
		FVector HitLocation = DesiredEnd;

		const bool bHitWall = NavSys->NavigationRaycast(GetWorld(), SharedLKP, DesiredEnd, HitLocation);
		const FVector MaxValidPoint = bHitWall ? (HitLocation - RayDir * 55.f) : DesiredEnd;
		const float OpenDepth = FVector::Dist2D(SharedLKP, MaxValidPoint);

		if (OpenDepth < MinValidCorridorDepth)
		{
			continue;
		}

		const float ForwardAlignment = FVector::DotProduct(RayDir, ForwardDir);

		// Inner ring point (closer to the player)
		const float InnerDist = FMath::Min(InnerRingRadius, OpenDepth);
		if (InnerDist >= MinValidCorridorDepth)
		{
			TryAddPoint(SharedLKP + RayDir * InnerDist, ForwardAlignment);
		}

		// Outer ring point (further down the corridor)
		if (OpenDepth > InnerRingRadius + MinPointSpacing)
		{
			TryAddPoint(MaxValidPoint, ForwardAlignment);
		}
	}

	// 2. Sort candidate points from most important (closest to player) to least important
	CandidatePoints.Sort([](const FFlankPoint& A, const FFlankPoint& B)
		{
			return A.PriorityCost < B.PriorityCost;
		});

	// 3. Fill points in priority order, always assigning the closest available agent
	for (const FFlankPoint& Point : CandidatePoints)
	{
		if (UnassignedAgents.IsEmpty())
		{
			break;
		}

		int32 ClosestAgentIdx = -1;
		float ClosestDistSq = FLT_MAX;

		for (int32 i = 0; i < UnassignedAgents.Num(); ++i)
		{
			const float DistSq = FVector::DistSquared2D(UnassignedAgents[i]->GetPawn()->GetActorLocation(), Point.Location);
			if (DistSq < ClosestDistSq)
			{
				ClosestDistSq = DistSq;
				ClosestAgentIdx = i;
			}
		}

		if (ClosestAgentIdx != -1)
		{
			ASDTAIController* ChosenAgent = UnassignedAgents[ClosestAgentIdx];
			UnassignedAgents.RemoveAtSwap(ClosestAgentIdx);
			AssignedTargets.Add(ChosenAgent, Point.Location);
		}
	}

	// Overflow fallback if there are more agents than valid points
	for (ASDTAIController* RemainingAgent : UnassignedAgents)
	{
		AssignedTargets.Add(RemainingAgent, SharedLKP);
	}
}

void UPursuitGroupSubsystem::DrawGroupDebug() const
{
	if (bHasValidLKP)
	{
		DrawDebugSphere(GetWorld(), SharedLKP + FVector(0.f, 0.f, 40.f), 30.f, 12, FColor::Magenta, false, 0.f);
	}

	for (ASDTAIController* Controller : PursuitGroup)
	{
		if (!IsValid(Controller) || !Controller->GetPawn())
		{
			continue;
		}

		Controller->DrawPursuitIndicator();

		if (const FVector* TargetLoc = AssignedTargets.Find(Controller))
		{
			DrawDebugSphere(GetWorld(), *TargetLoc + FVector(0.f, 0.f, 25.f), 20.f, 8, FColor::Cyan, false, 0.f);
			DrawDebugLine(GetWorld(), Controller->GetPawn()->GetActorLocation(), *TargetLoc, FColor::Cyan, false, 0.f, 0, 1.5f);
		}
	}
}