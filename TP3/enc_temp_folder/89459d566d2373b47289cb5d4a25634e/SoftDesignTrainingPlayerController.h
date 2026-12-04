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
	TArray<ASDTCollectible*> GetCollectiblesInRadius(float Radius) const;
	TArray<ASDTCollectible*> SortCollectibleCandidates(TArray<ASDTCollectible*> Collectibles) const;

protected:
	struct FCollectibleCandidate
	{
		ASDTCollectible* Collectible;
		bool bHasLoS;
		float DistanceSquared;
	};
	virtual void SetupInputComponent() override;

	void MoveForward(float axisValue);
	void MoveRight(float axisValue);

	void Jump();

};


