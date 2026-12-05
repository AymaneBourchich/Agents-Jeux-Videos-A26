#pragma once

#include "CoreMinimal.h"
#include "PlayerInteraction.generated.h"

UENUM(BlueprintType)
enum class EPlayerInteractionBehavior: uint8
{
	PlayerInteractionBehavior_Collect,
	PlayerInteractionBehavior_Chase,
	PlayerInteractionBehavior_Flee
};

UENUM(BlueprintType)
enum class EFleeBehavior: uint8
{
	Flee,
	Orbit
};

UENUM(BlueprintType)
enum class EChaseBehavior: uint8
{
	Chase,
	Intercept
};