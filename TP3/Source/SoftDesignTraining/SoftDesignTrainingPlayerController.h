// Copyright 1998-2015 Epic Games, Inc. All Rights Reserved.
#pragma once
#include "GameFramework/PlayerController.h"
#include "SoftDesignTrainingPlayerController.generated.h"

class ASDTCollectible;
UCLASS()
class ASoftDesignTrainingPlayerController: public APlayerController
{
	GENERATED_BODY()

public:
	ASoftDesignTrainingPlayerController();
	void DrawPlayerSearchRadius() const;
	virtual void Tick(float DeltaTime) override;
	TArray<ASDTCollectible*> GetPrioritizedCollectibles() const;
	bool IsCollectibleWithinRadius(const ASDTCollectible* Collectible) const;

protected:
	struct FCollectibleCandidate
	{
		ASDTCollectible* Collectible;
		bool bHasLoS;
		float DistanceSquared;
	};
	float m_CollectibleDetectionRadius = 1000.f;
	virtual void SetupInputComponent() override;

	void MoveForward(float axisValue);
	void MoveRight(float axisValue);
	TArray<ASDTCollectible*> GetCollectiblesInRadius() const;
	TArray<ASDTCollectible*> SortCollectibleCandidates(TArray<ASDTCollectible*> Collectibles) const;

	void Jump();

};


