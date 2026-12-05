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
	TArray<ASDTCollectible*> GetPrioritizedCollectibles() const;
	bool IsCollectibleWithinRadius(const ASDTCollectible* Collectible) const;
	TArray<ASDTCollectible*> GetCollectiblesInRadius() const;

protected:

	float m_CollectibleDetectionRadius = 2000.f;
	virtual void SetupInputComponent() override;

	void MoveForward(float axisValue);
	void MoveRight(float axisValue);
	

	void Jump();

};


