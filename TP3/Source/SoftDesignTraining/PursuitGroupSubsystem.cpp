// Fill out your copyright notice in the Description page of Project Settings.


#include "PursuitGroupSubsystem.h"
#include "SDTAIController.h"

void UPursuitGroupSubsystem::Tick(float DeltaTime)
{
	for (ASDTAIController* Controller : PursuitGroup)
	{
		if (IsValid(Controller)) Controller->DrawPursuitIndicator();
	}
}

TStatId UPursuitGroupSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UPursuitGroupSubsystem, STATGROUP_Tickables);
}

void UPursuitGroupSubsystem::AddAgent(ASDTAIController* Controller)
{
	if (!IsValid(Controller)) return;

	PursuitGroup.Add(Controller);
	Controller->DrawPursuitIndicator();
}

void UPursuitGroupSubsystem::DissolveGroup()
{
	PursuitGroup.Empty();
}