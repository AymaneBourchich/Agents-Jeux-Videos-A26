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

	/** Returns the assigned flanking/interception location for a chasing agent. */
	FVector GetAssignedPursuitLocation(const ASDTAIController* Controller) const;
	FVector GetSharedLKP() const { return SharedLKP; }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	void UpdateGroupLineOfSightAndLKP(float DeltaTime);
	void ComputeAndAssignFlankingTargets();
	void DrawGroupDebug() const;

	TSet<TObjectPtr<ASDTAIController>> PursuitGroup;
	TMap<TObjectPtr<ASDTAIController>, FVector> AssignedTargets;

	FVector SharedLKP = FVector::ZeroVector;
	FVector SharedPlayerVelocity = FVector::ZeroVector;
	bool bHasValidLKP = false;

	FVector LastValidForwardDir = FVector::ForwardVector;

	float TimeSinceLastGroupLoS = 0.f;
	float TimeSinceLastTargetUpdate = 0.f;

	static constexpr float GroupNoLoSTimeout = 2.f;
	static constexpr float TargetUpdateInterval = 0.12f;      // Recompute flanking slots
	static constexpr float FlankSearchRadius = 550.f;        // Outer ring max distance (cm)
	static constexpr float InnerRingRadius = 240.f;          // Inner ring distance (cm)
	static constexpr float MinValidCorridorDepth = 140.f;    // Minimum distance from LKP to place a point
	static constexpr float MinPointSpacing = 120.f;          // Prevent two points from overlapping
};
