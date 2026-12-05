// Fill out your copyright notice in the Description page of Project Settings.


#include "BTService_InterceptFinder.h"
#include "SDTAIController.h"

UBTService_InterceptFinder::UBTService_InterceptFinder()
{
	NodeName = TEXT("Update Intercept Location");
	Interval = 2.5f;
}

void UBTService_InterceptFinder::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	ASDTAIController* Controller = Cast<ASDTAIController>(OwnerComp.GetAIOwner());

	if (!Controller)return;

	Controller->UpdateInterceptLocation();

}