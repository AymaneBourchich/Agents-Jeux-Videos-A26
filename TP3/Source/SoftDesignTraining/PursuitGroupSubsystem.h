#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Tickable.h"
#include "PursuitGroupSubsystem.generated.h"

class ASDTAIController;
class UNavigationSystemV1;

UCLASS()
class SOFTDESIGNTRAINING_API UPursuitGroupSubsystem: public UWorldSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	void AddAgent(ASDTAIController* Controller);
	void DissolveGroup();
	bool IsAgentInGroup(const ASDTAIController* Controller) const;
	bool IsPrimaryChaser(const ASDTAIController* Controller) const;

	FVector GetAssignedPursuitLocation(const ASDTAIController* Controller) const;
	FVector GetSharedLKP() const { return SharedLKP; }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	struct FFlankPoint
	{
		FVector Location;
		float PriorityCost;
	};

	void PruneInvalidMembers();
	bool HasAnyMemberLoS() const;
	void UpdateGroupLineOfSightAndLKP(float DeltaTime);
	void ExtrapolateLKP(float DeltaTime);

	void UpdateFormationIfNeeded(float DeltaTime);
	void ComputeAndAssignFlankingTargets();
	TArray<ASDTAIController*> GatherValidMembers() const;
	bool ProjectLKPToNavMesh(UNavigationSystemV1* NavSys, FVector& OutNavLKP) const;
	TArray<FFlankPoint> BuildFlankCandidates(UNavigationSystemV1* NavSys, const FVector& NavLKP) const;
	void AssignClosestAgentsToCandidates(const TArray<FFlankPoint>& Candidates, TArray<ASDTAIController*>& UnassignedAgents);

	void DrawGroupDebug() const;

	// Containers
	TSet<TObjectPtr<ASDTAIController>> PursuitGroup;
	TMap<TObjectPtr<ASDTAIController>, FVector> AssignedTargets;

	// Structs
	FVector SharedLKP = FVector::ZeroVector;
	FVector SharedPlayerVelocity = FVector::ZeroVector;
	FVector LastValidForwardDir = FVector::ForwardVector;

	// Pointers
	TWeakObjectPtr<ASDTAIController> PrimaryChaser;

	// Floats
	float TimeSinceLastGroupLoS = 0.f;
	float TimeSinceLastTargetUpdate = 0.f;

	// Boolean
	bool bHasValidLKP = false;

	// Static constants
	static constexpr float GroupNoLoSTimeout = 3.f;
	static constexpr float TargetUpdateInterval = 0.12f;
	static constexpr float FlankSearchRadius = 550.f;
	static constexpr float InnerRingRadius = 240.f;
	static constexpr float MinValidCorridorDepth = 140.f;
	static constexpr float MinPointSpacing = 120.f;
};