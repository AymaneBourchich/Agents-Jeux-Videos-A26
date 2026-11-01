// Fill out your copyright notice in the Description page of Project Settings.

#include "SDTPathFollowingComponent.h"
#include "SoftDesignTraining.h"
#include "SDTUtils.h"
#include "SDTAIController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "NavLinkCustomInterface.h"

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
    const TArray<FNavPathPoint>& points = Path->GetPathPoints();
    const FNavPathPoint& segmentStart = points[MoveSegmentStartIndex];
    const FNavPathPoint& segmentEnd = points[MoveSegmentEndIndex];

    if (SDTUtils::HasJumpFlag(segmentStart))
    {
        // Update jump along path / nav link proxy
    }
    else
    {
        // Update navigation along path (move along)
        AController* AIController = Cast<AController>(GetOwner());
        APawn* MyPawn = AIController ? AIController->GetPawn() : nullptr;
        if (!MyPawn)
        {
            return;
        }
        const FVector PawnLocation = MyPawn->GetActorLocation();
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

    const TArray<FNavPathPoint>& points = Path->GetPathPoints();

    const FNavPathPoint& segmentStart = points[MoveSegmentStartIndex];

    if (SDTUtils::HasJumpFlag(segmentStart) && FNavMeshNodeFlags(segmentStart.Flags).IsNavLink())
    {
        // Handle starting jump
    }
    else
    {
        // Handle normal segments
        
    }
}

