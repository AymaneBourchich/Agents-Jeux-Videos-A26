#include "SDTAIController.h"
#include "SoftDesignTraining.h"
#include "SoftDesignTrainingCharacter.h"
#include "SoftDesignTrainingMainCharacter.h"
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
    PawnObjectTypes.AddObjectTypesToQuery(ECollisionChannel::ECC_Pawn);

    // 2. Setup trace parameters and ignore self once
    AvoidanceQueryParams = FCollisionQueryParams(FName(TEXT("AvoidanceTrace")), false);
    if (AActor* SelfActor = GetCharacter()) AvoidanceQueryParams.AddIgnoredActor(SelfActor);

    // 3. Cache character capsule radius & collision shapes
    if (ASoftDesignTrainingCharacter* SDTCharacter = Cast<ASoftDesignTrainingCharacter>(GetCharacter()))
    {
        CachedCapsuleRadius = SDTCharacter->GetCapsuleComponent()->GetScaledCapsuleRadius();
        WallSweepSphere = FCollisionShape::MakeSphere(CachedCapsuleRadius);
        DetectionSphere = FCollisionShape::MakeSphere(CachedCapsuleRadius * PickupRadiusMultiplier);
    }
}

// -----------------------------------------------------------------------------
// SENSING
// -----------------------------------------------------------------------------

bool ASDTAIController::SweepDirection(const FVector& Origin, const FVector& Direction, FHitResult& OutHit) const
{
    const FVector EndPoint = Origin + Direction.GetSafeNormal2D() * DetectionDistance;
    return GetWorld()->SweepSingleByChannel(OutHit, Origin, EndPoint, FQuat::Identity, ECC_WorldStatic, WallSweepSphere, AvoidanceQueryParams);
}

bool ASDTAIController::SweepFloor(const FVector& Origin, const FVector& Direction, FHitResult& OutHit) const
{
    const FVector FloorStart = Origin + Direction.GetSafeNormal2D() * DetectionDistance;
    const FVector FloorEnd = FloorStart - FVector(0.0f, 0.0f, 200.0f);
    return GetWorld()->SweepSingleByObjectType(OutHit, FloorStart, FloorEnd, FQuat::Identity, DeathObjectTypes, WallSweepSphere, AvoidanceQueryParams);
}

bool ASDTAIController::SweepPickup(const FVector& Origin, const FVector& Direction, FHitResult& OutHit) const
{
    const FVector EndPoint = Origin + Direction.GetSafeNormal2D() * PickupDetectionDistance;

    return GetWorld()->SweepSingleByObjectType(OutHit, Origin, EndPoint, FQuat::Identity, PickupObjectTypes, DetectionSphere, AvoidanceQueryParams);
}

bool ASDTAIController::IsDirectionClear(const FVector& Origin, const FVector& Direction) const
{
    FHitResult WallHit, FloorHit;
    return !SweepDirection(Origin, Direction, WallHit) && !SweepFloor(Origin, Direction, FloorHit);
}

// -----------------------------------------------------------------------------
// DECISION PIPELINE
// -----------------------------------------------------------------------------

FSteeringOutput ASDTAIController::DecideSteering(const FVector& Origin, const FVector& CurrentDesiredDir)
{
    FSteeringOutput Steering;
    Steering.Direction = CurrentDesiredDir;
    Steering.SpeedMultiplier = 1.0f;

    ASoftDesignTrainingMainCharacter* MainPlayer = Cast<ASoftDesignTrainingMainCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn());
    const bool bIsPlayerPoweredUp = MainPlayer && MainPlayer->IsPoweredUp();

    // 1. Determine Behavioral Goal (Update Steering)
    if (TryAvoidDeathTraps(Origin, CurrentDesiredDir, Steering)){} // Priority 1: Death Trap
    else if (bIsPlayerPoweredUp && TryAvoidPlayer(Origin, CurrentDesiredDir, Steering)){} // Priority 2: Run Away
    else if (!bIsPlayerPoweredUp && TryFollowPlayer(Origin, CurrentDesiredDir, Steering)) {} // Priority 3: Chase
    else if (TrySeekPickup(Origin, CurrentDesiredDir, Steering)){}// Priority 4: Pickup

    // 2. Navigation Filter (Avoid walls all the time)
    TryAvoidWalls(Origin, Steering.Direction, Steering);

    return Steering;
}

bool ASDTAIController::TrySeekPickup(const FVector& Origin, const FVector& DesiredDir, FSteeringOutput& OutSteering)
{
    FHitResult PickupHit;
    if (SweepPickup(Origin, DesiredDir, PickupHit))
    {
        ASDTCollectible* Collectible = Cast<ASDTCollectible>(PickupHit.GetActor()); 
        if (Collectible)
        {
            if (!Collectible->IsOnCooldown())
            {
                DrawDebugSphere(GetWorld(), PickupHit.Location, DetectionSphere.GetSphereRadius(), 24, FColor::Magenta, false, -1.0f);

                const FVector PickupDir = (Collectible->GetActorLocation() - Origin).GetSafeNormal2D();
                if (!PickupDir.IsNearlyZero())
                {
                    OutSteering.Direction = PickupDir;
                    OutSteering.SpeedMultiplier = 1.0f;
                    return true;
                }
            }
        }
    }
    return false;
}

bool ASDTAIController::TryFollowPlayer(const FVector& Origin, const FVector& CurrentDesiredDir, FSteeringOutput& OutSteering) const
{
    ASoftDesignTrainingMainCharacter* MainPlayer = Cast<ASoftDesignTrainingMainCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn());
    if (!MainPlayer) 
    {
        return false; //If nothing to follow - why am I here?
    }

    const FVector PlayerLocation = MainPlayer->GetActorLocation();
    const float DistanceToPlayer = FVector::Dist(Origin, PlayerLocation);

    bool bIsPlayerInVisionBeam = false;

    const float VisionDistance = 1200.0f;  // Look further than the DetectionDistance because we are not blind
    const float StickinessRadius = 500.0f; // Make it more annoying - because duhhh (Yes Monsieur, I am having fun with my comments, I had more but they deleted them) 

    const float forwardOffset = CachedCapsuleRadius + 10.0f;
    const FVector startLocation = Origin + (CurrentDesiredDir.GetSafeNormal2D() * forwardOffset);
    const FVector endPoint = startLocation + (CurrentDesiredDir.GetSafeNormal2D() * VisionDistance);
    FHitResult hit;

    const bool foundPlayer = GetWorld()->SweepSingleByObjectType(
        hit,
        startLocation,
        endPoint,
        FQuat::Identity,
        FCollisionObjectQueryParams(ECollisionChannel::ECC_Pawn),
        DetectionSphere,
        AvoidanceQueryParams
    );

    if (foundPlayer && hit.GetActor() == MainPlayer)
    {
        bIsPlayerInVisionBeam = true;
    }

    const bool bIsPlayerNear = (DistanceToPlayer <= StickinessRadius);

    if (bIsPlayerInVisionBeam || bIsPlayerNear)
    {
        FHitResult sightHit; //do we have a obstacle between this AI and player relation(ship)
        FCollisionQueryParams sightParams(FName(TEXT("LineOfSightTrace")), false, GetCharacter());

        sightParams.AddIgnoredActor(MainPlayer); //ignore player so we detect only walls in the sight

        const bool bHitWall = GetWorld()->LineTraceSingleByChannel(
            sightHit,
            Origin,
            PlayerLocation,
            ECC_WorldStatic,
            sightParams
        );

		if (!bHitWall) //No wall? Go get that player! (or try to get it idk)
        {
			DrawDebugLine(GetWorld(), Origin, PlayerLocation, FColor::Green, false, -1.0f, 0, 2.0f); //debug (green = chasing)

            OutSteering.Direction = (PlayerLocation - Origin).GetSafeNormal2D();
            OutSteering.SpeedMultiplier = 1.0f;
            return true;
        }
    }

    return false;
}

bool ASDTAIController::TryAvoidPlayer(const FVector& Origin, const FVector& CurrentDesiredDir, FSteeringOutput& OutSteering) const
{
    ASoftDesignTrainingMainCharacter* MainPlayer = Cast<ASoftDesignTrainingMainCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn());
    if (!MainPlayer || !MainPlayer->IsPoweredUp()) return false;

    const FVector PlayerLocation = MainPlayer->GetActorLocation();
    const float DistanceToPlayer = FVector::Dist(Origin, PlayerLocation);

    const float PanicRadius = 1500.0f; //me 2 hours before deadline

    if (FVector::Dist(Origin, PlayerLocation) <= PanicRadius)
    {
        
        FHitResult SightHit; // Line of sight check
        FCollisionQueryParams SightParams(FName(TEXT("PanicSightTrace")), false, GetCharacter());
        SightParams.AddIgnoredActor(MainPlayer); // Ignore the player so we only hit environment walls

        const bool bHitWall = GetWorld()->LineTraceSingleByChannel(
            SightHit,
            Origin,
            PlayerLocation,
            ECC_WorldStatic,
            SightParams
        );

        if (bHitWall) return false; //now you can not see me

        OutSteering.Direction = (Origin - PlayerLocation).GetSafeNormal2D();

		DrawDebugLine(GetWorld(), Origin, PlayerLocation, FColor::Blue, false, -1.0f, 0, 2.0f); // debug (blue = running away)
        return true;
    }

    return false;
}

bool ASDTAIController::TryAvoidDeathTraps(const FVector& Origin, const FVector& DesiredDir, FSteeringOutput& OutSteering) const
{
    FHitResult FloorHit;
    if (SweepFloor(Origin, DesiredDir, FloorHit))
    {
        OutSteering.Direction = -DesiredDir.GetSafeNormal2D();
        OutSteering.SpeedMultiplier = 1.0f;
        return true;
    }
    return false;
}

bool ASDTAIController::TryAvoidWalls(const FVector& Origin, const FVector& DesiredDir, FSteeringOutput& OutSteering) const
{
    FHitResult FrontHit;
    ASoftDesignTrainingMainCharacter* MainPlayer = Cast<ASoftDesignTrainingMainCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn());
    if (!SweepDirection(Origin, DesiredDir, FrontHit)) return false;
    if (FrontHit.GetActor() == MainPlayer) return false;

    float SpeedMult = 1.0f;
    FVector ObstacleNormal = FrontHit.ImpactNormal.GetSafeNormal2D();

    if (FrontHit.bStartPenetrating || FMath::Abs(FrontHit.ImpactNormal.Z) > 0.5f)
    {
        SpeedMult = 0.0f;
    }
    if (FrontHit.GetActor() == MainPlayer)
    {
        return false; 
    }
    else if (!ObstacleNormal.IsNearlyZero())
    {
        DrawDebugLine(GetWorld(), FrontHit.ImpactPoint, FrontHit.ImpactPoint + ObstacleNormal * 100.0f, FColor::Yellow, false, -1.0f, 0, 3.0f);

        const FVector Tangent = ComputeTangent(ObstacleNormal, DesiredDir);
        OutSteering.Direction = ResolveEscapeDirection(Origin, DesiredDir, Tangent, SpeedMult);
        OutSteering.SpeedMultiplier = SpeedMult;
        return true;
    }

    OutSteering.SpeedMultiplier = 0.0f; //might need change
    return true;
}

// -----------------------------------------------------------------------------
// AVOIDANCE 
// -----------------------------------------------------------------------------

FVector ASDTAIController::ComputeObstacleNormal(bool bHasDeathFloor, const FVector& DesiredDir, const FHitResult& FrontHit, float& OutSpeedMultiplier) const
{
    if (bHasDeathFloor)
    {
        return -DesiredDir.GetSafeNormal2D();
    }
    if (FrontHit.bStartPenetrating || FMath::Abs(FrontHit.ImpactNormal.Z) > 0.5f)
    {
        OutSpeedMultiplier = 0.0f;
        return FVector::ZeroVector;
    }
    return FrontHit.ImpactNormal.GetSafeNormal2D();
}

FVector ASDTAIController::ComputeTangent(const FVector& Normal, const FVector& DesiredDir) const
{
    FVector Tangent = FVector::CrossProduct(Normal, FVector::UpVector).GetSafeNormal();
    if (FVector::DotProduct(Tangent, DesiredDir) < 0.0f)
    {
        Tangent *= -1.0f;
    }
    return Tangent;
}

FVector ASDTAIController::ResolveEscapeDirection(const FVector& Origin, const FVector& DesiredDir, const FVector& WallTangent, float& OutSpeedMultiplier) const
{
    FHitResult RightWallHit, LeftWallHit, RightFloorHit, LeftFloorHit;

    const bool bRightWall = SweepDirection(Origin, WallTangent, RightWallHit);
    const bool bLeftWall = SweepDirection(Origin, -WallTangent, LeftWallHit);
    const bool bRightDeadly = SweepFloor(Origin, WallTangent, RightFloorHit);
    const bool bLeftDeadly = SweepFloor(Origin, -WallTangent, LeftFloorHit);

    const float RightDist = bRightWall ? RightWallHit.Distance : DetectionDistance;
    const float LeftDist = bLeftWall ? LeftWallHit.Distance : DetectionDistance;

    const bool bRightUsable = !bRightDeadly && RightDist >= 40.0f;
    const bool bLeftUsable = !bLeftDeadly && LeftDist >= 40.0f;

    if (bRightUsable || bLeftUsable)
    {
        OutSpeedMultiplier = 0.6f;
        const bool bPreferLeft = bLeftUsable && (!bRightUsable || (LeftDist > RightDist + 10.0f));
        return bPreferLeft ? -WallTangent : WallTangent;
    }

    const FVector Backward = -DesiredDir;
    if (IsDirectionClear(Origin, Backward))
    {
        OutSpeedMultiplier = 0.6f;
        return Backward;
    }

    OutSpeedMultiplier = 0.0f;
    return DesiredDir;
}

// -----------------------------------------------------------------------------
// TICK & DEBUG
// -----------------------------------------------------------------------------

void ASDTAIController::DrawSensorDebug(const FVector& Origin, float DeltaTime, const FVector& TargetDir)
{
    const FRotator SweepRotation = FMath::RInterpConstantTo(CurrentSweepDirection.Rotation(), TargetDir.Rotation(), DeltaTime, SweepTurnSpeed);
    CurrentSweepDirection = SweepRotation.Vector().GetSafeNormal2D();

    FHitResult WallHit, FloorHit;
    const bool bWallHit = SweepDirection(Origin, CurrentSweepDirection, WallHit);
    const bool bFloorHit = SweepFloor(Origin, CurrentSweepDirection, FloorHit);

    const FVector VisibleEnd = Origin + CurrentSweepDirection * DetectionDistance;
    DrawDebugLine(GetWorld(), Origin, VisibleEnd, bWallHit ? FColor::Red : FColor::Green, false, -1.0f, 0, 3.0f);
    DrawDebugLine(GetWorld(), VisibleEnd, VisibleEnd - FVector(0.0f, 0.0f, 200.0f), bFloorHit ? FColor::Red : FColor::Green, false, -1.0f, 0, 2.0f);
    DrawDebugDirectionalArrow(GetWorld(), Origin, Origin + CurrentSweepDirection * 100.0f, 20.0f, FColor::Cyan, false, -1.0f, 0, 3.0f);
}

void ASDTAIController::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    ASoftDesignTrainingCharacter* SDTCharacter = Cast<ASoftDesignTrainingCharacter>(GetCharacter());
    if (!SDTCharacter || DeltaTime <= 0.0f)
    {
        return;
    }

    if (AvoidanceDirection.IsNearlyZero())
    {
        AvoidanceDirection = SDTCharacter->GetActorForwardVector().GetSafeNormal2D();
    }
    if (CurrentSweepDirection.IsNearlyZero())
    {
        CurrentSweepDirection = AvoidanceDirection;
    }

    const FVector CharacterLocation = SDTCharacter->GetActorLocation();

    // Priority decision
    const FSteeringOutput Steering = DecideSteering(CharacterLocation, AvoidanceDirection);
    AvoidanceDirection = Steering.Direction;

    // Visualizations
    DrawSensorDebug(CharacterLocation, DeltaTime, AvoidanceDirection);

    // Apply movement
    SDTCharacter->updateMovement(Steering.Direction * Steering.SpeedMultiplier, DeltaTime);
}