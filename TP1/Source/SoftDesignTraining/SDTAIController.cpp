// Fill out your copyright notice in the Description page of Project Settings.

#include "SDTAIController.h"
#include "SoftDesignTraining.h"
#include "SoftDesignTrainingCharacter.h"
#include "SDTUtils.h"
#include "DrawDebugHelpers.h"




void ASDTAIController::Tick(float deltaTime)
{
	Super::Tick(deltaTime);

	ASoftDesignTrainingCharacter* customCharacter = Cast<ASoftDesignTrainingCharacter>(GetCharacter());
	if (customCharacter == nullptr)
	{
		return;
	}

	float time = GetWorld()->GetTimeSeconds();
	float maxWiggleDegrees = 20.0f;
	float angleOffset = FMath::Sin(time * 1.2f) * maxWiggleDegrees;

	// Rotate the forward vector by the angle offset around the Z (Yaw) axis
	FRotator wiggleRotation = FRotator(0.0f, angleOffset, 0.0f);
	FVector desiredDirection = wiggleRotation.RotateVector(customCharacter->GetActorForwardVector());


	FVector sourcePoint = customCharacter->GetActorLocation();
	float detectionDistance = 250.0f;
	FVector targetPoint = sourcePoint + (desiredDirection * detectionDistance);

	FHitResult hitResult;
	FCollisionQueryParams traceParams(FName(TEXT("AvoidanceTrace")), true);
	traceParams.AddIgnoredActor(customCharacter); // Ignore self!

	bool hasHitWall = GetWorld()->LineTraceSingleByChannel(
		hitResult,
		sourcePoint,
		targetPoint,
		ECC_WorldStatic, // Only detect static obstacles/walls
		traceParams
	);

	FColor debugColor = hasHitWall ? FColor::Red : FColor::Green;
	DrawDebugLine(GetWorld(), sourcePoint, targetPoint, debugColor, false, -1.0f, 0, 3.0f);

	float speedMultiplier = 1.0f;

	if (hasHitWall)
	{
		FVector slideDirection = FVector::VectorPlaneProject(desiredDirection, hitResult.ImpactNormal).GetSafeNormal();

		desiredDirection = (slideDirection + (hitResult.ImpactNormal * 0.7f)).GetSafeNormal();

		DrawDebugLine(GetWorld(), hitResult.ImpactPoint, hitResult.ImpactPoint + (hitResult.ImpactNormal * 50.0f), FColor::Yellow, false, -1.0f, 0, 2.0f); 

		speedMultiplier = FMath::Clamp(hitResult.Distance / detectionDistance, 0.2f, 1.0f);
	}

	customCharacter->updateMovement(desiredDirection * speedMultiplier, deltaTime);

}




