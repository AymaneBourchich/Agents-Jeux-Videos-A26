#include "MyBTService.h"
#include "SDTAIController.h"

UMyBTService::UMyBTService()
{
    NodeName = TEXT("Update Player Interaction");
    Interval = 0.5f;
}

void UMyBTService::TickNode(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory,
    float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    ASDTAIController* Controller =
        Cast<ASDTAIController>(OwnerComp.GetAIOwner());

    if (!Controller)
        return;

    Controller->UpdatePlayerInteraction(DeltaSeconds);
    
}