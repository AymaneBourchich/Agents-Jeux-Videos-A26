#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "MyBTService.generated.h"

UCLASS()
class SOFTDESIGNTRAINING_API UMyBTService : public UBTService
{
    GENERATED_BODY()

public:
    UMyBTService();

protected:
    virtual void TickNode(
        UBehaviorTreeComponent& OwnerComp,
        uint8* NodeMemory,
        float DeltaSeconds
    ) override;
};