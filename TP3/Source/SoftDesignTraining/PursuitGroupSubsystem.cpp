#include "PursuitGroupSubsystem.h"
#include "SDTAIController.h"
#include "GameFramework/Character.h"
#include <Kismet/GameplayStatics.h>

void UPursuitGroupSubsystem::Tick(float DeltaTime)
{
	if (PursuitGroup.IsEmpty())
	{
		return;
	}

	for (auto It = PursuitGroup.CreateIterator(); It; ++It)
	{
		ASDTAIController* Controller = It->Get();
		if (!IsValid(Controller))
		{
			It.RemoveCurrent();
			continue;
		}
		Controller->DrawPursuitIndicator();
	}

	UpdateGroupLineOfSight(DeltaTime);
}

TStatId UPursuitGroupSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UPursuitGroupSubsystem, STATGROUP_Tickables);
}

void UPursuitGroupSubsystem::AddAgent(ASDTAIController* Controller)
{
	if (!IsValid(Controller))
	{
		return;
	}

	PursuitGroup.Add(Controller);
	TimeSinceLastGroupLoS = 0.f;
	Controller->DrawPursuitIndicator();
}

void UPursuitGroupSubsystem::DissolveGroup()
{
	if (PursuitGroup.IsEmpty())
	{
		return;
	}

	TArray<TObjectPtr<ASDTAIController>> Members = PursuitGroup.Array();
	PursuitGroup.Empty();
	TimeSinceLastGroupLoS = 0.f;

	for (ASDTAIController* Controller : Members)
	{
		if (IsValid(Controller))
		{
			Controller->ResetToCollect();
		}
	}
}

bool UPursuitGroupSubsystem::IsAgentInGroup(const ASDTAIController* Controller) const
{
	return PursuitGroup.Contains(Controller);
}

void UPursuitGroupSubsystem::UpdateGroupLineOfSight(float DeltaTime)
{
	bool bAnyMemberHasLoS = false;
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);

	for (ASDTAIController* Controller : PursuitGroup)
	{
		if (IsValid(Controller) && Controller->HasLoSOnPlayer())
		{
			bAnyMemberHasLoS = true;

			// Draw a green line from whichever agent currently have LoS to the player
			if (Player && Controller->GetPawn())
			{
				// DrawDebugLine(GetWorld(), Controller->GetPawn()->GetActorLocation(), Player->GetActorLocation(), FColor::Green, false, 0.f, 0, 2.f);
			}
		}
	}

	if (bAnyMemberHasLoS)
	{
		TimeSinceLastGroupLoS = 0.f;
	}
	else
	{
		TimeSinceLastGroupLoS += DeltaTime;

		// Show remaining seconds until group dissolves above the player's head
		if (Player)
		{
			FString TimerText = FString::Printf(TEXT("Group LoS Lost: %.1fs / %.1fs"), TimeSinceLastGroupLoS, GroupNoLoSTimeout);
			DrawDebugString(GetWorld(), Player->GetActorLocation() + FVector(0.f, 0.f, 110.f), TimerText, nullptr, FColor::Yellow, 0.f, true);
		}

		if (TimeSinceLastGroupLoS >= GroupNoLoSTimeout)
		{
			DissolveGroup();
		}
	}
}