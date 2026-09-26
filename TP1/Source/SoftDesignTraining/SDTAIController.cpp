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

    state = STATE::WANDER;

    // 1. Setup object channel queries once
    DeathObjectTypes.AddObjectTypesToQuery(COLLISION_DEATH_OBJECT);
    PickupObjectTypes.AddObjectTypesToQuery(COLLISION_COLLECTIBLE);
    PlayerObjectTypes.AddObjectTypesToQuery(ECC_Pawn);

    // 2. Setup trace parameters and ignore self once
    AvoidanceQueryParams = FCollisionQueryParams(FName(TEXT("AvoidanceTrace")), false);
    if (AActor* character = GetCharacter()) AvoidanceQueryParams.AddIgnoredActor(character);

    // 3. Cache character capsule radius & collision shapes
    if (ASoftDesignTrainingCharacter* character = Cast<ASoftDesignTrainingCharacter>(GetCharacter()))
    {
        CachedCapsuleRadius = character->GetCapsuleComponent()->GetScaledCapsuleRadius();
        WallSweepSphere = FCollisionShape::MakeSphere(CachedCapsuleRadius);
        PickupSweepSphere = FCollisionShape::MakeSphere(CachedCapsuleRadius * PickupRadiusMultiplier);
        PlayerDetectionSphere = FCollisionShape::MakeSphere(CachedCapsuleRadius * PlayerDetectionRadiusMultiplier);
    }
}

bool ASDTAIController::sweepDirection(const FVector& characterLocation, const FVector& direction, FHitResult& hit) const
{
    return GetWorld()->SweepSingleByChannel(hit, characterLocation, characterLocation + direction.GetSafeNormal2D() * DetectionDistance, FQuat::Identity, ECC_WorldStatic, WallSweepSphere, AvoidanceQueryParams);
}

bool ASDTAIController::sweepFloor(const FVector& characterLocation, const FVector& direction, FHitResult& hit) const
{
    const FVector floorStart = characterLocation + direction.GetSafeNormal2D() * DetectionDistance;

    const FVector floorEnd = floorStart - FVector(0.0f, 0.0f, 200.0f);

    return GetWorld()->SweepSingleByObjectType(hit, floorStart, floorEnd, FQuat::Identity, DeathObjectTypes, WallSweepSphere, AvoidanceQueryParams);
}

bool ASDTAIController::sweepPickup(const FVector& characterLocation, const FVector& direction, FHitResult& hit) const
{
    const FVector endPoint = characterLocation + direction.GetSafeNormal2D() * pickupDetectionDistance;

    const bool foundPickup = GetWorld()->SweepSingleByObjectType(hit, characterLocation, endPoint, FQuat::Identity, PickupObjectTypes, PickupSweepSphere, AvoidanceQueryParams);

    if (foundPickup)
    {
        DrawDebugSphere(GetWorld(), hit.Location, PickupSweepSphere.GetSphereRadius(), 24, FColor::Magenta, false, -1.0f);
    }

    return foundPickup;
}

bool ASDTAIController::sweepPlayer(const FVector& characterLocation, FHitResult& hit) const
{
    const FVector sweepEnd = characterLocation + FVector(0.0f, 0.0f, 1.0f);

    DrawDebugSphere(GetWorld(), characterLocation, PlayerDetectionSphere.GetSphereRadius(), 24, FColor::Yellow, false, -1.0f, 0, 1.5f);

    TArray<FHitResult> hitResults;

    const bool foundPawns = GetWorld()->SweepMultiByObjectType(
        hitResults,
        characterLocation,
        sweepEnd,
        FQuat::Identity,
        PlayerObjectTypes,
        PlayerDetectionSphere,
        AvoidanceQueryParams
    );

    if (foundPawns)
    {
        for (const FHitResult& currentHit : hitResults)
        {
            APawn* hitPawn = Cast<APawn>(currentHit.GetActor());

            if (hitPawn && hitPawn->IsPlayerControlled())
            {
                const FVector eyeOffset(0.0f, 0.0f, 50.0f);
                const FVector startPos = characterLocation + eyeOffset;
                const FVector targetPos = hitPawn->GetActorLocation() + eyeOffset;

                // --- CRITICAL FIX: Ignore BOTH the AI and the target Player ---
                FCollisionQueryParams losParams = AvoidanceQueryParams;
                losParams.AddIgnoredActor(hitPawn);

                FHitResult losHit;
                const bool bWallInWay = GetWorld()->LineTraceSingleByChannel(
                    losHit,
                    startPos,
                    targetPos,
                    ECC_WorldStatic,
                    losParams
                );

                if (!bWallInWay)
                {
                    hit = currentHit;
                    DrawDebugLine(GetWorld(), startPos, targetPos, FColor::Red, false, -1.0f, 0, 3.0f);
                    return true;
                }
                else
                {
                    // Debug silver line to show what exact obstacle blocked LOS
                    DrawDebugLine(GetWorld(), startPos, losHit.ImpactPoint, FColor::Silver, false, -1.0f, 0, 2.0f);
                }
            }
        }
    }

    return false;
}

bool ASDTAIController::isDirectionClear(const FVector& characterLocation, const FVector& direction) const
{
    FHitResult wallHit;
    FHitResult floorHit;

    const bool wallBlocked = sweepDirection(characterLocation, direction, wallHit);
    const bool floorDangerous = sweepFloor(characterLocation, direction, floorHit);

    return !wallBlocked && !floorDangerous;

}

FVector ASDTAIController::resolvePickupDecision(const FVector& characterLocation, bool hasPickupAhead,  FHitResult& pickupHit, bool& canPursuePickup)
{
    if (hasPickupAhead)
    {
        ASDTCollectible* pickup = Cast<ASDTCollectible>(pickupHit.GetActor());

        if (pickup && !pickup->IsOnCooldown())
        {
            FVector pickupDirection = (pickup->GetActorLocation() - characterLocation).GetSafeNormal2D();
            canPursuePickup = !pickupDirection.IsNearlyZero();
            return pickupDirection;
        }
    }
    return FVector::ZeroVector;

}

FVector ASDTAIController::resolveWallNormal(float& speedMultiplier, const FHitResult& frontHit)
{
    if (frontHit.bStartPenetrating || FMath::Abs(frontHit.ImpactNormal.Z) > 0.5f)
    {
        speedMultiplier = 0.0f;
        return FVector::ZeroVector;
    }
    else
    {
        return frontHit.ImpactNormal.GetSafeNormal2D();
    }
}

FVector ASDTAIController::computeObstacleNormal(const FVector& desiredDirection, float& speedMultiplier, const FHitResult& frontHit)
{
    if (state == STATE::AVOID_TRAP)
    {
        return -desiredDirection.GetSafeNormal2D();
    }
    else // potential risk of him leaking in here with any other state
    {
        return resolveWallNormal(speedMultiplier, frontHit);
    }
    

}

FVector ASDTAIController::computeTangent(const FVector& obstacleNormal, const FVector& desiredDirection)
{
    FVector tangent = FVector::CrossProduct(obstacleNormal, FVector::UpVector).GetSafeNormal();

    if (FVector::DotProduct(tangent, desiredDirection) < 0.0f)
    {
        tangent *= -1.0f;
    }

    return tangent;

}

FVector ASDTAIController::resolveEscapeDirection(const FVector& characterLocation, const FVector& desiredDirection,const FVector& obstacleNormal, float& speedMultiplier)
{

    FVector tangent = computeTangent(obstacleNormal, desiredDirection);

    FVector escapeDirection; 

    FHitResult firstWallHit;
    FHitResult secondWallHit;

    FHitResult firstFloorHit;
    FHitResult secondFloorHit;

    const bool isEscape1Blocked = sweepDirection(characterLocation, tangent, firstWallHit);
    const bool isEscape2Blocked = sweepDirection(characterLocation, -tangent, secondWallHit);

    const bool isEscape1Deadly = sweepFloor(characterLocation, tangent, firstFloorHit);
    const bool isEscape2Deadly = sweepFloor(characterLocation, -tangent, secondFloorHit);

    const float escape1Distance = isEscape1Blocked ? firstWallHit.Distance : DetectionDistance;
    const float escape2Distance = isEscape2Blocked ? secondWallHit.Distance : DetectionDistance;

    const bool isEscape1Usable = !isEscape1Deadly && escape1Distance >= 40.0f;
    const bool isEscape2Usable = !isEscape2Deadly && escape2Distance >= 40.0f;

    if (isEscape1Usable || isEscape2Usable)
    {
        if (isEscape2Usable && (!isEscape1Usable || escape2Distance > escape1Distance + 10.0f))
        {
            tangent *= -1.0f;
        }

        escapeDirection = tangent;
        speedMultiplier = 0.6f;
    }
    else
    {
        const FVector backwardDirection = -desiredDirection;

        if (isDirectionClear(characterLocation, backwardDirection))
        {
            escapeDirection = backwardDirection;
            speedMultiplier = 0.6f;
        }
        else
        {
            speedMultiplier = 0.0f;
        }
    }

    return escapeDirection;

}

void ASDTAIController::resolveState(const bool hasTrapAhead, const bool hasWallAhead, const bool hasSeenPlayer, const bool hasPickupAhead)
{
    if (hasTrapAhead) 
    {
        state = STATE::AVOID_TRAP;
    }
    else if (hasWallAhead) 
    {
        state = STATE::AVOID_WALL;
    }
    else if (hasSeenPlayer)
    {
        state = STATE::CHASE_PLAYER;

    }
    else if (hasPickupAhead)
    {
        state = STATE::GATHER_PICKUP;
    }
}

void ASDTAIController::handleAvoidance(const FVector& characterLocation, FVector& desiredDirection, float& speedMultiplier, const FHitResult& frontHit)
{
    FVector obstacleNormal = computeObstacleNormal(desiredDirection, speedMultiplier, frontHit);

    if (!obstacleNormal.IsNearlyZero())
    {
        DrawDebugLine(GetWorld(), frontHit.ImpactPoint, frontHit.ImpactPoint + obstacleNormal * 100.0f, FColor::Yellow, false, -1.0f, 0, 3.0f);
        desiredDirection = resolveEscapeDirection(characterLocation, desiredDirection, obstacleNormal, speedMultiplier);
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
    FHitResult playerHit;

    
    const bool hasDeathFloorAhead = sweepFloor(currentActorLocation, desiredDirection, floorHit);
    const bool hasWallAhead = sweepDirection(currentActorLocation, desiredDirection, frontHit);
    const bool hasSeenPlayer = sweepPlayer(currentActorLocation, playerHit);
    const bool hasPickupAhead = sweepPickup(currentActorLocation, desiredDirection, pickupHit);
    

    float speedMultiplier = 1.0f;

    bool canPursuePickup = false; //should be made an attribute ?

    FVector pickupDirection = resolvePickupDecision(currentActorLocation, hasPickupAhead,  pickupHit, canPursuePickup);

    resolveState(hasDeathFloorAhead, hasWallAhead, hasSeenPlayer, hasPickupAhead);

    if (state == STATE::AVOID_WALL || state == STATE::AVOID_TRAP)
    {
        handleAvoidance(currentActorLocation, desiredDirection, speedMultiplier, frontHit);
    }

    else if (state == STATE::CHASE_PLAYER) 
    {
        if (AActor* targetPlayer = playerHit.GetActor())
        {
            const FVector playerDirection = (targetPlayer->GetActorLocation() - currentActorLocation).GetSafeNormal2D();

            if (!playerDirection.IsNearlyZero())
            {
                desiredDirection = playerDirection;
                speedMultiplier = 5.0f;

                DrawDebugDirectionalArrow(GetWorld(), currentActorLocation, currentActorLocation + desiredDirection * 150.0f, 30.0f, FColor::Red, false, -1.0f, 0, 4.0f);
            }
        }
    }

    else if (canPursuePickup)
    {
        desiredDirection = pickupDirection;
        speedMultiplier = 1.0f;
    }

    avoidanceDirection = desiredDirection;
    const FRotator sweepRotation = FMath::RInterpConstantTo(currentSweepDirection.Rotation(), desiredDirection.Rotation(), deltaTime, sweepTurnSpeed);
    currentSweepDirection = sweepRotation.Vector().GetSafeNormal2D();

    character->updateMovement(desiredDirection * speedMultiplier, deltaTime);



    FHitResult visibleWallHit;
    FHitResult visibleFloorHit;

    const bool visibleWallDetected = sweepDirection(currentActorLocation, currentSweepDirection, visibleWallHit);
    const bool visibleFloorDetected = sweepFloor(currentActorLocation, currentSweepDirection, visibleFloorHit);

    const FVector visibleEnd = currentActorLocation + currentSweepDirection * DetectionDistance;

    DrawDebugLine(GetWorld(), currentActorLocation, visibleEnd, visibleWallDetected ? FColor::Red : FColor::Green, false, -1.0f, 0, 3.0f);

    DrawDebugLine(GetWorld(), visibleEnd, visibleEnd - FVector(0.0f, 0.0f, 200.0f), visibleFloorDetected ? FColor::Red : FColor::Green, false, -1.0f, 0, 2.0f);

    DrawDebugDirectionalArrow(GetWorld(), currentActorLocation, currentActorLocation + currentSweepDirection * 100.0f, 20.0f, FColor::Cyan, false, -1.0f, 0, 3.0f);

    
}