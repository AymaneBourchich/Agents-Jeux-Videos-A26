// Fill out your copyright notice in the Description page of Project Settings.

#include "BTService_PlayerFinder.h"
#include "SDTAIController.h"

UBTService_PlayerFinder::UBTService_PlayerFinder()
{
	NodeName = TEXT("Update Player Location");
	Interval = 0.35f;
}

void UBTService_PlayerFinder::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	UE_LOG(LogTemp, Warning, TEXT("UBTService_PlayerFinder called"));
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	ASDTAIController* Controller = Cast<ASDTAIController>(OwnerComp.GetAIOwner());

	if (!Controller) return;

	Controller->UpdatePlayerTarget();


}
