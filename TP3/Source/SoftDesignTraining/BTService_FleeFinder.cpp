// Fill out your copyright notice in the Description page of Project Settings.


#include "BTService_FleeFinder.h"
#include "SDTAIController.h"

UBTService_FleeFinder::UBTService_FleeFinder()
{
    NodeName = TEXT("Update Flee Location");
    Interval = 2.5f;
}

void UBTService_FleeFinder::TickNode(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory,
    float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    ASDTAIController* Controller =
        Cast<ASDTAIController>(OwnerComp.GetAIOwner());

    if (!Controller)
        return;

    Controller->FindBestFleeLocation();

}
