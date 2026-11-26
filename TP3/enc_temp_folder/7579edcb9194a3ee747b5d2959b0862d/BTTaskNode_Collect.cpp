// Fill out your copyright notice in the Description page of Project Settings.


#include "BTTaskNode_Collect.h"
#include "SDTAIController.h"

UBTTaskNode_Collect::UBTTaskNode_Collect()
{
    NodeName = TEXT("Collect-Node");
}

EBTNodeResult::Type UBTTaskNode_Collect::ExecuteTask(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory)
{
    ASDTAIController* Controller =
        Cast<ASDTAIController>(OwnerComp.GetAIOwner());

    if (!Controller)
        return EBTNodeResult::Failed;

    Controller->MoveToRandomCollectible();

    return EBTNodeResult::Succeeded;
}