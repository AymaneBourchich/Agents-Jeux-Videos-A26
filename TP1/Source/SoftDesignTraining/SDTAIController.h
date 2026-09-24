// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "SDTUtils.h"

#include "SDTAIController.generated.h"

/**
 * 
 */
UCLASS(ClassGroup = AI, config = Game)
class SOFTDESIGNTRAINING_API ASDTAIController : public AAIController
{
    GENERATED_BODY()
public:
    virtual void Tick(float deltaTime) override;

private:
    FVector avoidanceDirection = FVector::ZeroVector;
    FVector currentSweepDirection = FVector::ZeroVector;

    float sweepTurnSpeed = 90.0f;
    float pickupDetectionDistance = 300.0f;
};
