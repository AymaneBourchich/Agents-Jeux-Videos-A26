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

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditAnywhere, Category = "AI Steering") float DetectionDistance = 150.0f;
    UPROPERTY(EditAnywhere, Category = "AI Steering") float PickupRadiusMultiplier = 1.5f;

    // Persistent collision settings initialized once
    FCollisionObjectQueryParams DeathObjectTypes;
    FCollisionObjectQueryParams PickupObjectTypes;
    FCollisionQueryParams AvoidanceQueryParams;

    // Cached radius and shapes
    float CachedCapsuleRadius = 42.0f;
    FCollisionShape WallSweepSphere;
    FCollisionShape PickupSweepSphere;

    bool sweepDirection(UWorld* world, FVector characterLocation, const FVector& direction, FHitResult& hit) const;
    bool sweepFloor(UWorld* world, FVector characterLocation, const FVector& direction, FHitResult& hit) const;
    bool sweepPickup(UWorld* world, FVector characterLocation, const FVector& direction, FHitResult& hit) const;
    bool isDirectionClear(UWorld* world, FVector characterLocation, const FVector& direction) const;

    void resolvePickupDecision(bool hasPickupAhead, FVector characterLocation,  FHitResult pickupHit, FVector& pickupDirection, bool& canPursuePickup);
    void tryGetObstacleNormal(const bool HasDeathFloor, FVector& obstacleNormal, const FVector desiredDirection, float& speedMultiplier, FHitResult frontHit);
};
