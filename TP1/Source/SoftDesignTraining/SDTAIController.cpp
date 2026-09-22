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
	FVector desiredDirection = customCharacter->GetActorForwardVector();


	FVector sourcePoint = customCharacter->GetActorLocation();
	float detectionDistance = 350.0f;
	FVector targetPoint = sourcePoint + (desiredDirection * detectionDistance);

	FHitResult hitResult;
	FCollisionQueryParams traceParams(FName(TEXT("AvoidanceTrace")), true);
	traceParams.AddIgnoredActor(customCharacter); // Ignore self!

	float characterRadius = 42.0f;
	FCollisionShape sweepShape = FCollisionShape::MakeSphere(characterRadius);

	bool hasHitWall = GetWorld()->SweepSingleByChannel(
		hitResult,
		sourcePoint,
		targetPoint,
		FQuat::Identity,
		ECC_WorldStatic, // Only detect static obstacles/walls
		sweepShape,
		traceParams
	);

	FColor debugColor = hasHitWall ? FColor::Red : FColor::Green;
	DrawDebugLine(GetWorld(), sourcePoint, targetPoint, debugColor, false, -1.0f, 0, 3.0f);

	float speedMultiplier = 1.0f;

	if (hasHitWall)
	{

		FVector hitNormal = hitResult.ImpactNormal.IsZero() ? (sourcePoint - hitResult.ImpactPoint).GetSafeNormal() : hitResult.ImpactPoint;

		FVector slideDirection = FVector::VectorPlaneProject(desiredDirection, hitNormal).GetSafeNormal();

		desiredDirection = (slideDirection * 2.0f + hitNormal * 0.8f).GetSafeNormal();

		DrawDebugSphere(GetWorld(), hitResult.Location, characterRadius, 12, FColor::Red, false, -1.0f);

		speedMultiplier = FMath::Clamp(hitResult.Distance / detectionDistance, 0.5f, 1.0f);
	}

	customCharacter->updateMovement(desiredDirection * speedMultiplier, deltaTime);

}




