// Fill out your copyright notice in the Description page of Project Settings.

#include "SDTPathFollowingComponent.h"
#include "SoftDesignTraining.h"
#include "SDTUtils.h"
#include "SDTAIController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "NavigationSystem.h"
#include "NavLinkCustomInterface.h"
#include "SoftDesignTrainingMainCharacter.h"


#include "DrawDebugHelpers.h"

USDTPathFollowingComponent::USDTPathFollowingComponent(const FObjectInitializer& ObjectInitializer)
{

}

/**
* This function is called every frame while the AI is following a path.
* MoveSegmentStartIndex and MoveSegmentEndIndex specify where we are on the path point array.
*/
void USDTPathFollowingComponent::FollowPathSegment(float DeltaTime)
{
    AController* AIController = Cast<AController>(GetOwner());
    APawn* MyPawn = AIController ? AIController->GetPawn() : nullptr;
    if (!MyPawn)
    {
        return;
    }

    const TArray<FNavPathPoint>& points = Path->GetPathPoints();
    const FNavPathPoint& segmentStart = points[MoveSegmentStartIndex];
    const FNavPathPoint& segmentEnd = points[MoveSegmentEndIndex];

    

    const FVector PawnLocation = MyPawn->GetActorLocation();
    ASoftDesignTrainingMainCharacter* Character = Cast<ASoftDesignTrainingMainCharacter>(MyPawn);

    if (SDTUtils::HasJumpFlag(segmentStart))
    {
        // Update jump along path / nav link proxy
        

        jumProgress = FMath::Min(jumProgress + DeltaTime / jumpDuration, 1.f);

        FVector newLocation = FMath::Lerp(jumpStartLocation, jumpEndLocation, jumProgress);

        UCurveFloat* curve = Character->JumpCurve;

        newLocation.Z += curve->GetFloatValue(jumProgress) * JumpHeight;

        MyPawn->SetActorLocation(newLocation);

        if (jumProgress >= 1.f)
        {
            isJumping = false;
            

            if (Character)
            {
                Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
                
            }
        }
    }
    else
    {
        // Update navigation along path (move along)
        
        
        // Draw navigation path

        for (int32 i = 0; i < points.Num(); i++)
        {
            DrawDebugSphere(GetWorld(),  points[i].Location, 15.f, 8, FColor::Green, false, 0.1f);

            if (i < points.Num() - 1)
            {
                DrawDebugLine(GetWorld(), points[i].Location, points[i + 1].Location, FColor::Red, false, 0.1f, 0, 3.f);
            }
        }

        FVector CurrentDirection = (segmentEnd.Location - PawnLocation).GetSafeNormal();
        FVector TargetDirection = CurrentDirection;

        if (MoveSegmentEndIndex + 1 < points.Num())
        {
            const FVector NextDirection = (points[MoveSegmentEndIndex + 1].Location - segmentEnd.Location).GetSafeNormal();

            float DistanceToCorner = FVector::Dist(PawnLocation, segmentEnd.Location);
            float LookAheadAlpha = FMath::Clamp(1.0f - DistanceToCorner / 200.0f, 0.0f, 0.25f);

            TargetDirection = FMath::Lerp(CurrentDirection, NextDirection, LookAheadAlpha).GetSafeNormal();
        }

        if (!TargetDirection.IsNearlyZero())
        {
            const FRotator TargetRotation = TargetDirection.Rotation();
            const FRotator SmoothRotation = FMath::RInterpTo(MyPawn->GetActorRotation(), TargetRotation, DeltaTime, 5.0f);
            MyPawn->SetActorRotation(SmoothRotation);
        }

        MyPawn->AddMovementInput(TargetDirection);


    }
}

/**
* This function is called every time the AI has reached a new point on the path.
* If you need to do something at a given point in the path, this is the place.
*/
void USDTPathFollowingComponent::SetMoveSegment(int32 segmentStartIndex)
{

    Super::SetMoveSegment(segmentStartIndex);

    isJumping = false;
    AController* AIController = Cast<AController>(GetOwner());
    ACharacter* Character = AIController ? Cast<ACharacter>(AIController->GetPawn()) : nullptr;
    if (!Character)
        return;

    const TArray<FNavPathPoint>& points = Path->GetPathPoints();

    const FNavPathPoint& segmentStart = points[MoveSegmentStartIndex];

    if (SDTUtils::HasJumpFlag(segmentStart) && FNavMeshNodeFlags(segmentStart.Flags).IsNavLink())
    {
        // Handle starting jump
        const FVector PawnLocation = Character->GetActorLocation();
        const FVector NavLinkEnd = points[MoveSegmentEndIndex].Location;

        jumpStartLocation = PawnLocation;
        jumpEndLocation = NavLinkEnd + NavLinkEnd + FVector(0, 0, PawnLocation.Z - segmentStart.Location.Z);
        jumpDuration = FMath::Max(FVector::Dist2D(jumpStartLocation, jumpEndLocation) / JumpSpeed, 0.1f);
        jumProgress = 0.f;
        isJumping = true;

        Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
    }
    else
    {
        // Handle normal segments
         Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        
    }
}

