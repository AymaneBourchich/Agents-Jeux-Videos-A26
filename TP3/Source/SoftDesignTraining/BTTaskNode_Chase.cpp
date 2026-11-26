// Fill out your copyright notice in the Description page of Project Settings.


#include "BTTaskNode_Chase.h"
#include "SDTAIController.h"

UBTTaskNode_Chase::UBTTaskNode_Chase()
{
    NodeName = TEXT("Chase-Node");
}

EBTNodeResult::Type UBTTaskNode_Chase::ExecuteTask(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory)



{
    ASDTAIController* Controller = Cast<ASDTAIController>(OwnerComp.GetAIOwner());

    if (!Controller)
        return EBTNodeResult::Failed;

    Controller->MoveToRandomCollectible();

    return EBTNodeResult::Succeeded;
}