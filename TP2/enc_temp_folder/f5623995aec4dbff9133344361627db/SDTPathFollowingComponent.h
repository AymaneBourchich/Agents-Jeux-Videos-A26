// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Navigation/PathFollowingComponent.h"
#include "SDTPathFollowingComponent.generated.h"


/**
*
*/
UCLASS(ClassGroup = AI, config = Game)
class SOFTDESIGNTRAINING_API USDTPathFollowingComponent : public UPathFollowingComponent
{
    GENERATED_UCLASS_BODY()

public:
    virtual void FollowPathSegment(float deltaTime) override;
    virtual void SetMoveSegment(int32 segmentStartIndex) override;

    /*UPROPERTY(EditAnywhere, Category = "Movement|Jump")
    UCurveFloat* JumpCurve;*/

    UPROPERTY(EditAnywhere, Category = "Movement|Jump")
    float JumpSpeed = 400.f;

    UPROPERTY(EditAnywhere, Category = "Movement|Jump")
    float JumpHeight = 200.f;

    UPROPERTY(BlueprintReadOnly)
    float jumProgress{ 0.f };

    UPROPERTY(BlueprintReadOnly)
    bool isJumping{ false };

    float jumpDuration = 1.f;
    FVector jumpStartLocation;
    FVector jumpEndLocation;
};