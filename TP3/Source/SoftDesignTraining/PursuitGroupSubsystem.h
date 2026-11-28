// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Tickable.h"
#include "PursuitGroupSubsystem.generated.h"

class ASDTAIController;
/**
 *
 */
UCLASS()
class SOFTDESIGNTRAINING_API UPursuitGroupSubsystem : public UWorldSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	void AddAgent(ASDTAIController* Controller);
	void DissolveGroup();
	bool IsAgentInGroup(const ASDTAIController* Controller) const;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	void UpdateGroupLineOfSight(float DeltaTime);

	TSet<TObjectPtr<ASDTAIController>> PursuitGroup;
	float TimeSinceLastGroupLoS = 0.f;
	static constexpr float GroupNoLoSTimeout = 1.f;
};
