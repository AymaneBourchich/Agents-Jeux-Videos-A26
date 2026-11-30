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

	PruneInvalidMembers();
	if (PursuitGroup.IsEmpty())
	{
		DissolveGroup();
		return;
	}

	UpdateGroupLineOfSightAndLKP(DeltaTime);
	UpdateFormationIfNeeded(DeltaTime);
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

	AssignedTargets.FindOrAdd(Controller) = SharedLKP;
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
	PrimaryChaser.Reset();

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

bool UPursuitGroupSubsystem::IsPrimaryChaser(const ASDTAIController* Controller) const
{
	return PrimaryChaser.IsValid() && PrimaryChaser.Get() == Controller;
}

FVector UPursuitGroupSubsystem::GetAssignedPursuitLocation(const ASDTAIController* Controller) const
{
	if (IsPrimaryChaser(Controller))
	{
		return SharedLKP;
	}

	if (const FVector* FoundTarget = AssignedTargets.Find(Controller))
	{
		return *FoundTarget;
	}
	return SharedLKP;
}

void UPursuitGroupSubsystem::PruneInvalidMembers()
{
	for (auto It = PursuitGroup.CreateIterator(); It; ++It)
	{
		if (!IsValid(It->Get()))
		{
			It.RemoveCurrent();
		}
	}
}

bool UPursuitGroupSubsystem::HasAnyMemberLoS() const
{
	for (ASDTAIController* Controller : PursuitGroup)
	{
		if (IsValid(Controller) && Controller->HasLoSOnPlayer())
		{
			return true;
		}
	}
	return false;
}

void UPursuitGroupSubsystem::UpdateGroupLineOfSightAndLKP(float DeltaTime)
{
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);

	if (HasAnyMemberLoS() && Player)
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
		return;
	}

	TimeSinceLastGroupLoS += DeltaTime;

	if (Player)
	{
		const FString TimerText = FString::Printf(TEXT("Group LoS Lost: %.1fs / %.1fs"), TimeSinceLastGroupLoS, GroupNoLoSTimeout);
		DrawDebugString(GetWorld(), Player->GetActorLocation() + FVector(0.f, 0.f, 110.f), TimerText, nullptr, FColor::Yellow, 0.f, true);
	}

	ExtrapolateLKP(DeltaTime);

	if (TimeSinceLastGroupLoS >= GroupNoLoSTimeout)
	{
		DissolveGroup();
	}
}

void UPursuitGroupSubsystem::ExtrapolateLKP(float DeltaTime)
{
	if (!bHasValidLKP || SharedPlayerVelocity.IsNearlyZero(10.f) || TimeSinceLastGroupLoS >= 1.5f)
	{
		return;
	}

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!NavSys)
	{
		return;
	}

	const FVector PredictedStep = SharedLKP + SharedPlayerVelocity.GetSafeNormal2D() * (SharedPlayerVelocity.Size2D() * 0.5f * DeltaTime);
	FVector HitLocation;
	if (!NavSys->NavigationRaycast(GetWorld(), SharedLKP, PredictedStep, HitLocation))
	{
		SharedLKP = PredictedStep;
	}
}

void UPursuitGroupSubsystem::UpdateFormationIfNeeded(float DeltaTime)
{
	TimeSinceLastTargetUpdate += DeltaTime;
	if (TimeSinceLastTargetUpdate >= TargetUpdateInterval)
	{
		TimeSinceLastTargetUpdate = 0.f;
		ComputeAndAssignFlankingTargets();
	}
}

void UPursuitGroupSubsystem::ComputeAndAssignFlankingTargets()
{
	if (!bHasValidLKP || PursuitGroup.IsEmpty())
	{
		return;
	}

	TArray<ASDTAIController*> UnassignedAgents = GatherValidMembers();
	if (UnassignedAgents.IsEmpty())
	{
		return;
	}

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FVector NavLKP;
	if (!NavSys || !ProjectLKPToNavMesh(NavSys, NavLKP))
	{
		return; // Keep previous formation while player is mid-air or off NavMesh
	}

	TArray<FFlankPoint> Candidates = BuildFlankCandidates(NavSys, NavLKP);
	if (Candidates.Num() <= 1 && UnassignedAgents.Num() > 1)
	{
		return; // Preserve current formation rather than collapsing everyone onto the player
	}

	AssignedTargets.Empty();
	AssignClosestAgentsToCandidates(Candidates, UnassignedAgents);
}

TArray<ASDTAIController*> UPursuitGroupSubsystem::GatherValidMembers() const
{
	TArray<ASDTAIController*> Members;
	for (ASDTAIController* Controller : PursuitGroup)
	{
		if (IsValid(Controller) && Controller->GetPawn())
		{
			Members.Add(Controller);
		}
	}
	return Members;
}

bool UPursuitGroupSubsystem::ProjectLKPToNavMesh(UNavigationSystemV1* NavSys, FVector& OutNavLKP) const
{
	FNavLocation ProjectedLocation;
	const FVector SearchExtent(200.f, 200.f, 300.f);
	if (NavSys->ProjectPointToNavigation(SharedLKP, ProjectedLocation, SearchExtent))
	{
		OutNavLKP = ProjectedLocation.Location;
		return true;
	}
	return false;
}

TArray<UPursuitGroupSubsystem::FFlankPoint> UPursuitGroupSubsystem::BuildFlankCandidates(UNavigationSystemV1* NavSys, const FVector& NavLKP) const
{
	TArray<FFlankPoint> Candidates;
	Candidates.Add({ NavLKP, 0.f });

	const FVector ForwardDir = LastValidForwardDir.IsNearlyZero() ? FVector::ForwardVector : LastValidForwardDir;
	constexpr int32 NumRays = 16;
	const float MinSpacingSq = FMath::Square(MinPointSpacing);

	auto TryAddPoint = [&](const FVector& Point, float ForwardAlignment)
		{
			for (const FFlankPoint& Existing : Candidates)
			{
				if (FVector::DistSquared2D(Existing.Location, Point) < MinSpacingSq)
				{
					return;
				}
			}

			const float PriorityCost = FVector::Dist2D(NavLKP, Point) - (ForwardAlignment * 60.f);
			Candidates.Add({ Point, PriorityCost });
		};

	for (int32 i = 0; i < NumRays; ++i)
	{
		const FVector RayDir = ForwardDir.RotateAngleAxis(i * (360.f / NumRays), FVector::UpVector);
		const FVector DesiredEnd = NavLKP + RayDir * FlankSearchRadius;
		FVector HitLocation = DesiredEnd;

		const bool bHitWall = NavSys->NavigationRaycast(GetWorld(), NavLKP, DesiredEnd, HitLocation);
		const FVector MaxValidPoint = bHitWall ? (HitLocation - RayDir * 55.f) : DesiredEnd;
		const float OpenDepth = FVector::Dist2D(NavLKP, MaxValidPoint);

		if (OpenDepth < MinValidCorridorDepth)
		{
			continue;
		}

		const float ForwardAlignment = FVector::DotProduct(RayDir, ForwardDir);
		const float InnerDist = FMath::Min(InnerRingRadius, OpenDepth);
		if (InnerDist >= MinValidCorridorDepth)
		{
			TryAddPoint(NavLKP + RayDir * InnerDist, ForwardAlignment);
		}

		if (OpenDepth > InnerRingRadius + MinPointSpacing)
		{
			TryAddPoint(MaxValidPoint, ForwardAlignment);
		}
	}

	Candidates.Sort([](const FFlankPoint& A, const FFlankPoint& B)
		{
			return A.PriorityCost < B.PriorityCost;
		});

	return Candidates;
}

void UPursuitGroupSubsystem::AssignClosestAgentsToCandidates(const TArray<FFlankPoint>& Candidates, TArray<ASDTAIController*>& UnassignedAgents)
{
	PrimaryChaser.Reset();

	for (int32 CandidateIdx = 0; CandidateIdx < Candidates.Num(); ++CandidateIdx)
	{
		if (UnassignedAgents.IsEmpty())
		{
			break;
		}

		const FFlankPoint& Point = Candidates[CandidateIdx];
		int32 ClosestIdx = -1;
		float ClosestDistSq = FLT_MAX;

		for (int32 i = 0; i < UnassignedAgents.Num(); ++i)
		{
			const float DistSq = FVector::DistSquared2D(UnassignedAgents[i]->GetPawn()->GetActorLocation(), Point.Location);
			if (DistSq < ClosestDistSq)
			{
				ClosestDistSq = DistSq;
				ClosestIdx = i;
			}
		}

		if (ClosestIdx != -1)
		{
			ASDTAIController* ChosenAgent = UnassignedAgents[ClosestIdx];
			if (CandidateIdx == 0)
			{
				PrimaryChaser = ChosenAgent;
			}

			AssignedTargets.Add(ChosenAgent, Point.Location);
			UnassignedAgents.RemoveAtSwap(ClosestIdx);
		}
	}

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