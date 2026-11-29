// Fill out your copyright notice in the Description page of Project Settings.

#include "SDTAIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "DrawDebugHelpers.h"
#include "Kismet/KismetMathLibrary.h"
#include "SDTCollectible.h"
#include "SDTFleeLocation.h"
#include "SDTPathFollowingComponent.h"
#include "SoftDesignTraining.h"
#include "PursuitGroupSubsystem.h"
//#include "UnrealMathUtility.h"
#include "SDTUtils.h"
#include "EngineUtils.h"

ASDTAIController::ASDTAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<USDTPathFollowingComponent>(TEXT("PathFollowingComponent")))
{
	m_PlayerInteractionBehavior = EPlayerInteractionBehavior::PlayerInteractionBehavior_Collect;
}

void ASDTAIController::BeginPlay()
{
	Super::BeginPlay();

	RunBehaviorTree(BehaviorTreeAsset);
	UpdateCollectibleLocation();
}

void ASDTAIController::UpdatePlayerInteraction(float deltaTime)
{
	//finish jump before updating AI state
	if (AtJumpSegment)
		return;

	APawn* selfPawn = GetPawn();
	if (!selfPawn)
		return;

	ACharacter* playerCharacter = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	if (!playerCharacter)
		return;

	FVector detectionStartLocation = selfPawn->GetActorLocation() + selfPawn->GetActorForwardVector() * m_DetectionCapsuleForwardStartingOffset;
	FVector detectionEndLocation = detectionStartLocation + selfPawn->GetActorForwardVector() * m_DetectionCapsuleHalfLength * 2;

	TArray<TEnumAsByte<EObjectTypeQuery>> detectionTraceObjectTypes;
	detectionTraceObjectTypes.Add(UEngineTypes::ConvertToObjectType(COLLISION_PLAYER));

	TArray<FHitResult> allDetectionHits;
	GetWorld()->SweepMultiByObjectType(allDetectionHits, detectionStartLocation, detectionEndLocation, FQuat::Identity, detectionTraceObjectTypes, FCollisionShape::MakeSphere(m_DetectionCapsuleRadius));

	FHitResult detectionHit;
	GetHightestPriorityDetectionHit(allDetectionHits, detectionHit);

	UpdatePlayerInteractionBehavior(detectionHit, deltaTime);

	if (GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		m_ReachedTarget = true;
	}

	FString debugString = "";

	switch (m_PlayerInteractionBehavior)
	{
		case EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase:
		debugString = "Chase";
		break;
		case EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee:
		debugString = "Flee";
		break;
		case EPlayerInteractionBehavior::PlayerInteractionBehavior_Collect:
		debugString = "Collect";
		break;
	}

	DrawDebugString(GetWorld(), FVector(0.f, 0.f, 5.f), debugString, GetPawn(), FColor::Orange, 0.f, false);

	DrawDebugCapsule(GetWorld(), detectionStartLocation + m_DetectionCapsuleHalfLength * selfPawn->GetActorForwardVector(), m_DetectionCapsuleHalfLength, m_DetectionCapsuleRadius, selfPawn->GetActorQuat() * selfPawn->GetActorUpVector().ToOrientationQuat(), FColor::Blue);
}


void ASDTAIController::UpdateCollectibleLocation()
{
	if (AtJumpSegment)
		return;

	// Keep moving to the current collectible until we reach it or someone else takes it
	if (IsValid(CurrentTargetCollectible) && !CurrentTargetCollectible->IsOnCooldown() && GetMoveStatus() == EPathFollowingStatus::Moving)
	{
		return;
	}

	TArray<AActor*> foundCollectibles;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ASDTCollectible::StaticClass(), foundCollectibles);

	for (int i = foundCollectibles.Num() - 1; i >= 0; i--)
	{
		int index = FMath::RandRange(0, foundCollectibles.Num() - 1);
		ASDTCollectible* collectibleActor = Cast<ASDTCollectible>(foundCollectibles[index]);

		if (IsValid(collectibleActor) && !collectibleActor->IsOnCooldown() && CurrentTargetCollectible != collectibleActor)
		{
			CurrentTargetCollectible = collectibleActor;
			GetBlackboardComponent()->SetValueAsVector("CollectibleLocation", CurrentTargetCollectible->GetActorLocation());
			return;
		}

		foundCollectibles.RemoveAtSwap(index);
	}

	CurrentTargetCollectible = nullptr;
	GetBlackboardComponent()->ClearValue("CollectibleLocation");
}

void ASDTAIController::UpdatePlayerTarget()
{
	if (AtJumpSegment)
		return;

	FVector NewTarget = FVector::ZeroVector;

	if (UPursuitGroupSubsystem* Group = GetWorld()->GetSubsystem<UPursuitGroupSubsystem>())
	{
		if (Group->IsAgentInGroup(this))
		{
			NewTarget = Group->GetAssignedPursuitLocation(this);
		}
	}

	if (NewTarget.IsZero())
	{
		if (ACharacter* playerCharacter = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0))
		{
			NewTarget = playerCharacter->GetActorLocation();
		}
		else
		{
			return;
		}
	}

	UBlackboardComponent* BB = GetBlackboardComponent();
	const FVector CurrentTarget = BB->GetValueAsVector("PlayerTarget");
	const bool bIsIdle = (GetMoveStatus() == EPathFollowingStatus::Idle);

	// Avoid spamming MoveTo
	const float DistToNewSq = FVector::DistSquared2D(CurrentTarget, NewTarget);
	if (bIsIdle || DistToNewSq > FMath::Square(200.f))
	{
		BB->SetValueAsVector("PlayerTarget", NewTarget);
	}
}

void ASDTAIController::UpdateFleeLocation()
{
	if (AtJumpSegment)
		return;

	float bestLocationScore = 0.f;
	ASDTFleeLocation* bestFleeLocation = nullptr;

	ACharacter* playerCharacter = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	if (!playerCharacter)
		return;

	for (TActorIterator<ASDTFleeLocation> actorIterator(GetWorld(), ASDTFleeLocation::StaticClass()); actorIterator; ++actorIterator)
	{
		ASDTFleeLocation* fleeLocation = Cast<ASDTFleeLocation>(*actorIterator);
		if (fleeLocation)
		{
			float distToFleeLocation = FVector::Dist(fleeLocation->GetActorLocation(), playerCharacter->GetActorLocation());

			FVector selfToPlayer = playerCharacter->GetActorLocation() - GetPawn()->GetActorLocation();
			selfToPlayer.Normalize();

			FVector selfToFleeLocation = fleeLocation->GetActorLocation() - GetPawn()->GetActorLocation();
			selfToFleeLocation.Normalize();

			float fleeLocationToPlayerAngle = FMath::RadiansToDegrees(acosf(FVector::DotProduct(selfToPlayer, selfToFleeLocation)));
			float locationScore = distToFleeLocation + fleeLocationToPlayerAngle * 100.f;

			if (locationScore > bestLocationScore)
			{
				bestLocationScore = locationScore;
				bestFleeLocation = fleeLocation;
			}

			DrawDebugString(GetWorld(), FVector(0.f, 0.f, 10.f), FString::SanitizeFloat(locationScore), fleeLocation, FColor::Red, 5.f, false);
		}
	}

	if (!bestFleeLocation)
		return;

	UBlackboardComponent* BB = GetBlackboardComponent();
	const FVector CurrentTarget = BB->GetValueAsVector("FleeLocation");
	const bool bIsIdle = (GetMoveStatus() == EPathFollowingStatus::Idle);
	if (bIsIdle || FVector::DistSquared2D(CurrentTarget, bestFleeLocation->GetActorLocation()) > FMath::Square(175.f))
	{
		BB->SetValueAsVector("FleeLocation", bestFleeLocation->GetActorLocation());
	}
}

void ASDTAIController::ResetToCollect()
{
	GetWorld()->GetTimerManager().ClearTimer(m_PlayerInteractionNoLosTimer);
	m_PlayerInteractionNoLosTimer.Invalidate();
	m_bHasLoSOnPlayer = false;

	if (!AtJumpSegment)
	{
		AIStateInterrupted();
	}

	m_PlayerInteractionBehavior = EPlayerInteractionBehavior::PlayerInteractionBehavior_Collect;
	GetBlackboardComponent()->SetValueAsEnum("PlayerInteractionBehavior", static_cast<uint8>(m_PlayerInteractionBehavior));
}

void ASDTAIController::PlayerInteractionLoSUpdate()
{
	ACharacter* playerCharacter = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	if (!playerCharacter || !GetPawn())
	{
		m_bHasLoSOnPlayer = false;
		return;
	}

	TArray<TEnumAsByte<EObjectTypeQuery>> TraceObjectTypes;
	TraceObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_WorldStatic));
	TraceObjectTypes.Add(UEngineTypes::ConvertToObjectType(COLLISION_PLAYER));

	FHitResult losHit;
	GetWorld()->LineTraceSingleByObjectType(losHit, GetPawn()->GetActorLocation(), playerCharacter->GetActorLocation(), TraceObjectTypes);

	m_bHasLoSOnPlayer = (losHit.GetComponent() && losHit.GetComponent()->GetCollisionObjectType() == COLLISION_PLAYER);

	if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase)
	{
		GetWorld()->GetTimerManager().ClearTimer(m_PlayerInteractionNoLosTimer);
		return;
	}

	if (m_bHasLoSOnPlayer)
	{
		if (GetWorld()->GetTimerManager().IsTimerActive(m_PlayerInteractionNoLosTimer))
		{
			GetWorld()->GetTimerManager().ClearTimer(m_PlayerInteractionNoLosTimer);
			m_PlayerInteractionNoLosTimer.Invalidate();
		}
	}
	else if (!GetWorld()->GetTimerManager().IsTimerActive(m_PlayerInteractionNoLosTimer))
	{
		GetWorld()->GetTimerManager().SetTimer(m_PlayerInteractionNoLosTimer, this, &ASDTAIController::OnPlayerInteractionNoLosDone, 3.f, false);
	}
}

void ASDTAIController::OnPlayerInteractionNoLosDone()
{
	GetWorld()->GetTimerManager().ClearTimer(m_PlayerInteractionNoLosTimer);

	// Only reset individually if not part of an active pursuit group
	if (UPursuitGroupSubsystem* Group = GetWorld()->GetSubsystem<UPursuitGroupSubsystem>())
	{
		if (Group->IsAgentInGroup(this))
		{
			return;
		}
	}

	ResetToCollect();
}


void ASDTAIController::ShowNavigationPath()
{
	if (UPathFollowingComponent* pathFollowingComponent = GetPathFollowingComponent())
	{
		if (pathFollowingComponent->HasValidPath())
		{
			const FNavPathSharedPtr path = pathFollowingComponent->GetPath();
			TArray<FNavPathPoint> pathPoints = path->GetPathPoints();

			for (int i = 0; i < pathPoints.Num(); ++i)
			{
				DrawDebugSphere(GetWorld(), pathPoints[i].Location, 10.f, 8, FColor::Yellow);

				if (i != 0)
				{
					DrawDebugLine(GetWorld(), pathPoints[i].Location, pathPoints[i - 1].Location, FColor::Yellow);
				}
			}
		}
	}
}



bool ASDTAIController::HasLoSOnHit(const FHitResult& hit)
{
	if (!hit.GetComponent())
		return false;

	TArray<TEnumAsByte<EObjectTypeQuery>> TraceObjectTypes;
	TraceObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_WorldStatic));

	FVector hitDirection = hit.ImpactPoint - hit.TraceStart;
	hitDirection.Normalize();

	FHitResult losHit;
	FCollisionQueryParams queryParams = FCollisionQueryParams();
	queryParams.AddIgnoredActor(hit.GetActor());

	GetWorld()->LineTraceSingleByObjectType(losHit, hit.TraceStart, hit.ImpactPoint + hitDirection, TraceObjectTypes, queryParams);

	return losHit.GetActor() == nullptr;
}

void ASDTAIController::AIStateInterrupted()
{
	StopMovement();
	m_ReachedTarget = true;
}

EPlayerInteractionBehavior ASDTAIController::GetCurrentPlayerInteractionBehavior(const FHitResult& hit)
{
	if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Collect)
	{
		if (!hit.GetComponent())
			return EPlayerInteractionBehavior::PlayerInteractionBehavior_Collect;

		if (hit.GetComponent()->GetCollisionObjectType() != COLLISION_PLAYER)
			return EPlayerInteractionBehavior::PlayerInteractionBehavior_Collect;

		if (!HasLoSOnHit(hit))
			return EPlayerInteractionBehavior::PlayerInteractionBehavior_Collect;

		if (SDTUtils::IsPlayerPoweredUp(GetWorld()))
			return EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee;

		m_bHasLoSOnPlayer = true;
		return EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase;
	}
	else
	{
		PlayerInteractionLoSUpdate();

		return SDTUtils::IsPlayerPoweredUp(GetWorld()) ? EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee : EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase;
	}
}

void ASDTAIController::GetHightestPriorityDetectionHit(const TArray<FHitResult>& hits, FHitResult& outDetectionHit)
{
	for (const FHitResult& hit : hits)
	{
		if (UPrimitiveComponent* component = hit.GetComponent())
		{
			if (component->GetCollisionObjectType() == COLLISION_PLAYER)
			{
				//we can't get more important than the player
				outDetectionHit = hit;
				return;
			}
			else if (component->GetCollisionObjectType() == COLLISION_COLLECTIBLE)
			{
				outDetectionHit = hit;
			}
		}
	}
}

void ASDTAIController::UpdatePlayerInteractionBehavior(const FHitResult& detectionHit, float deltaTime)
{
	EPlayerInteractionBehavior currentBehavior = GetCurrentPlayerInteractionBehavior(detectionHit);

	if (currentBehavior != m_PlayerInteractionBehavior)
	{
		m_PlayerInteractionBehavior = currentBehavior;
		GetBlackboardComponent()->SetValueAsEnum("PlayerInteractionBehavior", static_cast< uint8 >(m_PlayerInteractionBehavior));
		AIStateInterrupted();

		if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase)
		{
			UPursuitGroupSubsystem* Group = GetWorld()->GetSubsystem<UPursuitGroupSubsystem>();
			if (Group) Group->AddAgent(this);
		}

		if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee)
		{
			UPursuitGroupSubsystem* Group = GetWorld()->GetSubsystem<UPursuitGroupSubsystem>();
			if (Group) Group->DissolveGroup();
		}
	}
}

void ASDTAIController::DrawPursuitIndicator()
{
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn) return;

	DrawDebugString(GetWorld(), ControlledPawn->GetActorLocation() + FVector(0, 0, 120), TEXT("PURSUIT GROUP"), nullptr, FColor::Red, 0.0f, true);
}