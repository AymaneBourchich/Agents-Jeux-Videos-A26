#include "SDTAIController.h"
#include "SoftDesignTraining.h"
#include "SoftDesignTrainingCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "SDTUtils.h"
#include "SDTCollectible.h"

//bool SweepDirection(UWorld* world, ASoftDesignTrainingCharacter* character, const FVector& direction, FHitResult& hit)
//{
//    FVector sourcePoint = character->GetActorLocation();
//    const float detectionDistance = 150.0f;
//    const FCollisionShape sphere = FCollisionShape::MakeSphere(character->GetCapsuleComponent()->GetScaledCapsuleRadius());
//    FCollisionQueryParams params(FName(TEXT("AvoidanceTrace")), false);
//
//    params.AddIgnoredActor(character);
//    return world->SweepSingleByChannel(hit, sourcePoint, sourcePoint + direction.GetSafeNormal2D() * detectionDistance, FQuat::Identity, ECC_WorldStatic, sphere, params);
//}



void ASDTAIController::BeginPlay()
{
    Super::BeginPlay();

    // 1. Setup object channel queries once
    DeathObjectTypes.AddObjectTypesToQuery(COLLISION_DEATH_OBJECT);
    PickupObjectTypes.AddObjectTypesToQuery(COLLISION_COLLECTIBLE);

    // 2. Setup trace parameters and ignore self once
    AvoidanceQueryParams = FCollisionQueryParams(FName(TEXT("AvoidanceTrace")), false);
    if (AActor* character = GetCharacter()) AvoidanceQueryParams.AddIgnoredActor(character);

    // 3. Cache character capsule radius & collision shapes
    if (ASoftDesignTrainingCharacter* character = Cast<ASoftDesignTrainingCharacter>(GetCharacter()))
    {
        CachedCapsuleRadius = character->GetCapsuleComponent()->GetScaledCapsuleRadius();
        WallSweepSphere = FCollisionShape::MakeSphere(CachedCapsuleRadius);
        PickupSweepSphere = FCollisionShape::MakeSphere(CachedCapsuleRadius * PickupRadiusMultiplier);
    }
}

bool ASDTAIController::sweepDirection(UWorld* world, FVector characterLocation, const FVector& direction, FHitResult& hit) const
{
    const float detectionDistance = 150.0f;
    FCollisionQueryParams params(FName(TEXT("AvoidanceTrace")), false);

    return world->SweepSingleByChannel(hit, characterLocation, characterLocation + direction.GetSafeNormal2D() * detectionDistance, FQuat::Identity, ECC_WorldStatic, WallSweepSphere, AvoidanceQueryParams);
}


void ASDTAIController::Tick(float deltaTime)
{
    Super::Tick(deltaTime);

    ASoftDesignTrainingCharacter* character = Cast<ASoftDesignTrainingCharacter>(GetCharacter());

    if (!character || deltaTime <= 0.0f)
    {
        return;
    }

    UWorld* world= GetWorld();

    if (avoidanceDirection.IsNearlyZero())
    {
        avoidanceDirection = character->GetActorForwardVector().GetSafeNormal2D();
    }

    if (currentSweepDirection.IsNearlyZero())
    {
        currentSweepDirection = avoidanceDirection;
    }

    FVector desiredDirection = avoidanceDirection;

    const FVector sourcePoint = character->GetActorLocation();
    const float detectionDistance = 150.0f;
    const float radius = character->GetCapsuleComponent()->GetScaledCapsuleRadius();

    FCollisionQueryParams params(FName(TEXT("AvoidanceTrace")), false);

    params.AddIgnoredActor(character);

    const FCollisionShape sphere = FCollisionShape::MakeSphere(radius);

    const FCollisionShape pickupSphere = FCollisionShape::MakeSphere(radius * 1.5f);

    FCollisionObjectQueryParams deathObjectTypes;
    deathObjectTypes.AddObjectTypesToQuery(COLLISION_DEATH_OBJECT);

    FCollisionObjectQueryParams pickupObjectTypes;
    pickupObjectTypes.AddObjectTypesToQuery(COLLISION_COLLECTIBLE);

    /*auto sweepDirection = [&](const FVector& direction, FHitResult& hit)
        {
            return world->SweepSingleByChannel(hit, sourcePoint, sourcePoint + direction.GetSafeNormal2D() * detectionDistance, FQuat::Identity, ECC_WorldStatic, sphere, params);
        };*/

    auto sweepFloor = [&](const FVector& direction, FHitResult& hit)
        {
            const FVector floorStart =
                sourcePoint
                + direction.GetSafeNormal2D() * detectionDistance;

            const FVector floorEnd =
                floorStart - FVector(0.0f, 0.0f, 200.0f);

            return world->SweepSingleByObjectType(
                hit,
                floorStart,
                floorEnd,
                FQuat::Identity,
                deathObjectTypes,
                sphere,
                params);
        };

    // Used a wider frontal sphere for pickup detection, might switch to sphere around agent itself
    auto sweepPickup = [&](const FVector& direction, FHitResult& hit)
        {
            const FVector endPoint =
                sourcePoint
                + direction.GetSafeNormal2D() * pickupDetectionDistance;

            const bool foundPickup = world->SweepSingleByObjectType(
                hit,
                sourcePoint,
                endPoint,
                FQuat::Identity,
                pickupObjectTypes,
                pickupSphere,
                params);

            if (foundPickup)
            {
                // Magenta sphere to visualize collision point when pickup is found, kinda clunky tho
                DrawDebugSphere(
                    world,
                    hit.Location,
                    pickupSphere.GetSphereRadius(),
                    24,
                    FColor::Magenta,
                    false,
                    -1.0f);
            }

            return foundPickup;
        };

    auto directionIsClear = [&](const FVector& direction)
        {
            FHitResult wallHit;
            FHitResult floorHit;

            const bool wallBlocked =
                sweepDirection(world, sourcePoint, direction, wallHit);

            const bool floorDangerous =
                sweepFloor(direction, floorHit);

            return !wallBlocked && !floorDangerous;
        };

    FHitResult frontHit;
    FHitResult floorHit;
    FHitResult pickupHit;

    const bool hasHit = sweepDirection(world, sourcePoint, desiredDirection, frontHit);

    const bool hasDeathFloorAhead = sweepFloor(desiredDirection, floorHit);

    const bool hasPickupAhead = sweepPickup(desiredDirection, pickupHit);

    float speedMultiplier = 1.0f;

    FVector pickupDirection = FVector::ZeroVector;
    bool canPursuePickup = false;

    if (hasPickupAhead)
    {
        ASDTCollectible* pickup = Cast<ASDTCollectible>(pickupHit.GetActor());

        if (pickup && !pickup->IsOnCooldown())
        {
            pickupDirection = (pickup->GetActorLocation() - sourcePoint).GetSafeNormal2D();
            canPursuePickup = !pickupDirection.IsNearlyZero();
        }
    }

    // Death floor avoidance is the number 1 priority currently
    const bool mustAvoid = hasDeathFloorAhead || hasHit;

    if (mustAvoid)
    {
        FVector obstacleNormal = FVector::ZeroVector;

        if (hasDeathFloorAhead)
        {
            obstacleNormal =- desiredDirection.GetSafeNormal2D();
        }
        else if (frontHit.bStartPenetrating || FMath::Abs(frontHit.ImpactNormal.Z) > 0.5f)
        {
            speedMultiplier = 0.0f;
        }
        else
        {
            obstacleNormal = frontHit.ImpactNormal.GetSafeNormal2D();
        }

        if (!obstacleNormal.IsNearlyZero())
        {
            DrawDebugLine(world,  frontHit.ImpactPoint, frontHit.ImpactPoint + obstacleNormal * 100.0f, FColor::Yellow, false, -1.0f, 0, 3.0f);

            FVector tangent = FVector::CrossProduct(obstacleNormal, FVector::UpVector).GetSafeNormal();

            if (FVector::DotProduct(tangent, desiredDirection) < 0.0f)
            {
                tangent *= -1.0f;
            }

            FHitResult firstWallHit;
            FHitResult secondWallHit;
            FHitResult firstFloorHit;
            FHitResult secondFloorHit;

            const bool firstBlocked = sweepDirection(world, sourcePoint, tangent, firstWallHit);

            const bool secondBlocked = sweepDirection(world, sourcePoint, -tangent, secondWallHit);

            const bool firstDangerous = sweepFloor(tangent, firstFloorHit);

            const bool secondDangerous = sweepFloor(-tangent, secondFloorHit);

            const float firstClearance = firstBlocked ? firstWallHit.Distance : detectionDistance;

            const float secondClearance = secondBlocked ? secondWallHit.Distance : detectionDistance;

            const bool firstUsable = !firstDangerous && firstClearance >= 40.0f;

            const bool secondUsable = !secondDangerous && secondClearance >= 40.0f;

            if (firstUsable || secondUsable)
            {
                if (secondUsable && (!firstUsable || secondClearance > firstClearance + 10.0f))
                {
                    tangent *= -1.0f;
                }

                desiredDirection = tangent;
                speedMultiplier = 0.6f;
            }
            else
            {
                const FVector backwardDirection = -desiredDirection;

                if (directionIsClear(backwardDirection) )
                {
                    desiredDirection = backwardDirection;
                    speedMultiplier = 0.6f;
                }
                else
                {
                    speedMultiplier = 0.0f;
                }
            }
        }
    }

    else if (canPursuePickup)
    {
        desiredDirection = pickupDirection;
        speedMultiplier = 1.0f;
    }

    avoidanceDirection = desiredDirection;

    const FRotator sweepRotation =FMath::RInterpConstantTo(currentSweepDirection.Rotation(), desiredDirection.Rotation(), deltaTime, sweepTurnSpeed);

    currentSweepDirection = sweepRotation.Vector().GetSafeNormal2D();

    FHitResult visibleWallHit;
    FHitResult visibleFloorHit;

    const bool visibleWallDetected = sweepDirection(world, sourcePoint, currentSweepDirection, visibleWallHit);

    const bool visibleFloorDetected =sweepFloor(currentSweepDirection, visibleFloorHit);

    const FVector visibleEnd = sourcePoint + currentSweepDirection * detectionDistance;

    DrawDebugLine(world, sourcePoint, visibleEnd, visibleWallDetected ? FColor::Red : FColor::Green, false, -1.0f, 0, 3.0f);

    DrawDebugLine(world, visibleEnd, visibleEnd - FVector(0.0f, 0.0f, 200.0f), visibleFloorDetected? FColor::Red : FColor::Green, false, -1.0f, 0, 2.0f);

    DrawDebugDirectionalArrow(world, sourcePoint, sourcePoint + currentSweepDirection * 100.0f, 20.0f, FColor::Cyan, false, -1.0f, 0, 3.0f);

    character->updateMovement(desiredDirection * speedMultiplier, deltaTime);
}