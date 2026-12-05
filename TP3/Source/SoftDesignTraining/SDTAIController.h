#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "PlayerInteraction.h"
#include "SDTBaseAIController.h"
#include "SDTCollectible.h"
#include "SDTAIController.generated.h"

class ASDTFleeLocation;
class ASDTProjectile;

UCLASS(ClassGroup = AI, config = Game)
class SOFTDESIGNTRAINING_API ASDTAIController : public ASDTBaseAIController
{
	GENERATED_BODY()

public:
	ASDTAIController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void UpdatePlayerInteraction(float deltaTime) override;

	void UpdateCollectibleLocation();
	void UpdatePlayerTarget();
	void UpdateInterceptLocation();
	void UpdateFleeLocation();
	void UpdateOrbitLocation(float DeltaSeconds);

	void DrawPursuitIndicator();
	void AIStateInterrupted();

	bool HasLoSOnPlayer() const { return m_bHasLoSOnPlayer; }
	void ResetToCollect();

	void DrawPriorityCollectibleDebug() const;

protected:
	void PlayerInteractionLoSUpdate();
	void OnPlayerInteractionNoLosDone();
	bool HasLoSOnHit(const FHitResult& hit);

private:
	virtual void BeginPlay() override;
	virtual void ShowNavigationPath() override;

	FHitResult DetectPlayerInCapsule(APawn* SelfPawn) const;
	void DrawInteractionDebug(APawn* SelfPawn) const;
	bool IsCurrentCollectibleStillValid() const;

	ASDTCollectible* FindRandomAvailableCollectible() const;
	ASDTFleeLocation* FindBestFleeLocation(ACharacter* PlayerCharacter) const;

	float ScoreFleeLocation(
		const ASDTFleeLocation* FleeLocation,
		const ACharacter* PlayerCharacter,
		const ASDTProjectile* Trap
	) const;

	void UpdateBlackboardTargetIfChanged(FName KeyName, const FVector& NewTarget, float MinShiftDistance);
	void UpdateIndividualFleeLoSTimer();

	EPlayerInteractionBehavior GetCurrentPlayerInteractionBehavior(const FHitResult& hit);
	void GetHightestPriorityDetectionHit(const TArray<FHitResult>& hits, FHitResult& outDetectionHit) const;
	void UpdatePlayerInteractionBehavior(const FHitResult& detectionHit, float deltaTime);

	// ---- DATA (en fin de classe, trié par alignement décroissant) ----
public:
	// 8 o
	UPROPERTY(EditDefaultsOnly, Category = AI)
	UBehaviorTree* BehaviorTreeAsset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	UCurveFloat* JumpCurve;

	// 4 o
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	float m_DetectionCapsuleHalfLength = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	float m_DetectionCapsuleRadius = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	float m_DetectionCapsuleForwardStartingOffset = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	float JumpApexHeight = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	float JumpSpeed = 1.f;

	// 1 o
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = AI)
	bool AtJumpSegment = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = AI)
	bool InAir = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = AI)
	bool Landing = false;

protected:
	// 8 o (UE5 : FVector/FRotator = 3 doubles, align 8)
	FVector m_JumpTarget;
	FRotator m_ObstacleAvoidanceRotation;
	FTimerHandle m_PlayerInteractionNoLosTimer;

	ASDTCollectible* CurrentTargetCollectible = nullptr;
	ASDTCollectible* CurrentInterceptTarget = nullptr;

	// 4 o
	float m_OrbitAngle = 0.f;
	float m_OrbitDirection = 1.f;
	float m_PreviousPlayerDistance = -1.f;

	// 1 o (si l'enum est `: uint8`)
	EPlayerInteractionBehavior m_PlayerInteractionBehavior;

	bool m_bHasLoSOnPlayer = false;
	bool m_bOrbitAngleInitialized = false;
	bool m_bIsEvadingPlayer = false;
};