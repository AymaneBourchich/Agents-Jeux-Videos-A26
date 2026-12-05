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
			DrawDebugSphere(GetWorld(), Collectible->GetActorLocation(), 100.f, 16, FColor::Cyan, false, 0.05f, 0, 2.f);
		}
	}

	return FoundCollectibles;
}



bool ASoftDesignTrainingPlayerController::IsCollectibleWithinRadius(const ASDTCollectible* Collectible) const
{
	APawn* PlayerPawn = GetPawn();

	if (!PlayerPawn || !IsValid(Collectible)) return false;

	return FVector::DistSquared(PlayerPawn->GetActorLocation(), Collectible->GetActorLocation()) <= FMath::Square(m_CollectibleDetectionRadius);
}

