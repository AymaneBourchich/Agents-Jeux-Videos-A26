// Copyright 1998-2015 Epic Games, Inc. All Rights Reserved.

#include "SoftDesignTrainingPlayerController.h"
#include "SoftDesignTraining.h"
#include "SoftDesignTrainingCharacter.h"
#include "SDTCollectible.h"

#include "DrawDebugHelpers.h"

ASoftDesignTrainingPlayerController::ASoftDesignTrainingPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ASoftDesignTrainingPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	InputComponent->BindAxis("MoveForward", this, &ASoftDesignTrainingPlayerController::MoveForward);
	InputComponent->BindAxis("MoveRight", this, &ASoftDesignTrainingPlayerController::MoveRight);

	InputComponent->BindAction("Jump", EInputEvent::IE_Pressed, this, &ASoftDesignTrainingPlayerController::Jump);
}

void ASoftDesignTrainingPlayerController::MoveForward(float value)
{
	APawn* const pawn = GetPawn();

	if (pawn)
	{
		pawn->AddMovementInput(FVector(value, 0.0f, 0.0f));
	}
}

void ASoftDesignTrainingPlayerController::MoveRight(float value)
{
	APawn* const pawn = GetPawn();

	if (pawn)
	{
		pawn->AddMovementInput(FVector(0.0f, value, 0.0f));
	}
}

void ASoftDesignTrainingPlayerController::Jump()
{
	ACharacter* character = Cast<ACharacter>(GetPawn());
	if (character)
	{
		character->Jump();
	}
}

void ASoftDesignTrainingPlayerController::DrawPlayerSearchRadius() const
{
	APawn* PlayerPawn = GetPawn();

	if (!PlayerPawn) return;

	DrawDebugSphere(GetWorld(), PlayerPawn->GetActorLocation(), m_CollectibleDetectionRadius, 32, FColor::Green, false, 0.05f, 2.f);
}

TArray<ASDTCollectible*> ASoftDesignTrainingPlayerController::GetCollectiblesInRadius() const
{
	TArray<AActor*> FoundActors;
	TArray<ASDTCollectible*> FoundCollectibles;

	APawn* PlayerPawn = GetPawn();

	if (!PlayerPawn) return FoundCollectibles;

	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ASDTCollectible::StaticClass(), FoundActors);

	const FVector PlayerLocation = PlayerPawn->GetActorLocation();
	const float RadiusSquared = FMath::Square(m_CollectibleDetectionRadius);

	for (AActor* Actor : FoundActors)
	{
		ASDTCollectible* Collectible = Cast<ASDTCollectible>(Actor);

		if (!IsValid(Collectible) || Collectible->IsOnCooldown()) continue;

		if (FVector::DistSquared(PlayerLocation, Collectible->GetActorLocation()) <= RadiusSquared)
		{
			FoundCollectibles.Add(Collectible);
		}
	}

	return FoundCollectibles;
}

TArray<ASDTCollectible*> ASoftDesignTrainingPlayerController::SortCollectibleCandidates(TArray<ASDTCollectible*> Collectibles) const
{
	TArray<FCollectibleCandidate> Candidates;
	APawn* PlayerPawn = GetPawn();

	if (!PlayerPawn) return {};

	const FVector PlayerLocation = PlayerPawn->GetActorLocation();

	for (ASDTCollectible* Collectible : Collectibles)
	{
		if (!IsValid(Collectible)) continue;

		FHitResult Hit;
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(PlayerPawn);

		const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, PlayerLocation, Collectible->GetActorLocation(), ECC_Visibility, QueryParams);

		const bool bHasLoS = !bHit || Hit.GetActor() == Collectible;
		const float DistanceSquared = FVector::DistSquared(PlayerLocation, Collectible->GetActorLocation());

		Candidates.Add({Collectible, bHasLoS, DistanceSquared});
	}

	Candidates.Sort([](const FCollectibleCandidate& A, const FCollectibleCandidate& B)
		{
			if (A.bHasLoS != B.bHasLoS)
			{
				return A.bHasLoS > B.bHasLoS;
			}

			return A.DistanceSquared < B.DistanceSquared;
		});

	TArray<ASDTCollectible*> SortedCollectibles;

	for (const FCollectibleCandidate& Candidate : Candidates)
	{
		SortedCollectibles.Add(Candidate.Collectible);
	}

	if (SortedCollectibles.Num() > 0)
		DrawDebugSphere(GetWorld(), SortedCollectibles[0]->GetActorLocation(), 100.f, 16, FColor::Green, false, 0.05f, 0, 2.f);

	if (SortedCollectibles.Num() > 1)
		DrawDebugSphere(GetWorld(), SortedCollectibles[1]->GetActorLocation(), 100.f, 16, FColor::Yellow, false, 0.05f, 0, 2.f);

	if (SortedCollectibles.Num() > 2)
		DrawDebugSphere(GetWorld(), SortedCollectibles[2]->GetActorLocation(), 100.f, 16, FColor::Red, false, 0.05f, 0, 2.f);

	return SortedCollectibles;

}

TArray<ASDTCollectible*> ASoftDesignTrainingPlayerController::GetPrioritizedCollectibles() const
{
	TArray<ASDTCollectible*> Collectibles = GetCollectiblesInRadius();
	return SortCollectibleCandidates(Collectibles);
}

bool ASoftDesignTrainingPlayerController::IsCollectibleWithinRadius(const ASDTCollectible* Collectible) const
{
	APawn* PlayerPawn = GetPawn();

	if (!PlayerPawn || !IsValid(Collectible)) return false;

	return FVector::DistSquared(PlayerPawn->GetActorLocation(), Collectible->GetActorLocation()) <= FMath::Square(m_CollectibleDetectionRadius);
}


void ASoftDesignTrainingPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	//DrawPlayerSearchRadius();
	GetPrioritizedCollectibles();
}