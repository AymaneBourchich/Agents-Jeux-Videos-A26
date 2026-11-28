// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "CoreMinimal.h"
#include "PlayerInteraction.h"
#include "SDTBaseAIController.h"
#include "SDTCollectible.h"
#include "SDTAIController.generated.h"




/**
 *
 */
UCLASS(ClassGroup = AI, config = Game)
class SOFTDESIGNTRAINING_API ASDTAIController: public ASDTBaseAIController
{
	GENERATED_BODY()

public:
	ASDTAIController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UPROPERTY(EditDefaultsOnly, Category = AI)
	UBehaviorTree* BehaviorTreeAsset;



	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	float m_DetectionCapsuleHalfLength = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	float m_DetectionCapsuleRadius = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	float m_DetectionCapsuleForwardStartingOffset = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	UCurveFloat* JumpCurve;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	float JumpApexHeight = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = AI)
	float JumpSpeed = 1.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = AI)
	bool AtJumpSegment = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = AI)
	bool InAir = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = AI)
	bool Landing = false;

protected:
	bool HasLoSOnHit(const FHitResult& hit);
	void PlayerInteractionLoSUpdate();
	void OnPlayerInteractionNoLosDone();

public:
	void UpdatePlayerInteraction(float deltaTime) override;
	void UpdateCollectibleLocation();
	void UpdatePlayerTarget();
	void UpdateFleeLocation();

	void DrawPursuitIndicator();


	void AIStateInterrupted();

	bool HasLoSOnPlayer() const { return m_bHasLoSOnPlayer; }
	void ResetToCollect();


private:
	virtual void BeginPlay() override;
	virtual void ShowNavigationPath() override;
	EPlayerInteractionBehavior GetCurrentPlayerInteractionBehavior(const FHitResult& hit);
	void GetHightestPriorityDetectionHit(const TArray<FHitResult>& hits, FHitResult& outDetectionHit);
	void UpdatePlayerInteractionBehavior(const FHitResult& detectionHit, float deltaTime);


protected:
	FVector m_JumpTarget;
	FRotator m_ObstacleAvoidanceRotation;
	FTimerHandle m_PlayerInteractionNoLosTimer;
	EPlayerInteractionBehavior m_PlayerInteractionBehavior;
	ASDTCollectible* CurrentTargetCollectible;

	bool m_bHasLoSOnPlayer = false;
};
