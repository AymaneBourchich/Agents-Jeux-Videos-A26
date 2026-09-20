// Fill out your copyright notice in the Description page of Project Settings.

#include "SDTAIController.h"
#include "SoftDesignTraining.h"
#include "SoftDesignTrainingCharacter.h"




void ASDTAIController::Tick(float deltaTime)
{
	Super::Tick(deltaTime);

	ASoftDesignTrainingCharacter* customCharacter = Cast<ASoftDesignTrainingCharacter>(GetCharacter());
	if (customCharacter == nullptr)
	{
		return;
	}

	float time = GetWorld()->GetTimeSeconds();

	// Combine cos and sin with different time multipliers for pseudo-random curves
	float x = FMath::Cos(time * 1.2f);
	float y = FMath::Sin(time * 0.7f);

	//customCharacter->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	FVector desiredDirection = FVector(x, y, 0.0f).GetSafeNormal();

	customCharacter->updateMovement(desiredDirection, deltaTime);

}




