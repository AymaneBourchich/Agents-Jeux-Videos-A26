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
	CurrentFlankRadius = FlankSearchRadius;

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
			LastValidForwardDir = SharedPlayerVelocity.GetSafeNormal2D();
			CurrentFlankRadius = FMath::FInterpTo(CurrentFlankRadius, FlankSearchRadius, DeltaTime, 2.f);
		}
		else
		{
			// Player stopped moving: tighten the encirclement net
			CurrentFlankRadius = FMath::Max(0.f, CurrentFlankRadius - 350.f * DeltaTime);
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
	TArray<ASDTAIController*> Agents;
	for (ASDTAIController* Controller : PursuitGroup)
	{
		if (IsValid(Controller) && Controller->GetPawn())
		{
			Agents.Add(Controller);
		}
	}

	if (Agents.IsEmpty())
	{
		return;
	}

	int32 ClosestIdx = 0;
	float ClosestDistSq = FVector::DistSquared(Agents[0]->GetPawn()->GetActorLocation(), SharedLKP);
	for (int32 i = 1; i < Agents.Num(); ++i)
	{
		float DistSq = FVector::DistSquared(Agents[i]->GetPawn()->GetActorLocation(), SharedLKP);
		if (DistSq < ClosestDistSq)
		{
			ClosestDistSq = DistSq;
			ClosestIdx = i;
		}
	}

	AssignedTargets.Empty();
	AssignedTargets.Add(Agents[ClosestIdx], SharedLKP);
	Agents.RemoveAtSwap(ClosestIdx);

	if (Agents.IsEmpty() || !NavSys)
	{
		for (ASDTAIController* Remaining : Agents)
		{
			AssignedTargets.Add(Remaining, SharedLKP);
		}
		return;
	}

	FVector ForwardDir = LastValidForwardDir;
	if (ForwardDir.IsNearlyZero())
	{
		ForwardDir = (SharedLKP - Agents[0]->GetPawn()->GetActorLocation()).GetSafeNormal2D();
		if (ForwardDir.IsNearlyZero())
		{
			ForwardDir = FVector::ForwardVector;
		}
	}

	if (CurrentFlankRadius < MinValidCorridorDepth)
	{
		for (ASDTAIController* Remaining : Agents)
		{
			AssignedTargets.Add(Remaining, SharedLKP);
		}
		return;
	}

	struct FFlankCandidate
	{
		FVector Location;
		float Score;
	};

	TArray<FFlankCandidate> Candidates;
	constexpr int32 NumRays = 8;

	for (int32 i = 0; i < NumRays; ++i)
	{

		float AngleDeg = i * (360.f / NumRays);
		FVector RayDir = ForwardDir.RotateAngleAxis(AngleDeg, FVector::UpVector);
		FVector DesiredEnd = SharedLKP + RayDir * CurrentFlankRadius;
		FVector HitLocation = DesiredEnd;

		// NavigationRaycast stops before walls/voids
		bool bHitWall = NavSys->NavigationRaycast(GetWorld(), SharedLKP, DesiredEnd, HitLocation);
		FVector ValidPoint = bHitWall ? (HitLocation - RayDir * 60.f) : DesiredEnd;

		float OpenDepth = FVector::Dist2D(SharedLKP, ValidPoint);
		if (OpenDepth < MinValidCorridorDepth)
		{
			continue; // Skip blocked wall faces
		}

		// Favor corridors ahead of the player's movement vector
		float ForwardAlignment = FVector::DotProduct(RayDir, ForwardDir);
		float Score = OpenDepth + (ForwardAlignment * 300.f);
		Candidates.Add({ ValidPoint, Score });
	}

	Candidates.Sort([](const FFlankCandidate& A, const FFlankCandidate& B)
		{
			return A.Score > B.Score;
		});

	if (Candidates.Num() > Agents.Num())
	{
		Candidates.SetNum(Agents.Num());
	}

	TArray<bool> SlotTaken;
	SlotTaken.Init(false, Candidates.Num());

	for (ASDTAIController* Agent : Agents)
	{
		FVector AgentLoc = Agent->GetPawn()->GetActorLocation();
		float DistToLKP = FVector::Dist2D(AgentLoc, SharedLKP);

		// Collapse directly onto LKP if already close enough to capture or if no open flanks remain
		if (DistToLKP <= CaptureCollapseDistance || Candidates.IsEmpty())
		{
			AssignedTargets.Add(Agent, SharedLKP);
			continue;
		}

		int32 BestSlot = -1;
		float BestDistSq = FLT_MAX;

		for (int32 s = 0; s < Candidates.Num(); ++s)
		{
			if (SlotTaken[s])
			{
				continue;
			}

			float DistSq = FVector::DistSquared2D(AgentLoc, Candidates[s].Location);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				BestSlot = s;
			}
		}

		if (BestSlot != -1)
		{
			SlotTaken[BestSlot] = true;
			const FVector TargetLoc = (BestDistSq < FMath::Square(160.f)) ? SharedLKP : Candidates[BestSlot].Location;
			AssignedTargets.Add(Agent, TargetLoc);
		}
		else
		{
			AssignedTargets.Add(Agent, SharedLKP);
		}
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