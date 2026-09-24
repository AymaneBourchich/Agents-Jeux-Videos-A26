// Copyright 1998-2015 Epic Games, Inc. All Rights Reserved.

#include "SoftDesignTrainingCharacter.h"
#include "SoftDesignTraining.h"
#include "SoftDesignTrainingMainCharacter.h"
#include "SDTUtils.h"
#include "DrawDebugHelpers.h"
#include "SDTCollectible.h"
#include "Components/AudioComponent.h"
#include "Particles/ParticleSystemComponent.h"


ASoftDesignTrainingCharacter::ASoftDesignTrainingCharacter()
{
    GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

    m_pickupAudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("PickupAudioComponent"));
    m_pickupVFXComponent = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("PickupVFXComponent"));

    m_pickupAudioComponent->SetupAttachment(GetRootComponent());
    m_pickupAudioComponent->bAutoActivate = false;

    m_pickupVFXComponent->SetupAttachment(GetRootComponent());
    m_pickupVFXComponent->bAutoActivate = false;

    static ConstructorHelpers::FObjectFinder<UAnimSequence> animFinder(TEXT("/Game/TopDown/Animations/topDown_run.topDown_run"));

    if (animFinder.Succeeded())
    {
        m_runAnimation = animFinder.Object;
    }

}

void ASoftDesignTrainingCharacter::BeginPlay()
{
    Super::BeginPlay();

    GetCapsuleComponent()->OnComponentBeginOverlap.AddDynamic(this, &ASoftDesignTrainingCharacter::OnBeginOverlap);
    m_StartingPosition = GetActorLocation();
}

void ASoftDesignTrainingCharacter::OnBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    if (OtherComponent->GetCollisionObjectType() == COLLISION_DEATH_OBJECT)
    {
        SetActorLocation(m_StartingPosition);
    }
    else if (ASDTCollectible* collectibleActor = Cast<ASDTCollectible>(OtherActor))
    {
        if (!collectibleActor->IsOnCooldown())
        {
            OnCollectPowerUp();
            
            if (m_pickupAudioComponent)
            {
                m_pickupAudioComponent->Play();
            }

            if (m_pickupVFXComponent)
            {
                m_pickupVFXComponent->SetWorldLocation(collectibleActor->GetActorLocation());
                m_pickupVFXComponent->Activate(true);
            }
        }

        collectibleActor->Collect();
    }
    else if (ASoftDesignTrainingMainCharacter* mainCharacter = Cast<ASoftDesignTrainingMainCharacter>(OtherActor))
    {
        if (mainCharacter->IsPoweredUp())
            SetActorLocation(m_StartingPosition);
    }
}

FVector ASoftDesignTrainingCharacter::getVelocity(FVector direction, float deltaTime)
{

    float inputMagnitude = FMath::Clamp(direction.Size(), 0.0f, 1.0f);

    FVector targetVelocity = direction.GetSafeNormal() * (m_maxSpeed * inputMagnitude);

    m_currentVelocity = FMath::VInterpConstantTo(m_currentVelocity, targetVelocity, deltaTime, m_acceleration);

    return m_currentVelocity;
}

void ASoftDesignTrainingCharacter::updateMovement(FVector desiredDirection, float deltaTime)
{
    FVector velocity = this->getVelocity(desiredDirection, deltaTime);
    FVector displacement = velocity * deltaTime;

    SetActorLocation(GetActorLocation() + displacement, true);

    if (!velocity.IsNearlyZero())
    {
        FRotator targetRotation = FRotator(0.0f, velocity.Rotation().Yaw, 0.0f);
        FRotator newRotation = FMath::RInterpConstantTo(
            GetActorRotation(),
            targetRotation,
            deltaTime,
            m_rotationSpeed);
        SetActorRotation(newRotation);
    }

    this->updateAnimationState();
}

void ASoftDesignTrainingCharacter::updateAnimationState()
{
    bool shouldMove = !m_currentVelocity.IsNearlyZero();

    if (shouldMove && !isMoving)
    {
        isMoving = true;
        if (m_runAnimation)
            GetMesh()->PlayAnimation(m_runAnimation, true);
    }
    else if (!shouldMove && isMoving)
    {
        isMoving = false;
        GetMesh()->Stop();
    }
}

void ASoftDesignTrainingCharacter::removeVelocityIntoWall(
    const FVector& wallNormal) 
{
    const float intoWall = FVector::DotProduct(m_currentVelocity, wallNormal);

    if (intoWall < 0.0f)
    {
        m_currentVelocity -= intoWall * wallNormal;
    }
}

