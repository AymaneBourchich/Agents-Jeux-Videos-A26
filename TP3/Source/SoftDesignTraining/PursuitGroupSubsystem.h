// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SDTAIController.h"
#include "Tickable.h"
#include "PursuitGroupSubsystem.generated.h"

/**
 *
 */
UCLASS()
class SOFTDESIGNTRAINING_API UPursuitGroupSubsystem: public UWorldSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	void AddAgent(ASDTAIController* Controller);
	void RemoveAgent(ASDTAIController* Controller);
	void DissolveGroup();

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;


private:
	TSet<TObjectPtr<ASDTAIController>> PursuitGroup;

};
