// Fill out your copyright notice in the Description page of Project Settings.

#include "SDTCollectible.h"
#include "SoftDesignTraining.h"

ASDTCollectible::ASDTCollectible()
{
    PrimaryActorTick.bCanEverTick = true;
}

void ASDTCollectible::BeginPlay()
{
    Super::BeginPlay();
}

void ASDTCollectible::Collect()
{
    PlayFeedback();

    GetWorld()->GetTimerManager().SetTimer(m_CollectCooldownTimer, this, &ASDTCollectible::OnCooldownDone, m_CollectCooldownDuration, false);

    GetStaticMeshComponent()->SetVisibility(false);

    GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ASDTCollectible::OnCooldownDone()
{
    GetWorld()->GetTimerManager().ClearTimer(m_CollectCooldownTimer);

    GetStaticMeshComponent()->SetVisibility(true);

    GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

bool ASDTCollectible::IsOnCooldown()
{
    return m_CollectCooldownTimer.IsValid();
}

void ASDTCollectible::Tick(float deltaTime)
{
    Super::Tick(deltaTime);
}

void ASDTCollectible::PlayFeedback()
{
    const FVector Location = GetActorLocation();

    if (PickupSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, PickupSound, Location);
    }

    if (PickupVFX)
    {
        UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), PickupVFX, Location, GetActorRotation(), true);
    }
    // test
}
