#include "SDTAIController.h"
#include "SoftDesignTraining.h"
#include "SoftDesignTrainingCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "SDTUtils.h"
#include "SDTCollectible.h"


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
    return world->SweepSingleByChannel(hit, characterLocation, characterLocation + direction.GetSafeNormal2D() * DetectionDistance, FQuat::Identity, ECC_WorldStatic, WallSweepSphere, AvoidanceQueryParams);
}

bool ASDTAIController::sweepFloor(UWorld* world, FVector characterLocation, const FVector& direction, FHitResult& hit) const
{
    const FVector floorStart = characterLocation + direction.GetSafeNormal2D() * DetectionDistance;

    const FVector floorEnd = floorStart - FVector(0.0f, 0.0f, 200.0f);

    return world->SweepSingleByObjectType(hit, floorStart, floorEnd, FQuat::Identity, DeathObjectTypes, WallSweepSphere, AvoidanceQueryParams);
}

bool ASDTAIController::sweepPickup(UWorld* world, FVector characterLocation, const FVector& direction, FHitResult& hit) const
{
    const FVector endPoint = characterLocation + direction.GetSafeNormal2D() * pickupDetectionDistance;

    const bool foundPickup = world->SweepSingleByObjectType(hit, characterLocation, endPoint, FQuat::Identity, PickupObjectTypes, PickupSweepSphere, AvoidanceQueryParams);

    if (foundPickup)
    {
        DrawDebugSphere(world, hit.Location, PickupSweepSphere.GetSphereRadius(), 24, FColor::Magenta, false, -1.0f);
    }

    return foundPickup;
}

bool ASDTAIController::isDirectionClear(UWorld* world, FVector characterLocation, const FVector& direction) const
{
    FHitResult wallHit;
    FHitResult floorHit;

    const bool wallBlocked = sweepDirection(world, characterLocation, direction, wallHit);
    const bool floorDangerous = sweepFloor(world, characterLocation, direction, floorHit);

    return !wallBlocked && !floorDangerous;

}

void ASDTAIController::resolvePickupDecision(bool hasPickupAhead, FVector characterLocation, FHitResult pickupHit, FVector& pickupDirection, bool& canPursuePickup)
{
    if (hasPickupAhead)
    {
        ASDTCollectible* pickup = Cast<ASDTCollectible>(pickupHit.GetActor());

        if (pickup && !pickup->IsOnCooldown())
        {
            pickupDirection = (pickup->GetActorLocation() - characterLocation).GetSafeNormal2D();
            canPursuePickup = !pickupDirection.IsNearlyZero();
        }
    }

}

void ASDTAIController::tryGetObstacleNormal(const bool hasDeathFloorAhead, FVector& obstacleNormal, const FVector desiredDirection, float& speedMultiplier, FHitResult frontHit)
{
    if (hasDeathFloorAhead)
    {
        obstacleNormal = -desiredDirection.GetSafeNormal2D();
    }
    else if (frontHit.bStartPenetrating || FMath::Abs(frontHit.ImpactNormal.Z) > 0.5f)
    {
        speedMultiplier = 0.0f;
    }
    else
    {
        obstacleNormal = frontHit.ImpactNormal.GetSafeNormal2D();
    }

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

    const FVector currentActorLocation = character->GetActorLocation();

    FHitResult frontHit;
    FHitResult floorHit;
    FHitResult pickupHit;

    const bool hasHit = sweepDirection(world, currentActorLocation, desiredDirection, frontHit);
    const bool hasDeathFloorAhead = sweepFloor(world, currentActorLocation, desiredDirection, floorHit);
    const bool hasPickupAhead = sweepPickup(world, currentActorLocation, desiredDirection, pickupHit);

    float speedMultiplier = 1.0f;

    FVector pickupDirection = FVector::ZeroVector;
    bool canPursuePickup = false; //should be made an attribute ?

    resolvePickupDecision(hasPickupAhead, currentActorLocation, pickupHit, pickupDirection, canPursuePickup);

    // Death floor avoidance is the number 1 priority currently
    const bool mustAvoid = hasDeathFloorAhead || hasHit;

    if (mustAvoid)
    {
        FVector obstacleNormal = FVector::ZeroVector;

        tryGetObstacleNormal(hasDeathFloorAhead, obstacleNormal, desiredDirection, speedMultiplier, frontHit);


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

            const bool firstBlocked = sweepDirection(world, currentActorLocation, tangent, firstWallHit);

            const bool secondBlocked = sweepDirection(world, currentActorLocation, -tangent, secondWallHit);

            const bool firstDangerous = sweepFloor(world, currentActorLocation, tangent, firstFloorHit);

            const bool secondDangerous = sweepFloor(world, currentActorLocation, -tangent, secondFloorHit);

            const float firstClearance = firstBlocked ? firstWallHit.Distance : DetectionDistance;

            const float secondClearance = secondBlocked ? secondWallHit.Distance : DetectionDistance;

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

                if (isDirectionClear(world, currentActorLocation, backwardDirection) )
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

    const bool visibleWallDetected = sweepDirection(world, currentActorLocation, currentSweepDirection, visibleWallHit);

    const bool visibleFloorDetected = sweepFloor(world, currentActorLocation, currentSweepDirection, visibleFloorHit);

    const FVector visibleEnd = currentActorLocation + currentSweepDirection * DetectionDistance;

    DrawDebugLine(world, currentActorLocation, visibleEnd, visibleWallDetected ? FColor::Red : FColor::Green, false, -1.0f, 0, 3.0f);

    DrawDebugLine(world, visibleEnd, visibleEnd - FVector(0.0f, 0.0f, 200.0f), visibleFloorDetected? FColor::Red : FColor::Green, false, -1.0f, 0, 2.0f);

    DrawDebugDirectionalArrow(world, currentActorLocation, currentActorLocation + currentSweepDirection * 100.0f, 20.0f, FColor::Cyan, false, -1.0f, 0, 3.0f);

    character->updateMovement(desiredDirection * speedMultiplier, deltaTime);
}