// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "SDTUtils.h"

#include "SDTAIController.generated.h"

/**
 * 
 */
struct FSteeringOutput
{
    FVector Direction = FVector::ZeroVector;
    float SpeedMultiplier = 1.0f;
};

UCLASS(ClassGroup = AI, config = Game)
class SOFTDESIGNTRAINING_API ASDTAIController : public AAIController
{
    GENERATED_BODY()
public:
    virtual void Tick(float deltaTime) override;

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditAnywhere, Category = "AI Steering") float DetectionDistance = 150.0f;
    UPROPERTY(EditAnywhere, Category = "AI Steering") float PickupDetectionDistance = 150.0f;
    UPROPERTY(EditAnywhere, Category = "AI Steering") float PickupRadiusMultiplier = 5.0f;
    UPROPERTY(EditAnywhere, Category = "AI Steering") float SweepTurnSpeed = 90.0f;

private:
    FVector AvoidanceDirection = FVector::ZeroVector;
    FVector CurrentSweepDirection = FVector::ZeroVector;

    // Persistent collision settings initialized once
    FCollisionObjectQueryParams DeathObjectTypes;
    FCollisionObjectQueryParams PickupObjectTypes;
    FCollisionObjectQueryParams PawnObjectTypes;
    FCollisionQueryParams AvoidanceQueryParams;

    // Cached radius and shapes
    float CachedCapsuleRadius = 42.0f;
    FCollisionShape WallSweepSphere;
    FCollisionShape DetectionSphere;

    //  Sensing helpers
    bool SweepDirection(const FVector& Origin, const FVector& Direction, FHitResult& OutHit) const;
    bool SweepFloor(const FVector& Origin, const FVector& Direction, FHitResult& OutHit) const;
    bool SweepPickup(const FVector& Origin, const FVector& Direction, FHitResult& OutHit) const;
    bool SweepPlayer(const FVector& characterLocation, const FVector& direction, FHitResult& hit) const;
    bool IsDirectionClear(const FVector& Origin, const FVector& Direction) const;

    // Decision-making pipeline
    FSteeringOutput DecideSteering(const FVector& Origin, const FVector& CurrentDesiredDir);
    bool TrySeekPickup(const FVector& Origin, const FVector& DesiredDir, FSteeringOutput& OutSteering);
    bool TryFollowPlayer(const FVector& Origin, const FVector& CurrentDesiredDir, FSteeringOutput& OutSteering) const;
    bool TryAvoidPlayer(const FVector& Origin, const FVector& CurrentDesiredDir, FSteeringOutput& OutSteering) const;
    bool TryAvoidDeathTraps(const FVector& Origin, const FVector& DesiredDir, FSteeringOutput& OutSteering) const;
    bool TryAvoidWalls(const FVector& Origin, const FVector& DesiredDir, FSteeringOutput& OutSteering) const;

    // Obstacle avoidance 
    FVector ComputeObstacleNormal(bool bHasDeathFloor, const FVector& DesiredDir, const FHitResult& FrontHit, float& OutSpeedMultiplier) const;
    FVector ComputeTangent(const FVector& Normal, const FVector& DesiredDir) const;
    FVector ResolveEscapeDirection(const FVector& Origin, const FVector& DesiredDir, const FVector& WallTangent, float& OutSpeedMultiplier) const;

    // Debug
    void DrawSensorDebug(const FVector& Origin, float DeltaTime, const FVector& TargetDir);
};
