#include "SDTAIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "PursuitGroupSubsystem.h"
#include "SDTCollectible.h"
#include "SDTFleeLocation.h"
#include "SDTPathFollowingComponent.h"
#include "SDTUtils.h"
#include "SoftDesignTrainingMainCharacter.h"
#include "SDTProjectile.h"
#include "SoftDesignTraining.h"
#include "SoftDesignTrainingPlayerController.h"

ASDTAIController::ASDTAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<USDTPathFollowingComponent>(TEXT("PathFollowingComponent")))
{
	m_PlayerInteractionBehavior = EPlayerInteractionBehavior::PlayerInteractionBehavior_Collect;
}

void ASDTAIController::BeginPlay()
{
	Super::BeginPlay();

	//m_PlayerCharacter = Cast<ASoftDesignTrainingMainCharacter>(UGameplayStatics::GetPlayerCharacter(GetWorld(), 0));

	RunBehaviorTree(BehaviorTreeAsset);
	UpdateCollectibleLocation();
}

void ASDTAIController::UpdatePlayerInteraction(float deltaTime)
{
	APawn* SelfPawn = GetPawn();
	if (AtJumpSegment || !SelfPawn || !UGameplayStatics::GetPlayerCharacter(GetWorld(), 0))
	{
		return;
	}

	const FHitResult DetectionHit = DetectPlayerInCapsule(SelfPawn);
	UpdatePlayerInteractionBehavior(DetectionHit, deltaTime);

	if (GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		m_ReachedTarget = true;
	}

	DrawInteractionDebug(SelfPawn);
}

FHitResult ASDTAIController::DetectPlayerInCapsule(APawn* SelfPawn) const
{
	const FVector Forward = SelfPawn->GetActorForwardVector();
	const FVector Start = SelfPawn->GetActorLocation() + Forward * m_DetectionCapsuleForwardStartingOffset;
	const FVector End = Start + Forward * (m_DetectionCapsuleHalfLength * 2.f);

	TArray<TEnumAsByte<EObjectTypeQuery>> TraceTypes;
	TraceTypes.Add(UEngineTypes::ConvertToObjectType(COLLISION_PLAYER));

	TArray<FHitResult> AllHits;
	GetWorld()->SweepMultiByObjectType(AllHits, Start, End, FQuat::Identity, TraceTypes, FCollisionShape::MakeSphere(m_DetectionCapsuleRadius));

	FHitResult BestHit;
	GetHightestPriorityDetectionHit(AllHits, BestHit);
	return BestHit;
}

//void ASDTAIController::DrawInteractionDebug(APawn* SelfPawn) const
//{
//	FString DebugState = TEXT("Collect");
//	if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase)
//	{
//		DebugState = TEXT("Chase");
//	}
//	else if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee)
//	{
//		DebugState = TEXT("Flee");
//	}
//
//	const FVector Forward = SelfPawn->GetActorForwardVector();
//	const FVector CapsuleCenter = SelfPawn->GetActorLocation() + Forward * (m_DetectionCapsuleForwardStartingOffset + m_DetectionCapsuleHalfLength);
//	const FQuat CapsuleRot = SelfPawn->GetActorQuat() * SelfPawn->GetActorUpVector().ToOrientationQuat();
//
//	DrawDebugString(GetWorld(), FVector(0.f, 0.f, 5.f), DebugState, SelfPawn, FColor::Orange, 0.f, false);
//	DrawDebugCapsule(GetWorld(), CapsuleCenter, m_DetectionCapsuleHalfLength, m_DetectionCapsuleRadius, CapsuleRot, FColor::Blue);
//}

void ASDTAIController::UpdateInterceptLocation()
{
	ASoftDesignTrainingPlayerController* PlayerController = Cast<ASoftDesignTrainingPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0));

	if (!IsValid(PlayerController)) return;


	if (IsValid(CurrentInterceptTarget) && !CurrentInterceptTarget->IsOnCooldown())
	{
		GetBlackboardComponent()->SetValueAsVector("InterceptLocation", CurrentInterceptTarget->GetActorLocation());
		return;
	}

	CurrentInterceptTarget = nullptr;

	TArray<ASDTCollectible*> PrioritizedCollectibles = PlayerController->GetPrioritizedCollectibles();

	if (PrioritizedCollectibles.IsEmpty())
	{
		GetBlackboardComponent()->SetValueAsEnum("ChaseBehavior", static_cast< uint8 >(EChaseBehavior::Chase));
		return;
	}

	const int32 CandidateCount = FMath::Min(3, PrioritizedCollectibles.Num());
	const int32 TotalWeight = CandidateCount * (CandidateCount + 1) / 2;

	int32 RandomWeight = FMath::RandRange(1, TotalWeight);
	int32 RandomIndex = 0;

	for (int32 i = 0; i < CandidateCount; i++)
	{
		RandomWeight -= CandidateCount - i;

		if (RandomWeight <= 0)
		{
			RandomIndex = i;
			break;
		}
	}

	CurrentInterceptTarget = PrioritizedCollectibles[RandomIndex];

	if (!IsValid(CurrentInterceptTarget) || CurrentInterceptTarget->IsOnCooldown()) return;

	GetBlackboardComponent()->SetValueAsVector("InterceptLocation", CurrentInterceptTarget->GetActorLocation());
}

void ASDTAIController::DrawInteractionDebug(APawn* SelfPawn) const
{
	FString DebugState = TEXT("Collect");

	if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase)
	{
		DebugState = TEXT("Chase");
	}
	else if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee)
	{
		DebugState = GetBlackboardComponent()->GetValueAsEnum("FleeBehavior") == static_cast< uint8 >(EFleeBehavior::Orbit)
			? TEXT("Orbit")
			: TEXT("Flee");
	}

	DrawDebugString(GetWorld(), FVector(0.f, 0.f, 120.f), DebugState, SelfPawn, FColor::Orange, 0.f, true);
}

void ASDTAIController::UpdateCollectibleLocation()
{

	if (AtJumpSegment || IsCurrentCollectibleStillValid())
	{
		return;
	}

	CurrentTargetCollectible = FindRandomAvailableCollectible();
	if (CurrentTargetCollectible)
	{
		GetBlackboardComponent()->SetValueAsVector("CollectibleLocation", CurrentTargetCollectible->GetActorLocation());
	}
	else
	{
		GetBlackboardComponent()->ClearValue("CollectibleLocation");
	}
}

bool ASDTAIController::IsCurrentCollectibleStillValid() const
{
	return IsValid(CurrentTargetCollectible)
		&& !CurrentTargetCollectible->IsOnCooldown()
		&& GetMoveStatus() == EPathFollowingStatus::Moving;
}

ASDTCollectible* ASDTAIController::FindRandomAvailableCollectible() const
{
	TArray<AActor*> FoundCollectibles;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ASDTCollectible::StaticClass(), FoundCollectibles);

	while (!FoundCollectibles.IsEmpty())
	{
		const int32 Index = FMath::RandRange(0, FoundCollectibles.Num() - 1);
		ASDTCollectible* Candidate = Cast<ASDTCollectible>(FoundCollectibles[Index]);

		if (IsValid(Candidate) && !Candidate->IsOnCooldown() && Candidate != CurrentTargetCollectible)
		{
			return Candidate;
		}

		FoundCollectibles.RemoveAtSwap(Index);
	}

	return nullptr;
}

void ASDTAIController::UpdatePlayerTarget()
{
	if (AtJumpSegment)
	{
		return;
	}

	FVector NewTarget = FVector::ZeroVector;
	bool bIsPrimaryChaser = false;

	if (UPursuitGroupSubsystem* Group = GetWorld()->GetSubsystem<UPursuitGroupSubsystem>())
	{
		if (Group->IsAgentInGroup(this))
		{
			NewTarget = Group->GetAssignedPursuitLocation(this);
			bIsPrimaryChaser = Group->IsPrimaryChaser(this);
		}
	}

	if (NewTarget.IsZero())
	{
		ACharacter* PlayerCharacter = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
		if (!PlayerCharacter)
		{
			return;
		}
		NewTarget = PlayerCharacter->GetActorLocation();
		bIsPrimaryChaser = true;
	}

	const float MinShiftDistance = bIsPrimaryChaser ? 5.f : 80.f;
	UpdateBlackboardTargetIfChanged("PlayerTarget", NewTarget, MinShiftDistance);
}

void ASDTAIController::UpdateFleeLocation()
{
	ACharacter* PlayerCharacter = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	if (AtJumpSegment || !PlayerCharacter)
	{
		return;
	}

	if (ASDTFleeLocation* BestFleeLocation = FindBestFleeLocation(PlayerCharacter))
	{
		UpdateBlackboardTargetIfChanged("FleeLocation", BestFleeLocation->GetActorLocation(), 175.f);
	}
}

//ASDTFleeLocation* ASDTAIController::FindBestFleeLocation(ACharacter* PlayerCharacter) const
//{
//	float BestScore = -FLT_MAX;
//	ASDTFleeLocation* BestLocation = nullptr;
//
//	for (TActorIterator<ASDTFleeLocation> It(GetWorld(), ASDTFleeLocation::StaticClass()); It; ++It)
//	{
//		ASDTFleeLocation* Candidate = *It;
//		if (!IsValid(Candidate))
//		{
//			continue;
//		}
//
//		const float Score = ScoreFleeLocation(Candidate, PlayerCharacter);
//		if (Score > BestScore)
//		{
//			BestScore = Score;
//			BestLocation = Candidate;
//		}
//	}
//
//	return BestLocation;
//}
ASDTFleeLocation* ASDTAIController::FindBestFleeLocation(ACharacter* PlayerCharacter) const
{
	float BestScore = -FLT_MAX;
	ASDTFleeLocation* BestLocation = nullptr;

	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ASDTProjectile::StaticClass(), FoundActors);

	TArray<ASDTProjectile*> Traps;
	for (AActor* Actor : FoundActors)
	{
		Traps.Add(Cast<ASDTProjectile>(Actor));
	}

	for (TActorIterator<ASDTFleeLocation> It(GetWorld(), ASDTFleeLocation::StaticClass()); It; ++It)
	{
		ASDTFleeLocation* Candidate = *It;
		if (!IsValid(Candidate))
		{
			continue;
		}

		ASDTProjectile* NearestTrap = nullptr;
		float NearestTrapDistance = FLT_MAX;

		for (ASDTProjectile* Trap : Traps)
		{
			if (!IsValid(Trap))
			{
				continue;
			}

			const float Distance = FVector::DistSquared(Candidate->GetActorLocation(), Trap->GetActorLocation());

			if (Distance < NearestTrapDistance)
			{
				NearestTrapDistance = Distance;
				NearestTrap = Trap;
			}
		}

		const float Score = ScoreFleeLocation(Candidate, PlayerCharacter, NearestTrap);

		if (Score > BestScore)
		{
			BestScore = Score;
			BestLocation = Candidate;
		}
	}

	return BestLocation;
}

void ASDTAIController::UpdateOrbitLocation(float DeltaSeconds)
{
	if (AtJumpSegment) return;

	APawn* SelfPawn = GetPawn();
	ASoftDesignTrainingMainCharacter* PlayerCharacter = Cast<ASoftDesignTrainingMainCharacter>(UGameplayStatics::GetPlayerCharacter(GetWorld(), 0));

	if (!SelfPawn || !IsValid(PlayerCharacter) || !PlayerCharacter->IsPoweredUp() || PlayerCharacter->GetPowerUpTimeRemaining() <= 0.f)
	{
		m_PreviousPlayerDistance = -1.f;
		m_bIsEvadingPlayer = false;
		m_bOrbitAngleInitialized = false;
		return;
	}

	SetFocus(PlayerCharacter);

	const FVector PlayerLocation = PlayerCharacter->GetActorLocation();
	const FVector SelfLocation = SelfPawn->GetActorLocation();

	const FVector PlayerVelocity = PlayerCharacter->GetVelocity().GetSafeNormal2D();
	const FVector PlayerToAI = (SelfLocation - PlayerLocation).GetSafeNormal2D();

	const float PlayerDistance = FVector::Dist2D(SelfLocation, PlayerLocation);
	const float PlayerDirectionDot = FVector::DotProduct(PlayerVelocity, PlayerToAI);

	const bool bPlayerApproaching = PlayerDirectionDot > 0.5f && m_PreviousPlayerDistance > 0.f && PlayerDistance < m_PreviousPlayerDistance;

	m_PreviousPlayerDistance = PlayerDistance;

	if (bPlayerApproaching)
	{
		m_bIsEvadingPlayer = true;
	}
	else if (PlayerDirectionDot < -0.3f || PlayerDistance > 650.f)
	{
		m_bIsEvadingPlayer = false;
	}

	constexpr float OrbitRadius = 450.f;
	constexpr float EvadeRadius = 750.f;
	constexpr float OrbitSpeed = 45.f;
	constexpr float SearchStep = 30.f;
	constexpr int MaxSearchSteps = 12;

	const FVector RadialDirection = (SelfLocation - PlayerLocation).GetSafeNormal2D();

	if (!m_bOrbitAngleInitialized)
	{
		m_OrbitAngle = FMath::Atan2(RadialDirection.Y, RadialDirection.X);
		m_bOrbitAngleInitialized = true;
	}

	FVector TargetDirection;

	float TargetRadius = OrbitRadius;

	if (m_bIsEvadingPlayer)
	{
		TargetDirection = RadialDirection;
		TargetRadius = EvadeRadius;
	}
	else
	{
		m_OrbitAngle += FMath::DegreesToRadians(OrbitSpeed) * DeltaSeconds * m_OrbitDirection;

		TargetDirection = FVector(FMath::Cos(m_OrbitAngle), FMath::Sin(m_OrbitAngle), 0.f);
	}

	for (int i = 0; i < MaxSearchSteps; i++)
	{
		const float CandidateAngle = FMath::DegreesToRadians(SearchStep * i * m_OrbitDirection);

		const FVector CandidateDirection = TargetDirection.RotateAngleAxis(FMath::RadiansToDegrees(CandidateAngle), FVector::UpVector);
		const FVector CandidateLocation = PlayerLocation + CandidateDirection * TargetRadius;

		FHitResult Hit;
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(SelfPawn);

		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, CandidateLocation + FVector(0.f, 0.f, 60.f), PlayerLocation + FVector(0.f, 0.f, 60.f), ECC_Visibility, QueryParams);

		if (!bBlocked || Hit.GetActor() == PlayerCharacter)
		{
			GetBlackboardComponent()->SetValueAsVector("OrbitLocation", CandidateLocation);
			return;
		}
	}
}

float ASDTAIController::ScoreFleeLocation(const ASDTFleeLocation* FleeLocation, const ACharacter* PlayerCharacter, const ASDTProjectile* Trap) const
{
	const FVector SelfLoc = GetPawn()->GetActorLocation();
	const FVector PlayerLoc = PlayerCharacter->GetActorLocation();
	const FVector FleeLoc = FleeLocation->GetActorLocation();

	const float DistToPlayer = FVector::Dist(FleeLoc, PlayerLoc);
	const FVector SelfToPlayer = (PlayerLoc - SelfLoc).GetSafeNormal();
	const FVector SelfToFlee = (FleeLoc - SelfLoc).GetSafeNormal();

	const float AngleDeg = FMath::RadiansToDegrees(acosf(FMath::Clamp(FVector::DotProduct(SelfToPlayer, SelfToFlee), -1.f, 1.f)));

	constexpr float TrapWeight = 500.f;
	constexpr float TrapInfluenceRadius = 500.f;

	float TrapBonus = 0.f;

	if (IsValid(Trap))
	{
		const float DistToTrap = FVector::Dist(FleeLoc, Trap->GetActorLocation());

		TrapBonus = TrapWeight * FMath::Clamp(1.f - DistToTrap / TrapInfluenceRadius, 0.f, 1.f);
	}

	return DistToPlayer + AngleDeg * 100.f + TrapBonus;
}

//float ASDTAIController::ScoreFleeLocation(const ASDTFleeLocation* FleeLocation, const ACharacter* PlayerCharacter) const
//{
//	const FVector SelfLoc = GetPawn()->GetActorLocation();
//	const FVector PlayerLoc = PlayerCharacter->GetActorLocation();
//	const FVector FleeLoc = FleeLocation->GetActorLocation();
//
//	const float DistToPlayer = FVector::Dist(FleeLoc, PlayerLoc);
//	const FVector SelfToPlayer = (PlayerLoc - SelfLoc).GetSafeNormal();
//	const FVector SelfToFlee = (FleeLoc - SelfLoc).GetSafeNormal();
//	const float AngleDeg = FMath::RadiansToDegrees(acosf(FMath::Clamp(FVector::DotProduct(SelfToPlayer, SelfToFlee), -1.f, 1.f)));
//
//	return DistToPlayer + AngleDeg * 100.f;
//}

void ASDTAIController::UpdateBlackboardTargetIfChanged(FName KeyName, const FVector& NewTarget, float MinShiftDistance)
{
	UBlackboardComponent* BB = GetBlackboardComponent();
	const FVector CurrentTarget = BB->GetValueAsVector(KeyName);
	const bool bIsIdle = (GetMoveStatus() == EPathFollowingStatus::Idle);

	if (bIsIdle || FVector::DistSquared2D(CurrentTarget, NewTarget) > FMath::Square(MinShiftDistance))
	{
		BB->SetValueAsVector(KeyName, NewTarget);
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
	GetBlackboardComponent()->SetValueAsEnum("PlayerInteractionBehavior", static_cast< uint8 >(m_PlayerInteractionBehavior));
}

void ASDTAIController::PlayerInteractionLoSUpdate()
{
	ACharacter* PlayerCharacter = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	if (!PlayerCharacter || !GetPawn())
	{
		m_bHasLoSOnPlayer = false;
		return;
	}

	TArray<TEnumAsByte<EObjectTypeQuery>> TraceTypes;
	TraceTypes.Add(UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_WorldStatic));
	TraceTypes.Add(UEngineTypes::ConvertToObjectType(COLLISION_PLAYER));

	FHitResult LoSHit;
	GetWorld()->LineTraceSingleByObjectType(LoSHit, GetPawn()->GetActorLocation(), PlayerCharacter->GetActorLocation(), TraceTypes);
	m_bHasLoSOnPlayer = (LoSHit.GetComponent() && LoSHit.GetComponent()->GetCollisionObjectType() == COLLISION_PLAYER);

	if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase)
	{
		GetWorld()->GetTimerManager().ClearTimer(m_PlayerInteractionNoLosTimer);
		return;
	}

	UpdateIndividualFleeLoSTimer();
}

void ASDTAIController::UpdateIndividualFleeLoSTimer()
{
	FTimerManager& TimerManager = GetWorld()->GetTimerManager();

	if (m_bHasLoSOnPlayer)
	{
		if (TimerManager.IsTimerActive(m_PlayerInteractionNoLosTimer))
		{
			TimerManager.ClearTimer(m_PlayerInteractionNoLosTimer);
			m_PlayerInteractionNoLosTimer.Invalidate();
		}
	}
	else if (!TimerManager.IsTimerActive(m_PlayerInteractionNoLosTimer))
	{
		TimerManager.SetTimer(m_PlayerInteractionNoLosTimer, this, &ASDTAIController::OnPlayerInteractionNoLosDone, 3.f, false);
	}
}

void ASDTAIController::OnPlayerInteractionNoLosDone()
{
	GetWorld()->GetTimerManager().ClearTimer(m_PlayerInteractionNoLosTimer);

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
	UPathFollowingComponent* PathComp = GetPathFollowingComponent();
	if (!PathComp || !PathComp->HasValidPath())
	{
		return;
	}

	const TArray<FNavPathPoint>& Points = PathComp->GetPath()->GetPathPoints();
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		DrawDebugSphere(GetWorld(), Points[i].Location, 10.f, 8, FColor::Yellow);
		if (i > 0)
		{
			DrawDebugLine(GetWorld(), Points[i].Location, Points[i - 1].Location, FColor::Yellow);
		}
	}
}

bool ASDTAIController::HasLoSOnHit(const FHitResult& hit)
{
	if (!hit.GetComponent())
	{
		return false;
	}

	TArray<TEnumAsByte<EObjectTypeQuery>> TraceTypes;
	TraceTypes.Add(UEngineTypes::ConvertToObjectType(ECollisionChannel::ECC_WorldStatic));

	const FVector Direction = (hit.ImpactPoint - hit.TraceStart).GetSafeNormal();
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(hit.GetActor());

	FHitResult LoSHit;
	GetWorld()->LineTraceSingleByObjectType(LoSHit, hit.TraceStart, hit.ImpactPoint + Direction, TraceTypes, QueryParams);
	return LoSHit.GetActor() == nullptr;
}

void ASDTAIController::AIStateInterrupted()
{
	StopMovement();
	m_ReachedTarget = true;
}

EPlayerInteractionBehavior ASDTAIController::GetCurrentPlayerInteractionBehavior(const FHitResult& hit)
{
	const bool bSeesPlayerNow = hit.GetComponent()
		&& hit.GetComponent()->GetCollisionObjectType() == COLLISION_PLAYER
		&& HasLoSOnHit(hit);

	if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Collect)
	{
		if (!bSeesPlayerNow)
		{
			return EPlayerInteractionBehavior::PlayerInteractionBehavior_Collect;
		}

		if (SDTUtils::IsPlayerPoweredUp(GetWorld()))
		{
			return EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee;
		}

		m_bHasLoSOnPlayer = true;
		return EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase;
	}

	if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee)
	{
		if (SDTUtils::IsPlayerPoweredUp(GetWorld()))
		{
			PlayerInteractionLoSUpdate();
			return EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee;
		}

		if (bSeesPlayerNow)
		{
			m_bHasLoSOnPlayer = true;
			return EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase;
		}

		m_bHasLoSOnPlayer = false;
		return EPlayerInteractionBehavior::PlayerInteractionBehavior_Collect;
	}

	// Currently in Chase
	PlayerInteractionLoSUpdate();
	return SDTUtils::IsPlayerPoweredUp(GetWorld()) ? EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee : EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase;
}

void ASDTAIController::GetHightestPriorityDetectionHit(const TArray<FHitResult>& hits, FHitResult& outDetectionHit) const
{
	for (const FHitResult& Hit : hits)
	{
		if (UPrimitiveComponent* Component = Hit.GetComponent())
		{
			if (Component->GetCollisionObjectType() == COLLISION_PLAYER)
			{
				outDetectionHit = Hit;
				return;
			}
			if (Component->GetCollisionObjectType() == COLLISION_COLLECTIBLE)
			{
				outDetectionHit = Hit;
			}
		}
	}
}

void ASDTAIController::UpdatePlayerInteractionBehavior(const FHitResult& detectionHit, float deltaTime)
{
	const EPlayerInteractionBehavior NewBehavior = GetCurrentPlayerInteractionBehavior(detectionHit);
	if (NewBehavior == m_PlayerInteractionBehavior)
	{
		return;
	}

	m_PlayerInteractionBehavior = NewBehavior;
	GetBlackboardComponent()->SetValueAsEnum("PlayerInteractionBehavior", static_cast< uint8 >(m_PlayerInteractionBehavior));
	AIStateInterrupted();

	if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee)
	{
		const EFleeBehavior NewFleeBehavior = FMath::RandRange(1, 100) <= 70 ? EFleeBehavior::Flee : EFleeBehavior::Orbit;
		GetBlackboardComponent()->SetValueAsEnum("FleeBehavior", static_cast< uint8 >(NewFleeBehavior));
	}

	if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase)
	{
		const EChaseBehavior NewChaseBehavior = FMath::RandRange(1, 100) <= 50 ? EChaseBehavior::Chase : EChaseBehavior::Intercept;
		GetBlackboardComponent()->SetValueAsEnum("ChaseBehavior", static_cast< uint8 >(NewChaseBehavior));
	}

	if (UPursuitGroupSubsystem* Group = GetWorld()->GetSubsystem<UPursuitGroupSubsystem>())
	{
		if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Chase && !Group->IsAgentInGroup(this))
		{
			Group->AddAgent(this);
		}
		else if (m_PlayerInteractionBehavior == EPlayerInteractionBehavior::PlayerInteractionBehavior_Flee)
		{
			Group->DissolveGroup();
		}
	}
}

void ASDTAIController::DrawPursuitIndicator()
{
	if (APawn* ControlledPawn = GetPawn())
	{
		DrawDebugString(GetWorld(), ControlledPawn->GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("PURSUIT GROUP"), nullptr, FColor::Red, 0.f, true);
	}
}