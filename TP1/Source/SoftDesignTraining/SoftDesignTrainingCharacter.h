// Copyright 1998-2015 Epic Games, Inc. All Rights Reserved.
#pragma once
#include "GameFramework/Character.h"
#include "SoftDesignTrainingCharacter.generated.h"


UCLASS()
class ASoftDesignTrainingCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    ASoftDesignTrainingCharacter();

    virtual void BeginPlay() override;
    virtual void OnCollectPowerUp() {};

    FVector getVelocity(FVector direction, float deltaTime);
    void updateAnimationState();
    void updateMovement(FVector desiredDirection, float deltaTime);
    void removeVelocityIntoWall(const FVector& wallNormal);

    UPROPERTY(EditAnywhere, Category = "Animation")
    UAnimSequence* m_runAnimation;

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Feedback")
    UAudioComponent* m_pickupAudioComponent;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Feedback")
    UParticleSystemComponent* m_pickupVFXComponent;
    UFUNCTION()
    virtual void OnBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    FVector m_StartingPosition;
    FVector m_currentPosition = m_StartingPosition;
    FVector m_currentVelocity = FVector::ZeroVector;

    float m_maxSpeed = 400.0f;
    float m_acceleration = 800.0f;
    float m_rotationSpeed = 180.0f;
    bool isMoving = false;

};
