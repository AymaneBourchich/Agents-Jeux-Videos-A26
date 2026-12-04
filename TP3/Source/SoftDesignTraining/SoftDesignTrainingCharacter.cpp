// Copyright 1998-2015 Epic Games, Inc. All Rights Reserved.

#include "SoftDesignTrainingCharacter.h"
#include "SoftDesignTraining.h"
#include "SoftDesignTrainingMainCharacter.h"
#include "SDTAIController.h"
#include "SDTProjectile.h"
#include "SDTUtils.h"
#include "DrawDebugHelpers.h"
#include "SDTCollectible.h"
#include "GameFramework/CharacterMovementComponent.h"

ASoftDesignTrainingCharacter::ASoftDesignTrainingCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 0.0f, 540.0f);
	bUseControllerRotationYaw = false;
}

void ASoftDesignTrainingCharacter::BeginPlay()
{
	Super::BeginPlay();

	GetCapsuleComponent()->OnComponentBeginOverlap.AddDynamic(this, &ASoftDesignTrainingCharacter::OnBeginOverlap);
	m_StartingPosition = GetActorLocation();
}

void ASoftDesignTrainingCharacter::OnBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (OtherComponent->GetCollisionObjectType() == COLLISION_DEATH_OBJECT)
	{
		Die();
	}
	else if (ASDTCollectible* collectibleActor = Cast<ASDTCollectible>(OtherActor))
	{
		if (!collectibleActor->IsOnCooldown())
		{
			OnCollectPowerUp();
		}

		collectibleActor->Collect();
	}
	else if (ASoftDesignTrainingMainCharacter* mainCharacter = Cast<ASoftDesignTrainingMainCharacter>(OtherActor))
	{
		if (mainCharacter->IsPoweredUp())
			Die();
	}
}

void ASoftDesignTrainingCharacter::Die()
{
	SetActorLocation(m_StartingPosition);

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->SetMovementMode(MOVE_Walking);
	}

	if (ASDTAIController* controller = Cast<ASDTAIController>(GetController()))
	{
		controller->AtJumpSegment = false;
		controller->InAir = false;
		controller->Landing = false;
		controller->AIStateInterrupted();
	}
}