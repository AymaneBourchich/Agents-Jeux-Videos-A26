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
    UPROPERTY(EditAnywhere, Category = "AI Steering") float PlayerDetectionDistance = 450.0f;
    UPROPERTY(EditAnywhere, Category = "AI Steering") float PickupRadiusMultiplier = 1.5f;
    UPROPERTY(EditAnywhere, Category = "AI Steering") float PlayerDetectionRadiusMultiplier = 2.0f;

    
    FCollisionObjectQueryParams DeathObjectTypes;
    FCollisionObjectQueryParams PickupObjectTypes;
    FCollisionQueryParams AvoidanceQueryParams;
    FCollisionObjectQueryParams PlayerObjectTypes;

    
    float CachedCapsuleRadius = 42.0f;
    FCollisionShape WallSweepSphere;
    FCollisionShape PickupSweepSphere;
    FCollisionShape PlayerDetectionSphere;

    bool sweepDirection(const FVector& characterLocation, const FVector& direction, FHitResult& hit) const;
    bool sweepFloor(const FVector& characterLocation, const FVector& direction, FHitResult& hit) const;
    bool sweepPickup(const FVector& characterLocation, const FVector& direction, FHitResult& hit) const;
    bool sweepPlayer(const FVector& characterLocation, const FVector& direction, FHitResult& hit) const;

    bool isDirectionClear(const FVector& characterLocation, const FVector& direction) const;

    FVector resolvePickupDecision(const FVector& characterLocation, bool hasPickupAhead, FHitResult& pickupHit, bool& canPursuePickup);
    FVector computeObstacleNormal(const bool HasDeathFloorAhead, const FVector& desiredDirection, float& speedMultiplier, FHitResult& frontHit);
    FVector computeTangent(const FVector& obstacleNormal, const FVector& desiredDirection);
    FVector resolveEscapeDirection(const FVector& characterLocation, const FVector& desiredDirection, FVector& tangent, float& speedMultiplier);


};
