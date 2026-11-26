// Fill out your copyright notice in the Description page of Project Settings.


#include "BTService_CollectibleFinder.h"
#include "SDTAIController.h"

UBTService_CollectibleFinder::UBTService_CollectibleFinder()
{
    NodeName = TEXT("Update Collectible Location");
    Interval = 2.5f;
}

void UBTService_CollectibleFinder::TickNode(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory,
    float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    ASDTAIController* Controller =
        Cast<ASDTAIController>(OwnerComp.GetAIOwner());

    if (!Controller)
        return;

    FVector CollectibleLocation = Controller->GetCollectibleLocation();
    //OwnerComp.GetBlackboardComponent()->SetValueAsVector("CollectibleLocation", CollectibleLocation);

}
