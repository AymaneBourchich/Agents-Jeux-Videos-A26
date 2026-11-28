// Fill out your copyright notice in the Description page of Project Settings.

#pragma once


#include "BehaviorTree/BTService.h"
#include "CoreMinimal.h"
#include "BTService_CollectibleFinder.generated.h"

/**
 *
 */
UCLASS()
class SOFTDESIGNTRAINING_API UBTService_CollectibleFinder: public UBTService
{
	GENERATED_BODY()

public:
	UBTService_CollectibleFinder();

protected:
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};
