// Fill out your copyright notice in the Description page of Project Settings.


#include "BTTaskNode_Flee.h"
#include "SDTAIController.h"


UBTTaskNode_Flee::UBTTaskNode_Flee()
{
    NodeName = TEXT("Flee-Node");
}

EBTNodeResult::Type UBTTaskNode_Flee::ExecuteTask(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory)
{
    ASDTAIController* Controller =
        Cast<ASDTAIController>(OwnerComp.GetAIOwner());

    if (!Controller)
        return EBTNodeResult::Failed;

    Controller->MoveToBestFleeLocation();

    return EBTNodeResult::Succeeded;
}