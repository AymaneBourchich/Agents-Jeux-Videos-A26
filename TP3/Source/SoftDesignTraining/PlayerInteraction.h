#pragma once

#include "CoreMinimal.h"
#include "PlayerInteraction.generated.h"

UENUM(BlueprintType)
enum class EPlayerInteractionBehavior : uint8
{
    PlayerInteractionBehavior_Collect,
    PlayerInteractionBehavior_Chase,
    PlayerInteractionBehavior_Flee
};