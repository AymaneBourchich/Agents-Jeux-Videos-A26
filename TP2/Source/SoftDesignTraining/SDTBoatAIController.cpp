// Fill out your copyright notice in the Description page of Project Settings.


#include "SDTBoatAIController.h"
#include "Kismet/GameplayStatics.h"
#include "SDTPathFollowingComponent.h"
#include "SDTBridge.h"
#include "SDTBoat.h"

#include "SDTBoatOperator.h"

#include "Blueprint/AIBlueprintHelperLibrary.h"

#include "DrawDebugHelpers.h"
#include "NavigationPath.h"

void ASDTBoatAIController::Tick(float deltaTime)
{
	Super::Tick(deltaTime);
}

void ASDTBoatAIController::GoToBestTarget(float deltaTime)
{
	APawn* pawn = GetPawn();
	ASDTBoat* boat = Cast<ASDTBoat>(pawn);

	switch (m_BoatState)
	{
		case BoatState::SPAWNED:
		{
			FString tag("WaitPoint_Start_Water");
			AActor* actor = FindActorWithTag(tag, false);

			if (actor != nullptr)
			{
				// TODO : Agents wants to move towards actor

				UAIBlueprintHelperLibrary::SimpleMoveToLocation(this, actor->GetActorLocation());
				
				m_BoatState = BoatState::GO_TO_START_BRIDGE;
				m_ReachedTarget = false;
			}

			break;
		}
		case BoatState::GO_TO_START_BRIDGE:
		{
			// Nothing to do
			break;
		}
		case BoatState::WAIT_AT_START_BRIDGE:
		{
			// Check if bridge is down
			FString tag("Bridge_0");
			AActor* actor = FindActorWithTag(tag, false);
			ASDTBridge* bridge = Cast<ASDTBridge>(actor);

			// Once the bridge is down, we go through
			if (bridge != nullptr && bridge->GetState() == EBridgeState::BRIDGE_UP)
			{
				m_BoatState = BoatState::GO_TO_OPERATOR;
			}

			break;
		}
		case BoatState::GO_TO_OPERATOR:
		{
			TArray<AActor*> foundActors;
			UGameplayStatics::GetAllActorsOfClass(this, ASDTBoatOperator::StaticClass(), foundActors);

			for (AActor* actor : foundActors)
			{
				ASDTBoatOperator* boatOperator = Cast<ASDTBoatOperator>(actor);
				if (boatOperator->IsAvailable())
				{
					boatOperator->Reserve(this);
					boatOperator->Activate();

					// TODO : we want to move the agent towards the DropLocation of the boatOperator 
					// Check ASDTBoatOperator::GetDropLocation to get the location.
					// Note that m_ReachedTarget should be set to FALSE if the move is valid!
					UAIBlueprintHelperLibrary::SimpleMoveToLocation(this, boatOperator->GetDropLocation());
					m_ReachedTarget = false;

					break;
				}
			}

			break;
		}
		case BoatState::WAIT_AT_OPERATOR:
		{
			// Nothing to do, wait for notification to advance
			break;
		}
		case BoatState::GO_TO_END_BRIDGE:
		{
			// Nothing to do
			m_ReachedTarget = false;
			break;
		}
		case BoatState::WAIT_AT_END_BRIDGE:
		{
			// Check if bridge is down
			FString tag("Bridge_1");
			AActor* actor = FindActorWithTag(tag, false);
			ASDTBridge* bridge = Cast<ASDTBridge>(actor);

			// Once the bridge is down, we go through
			if (bridge != nullptr && bridge->GetState() == EBridgeState::BRIDGE_UP)
			{
				m_BoatState = BoatState::GO_TO_DESPAWN;

				tag = "WaitPoint_Water_2";
				actor = FindActorWithTag(tag, false);
				if (actor != nullptr)
				{
					// TODO : Agents wants to move towards actor
					UAIBlueprintHelperLibrary::SimpleMoveToLocation(this, actor->GetActorLocation());
				}
			}

			break;
		}
		case BoatState::GO_TO_DESPAWN:
		{
			// Nothing to do
			m_ReachedTarget = false;
			break;
		}
		case BoatState::DESPAWN:
		{
			UnPossess();
			Destroy();

			pawn->Destroy();
			break;
		}
	}
}

void ASDTBoatAIController::NotifyUnloadComplete()
{
	m_BoatState = BoatState::GO_TO_END_BRIDGE;
	
	FString tag("WaitPoint_End_Water");
	AActor* actor = FindActorWithTag(tag, false);
	if (actor != nullptr)
	{
		// TODO : Agents wants to move towards actor
		UAIBlueprintHelperLibrary::SimpleMoveToLocation(this, actor->GetActorLocation());
	}
}

void ASDTBoatAIController::ShowNavigationPath()
{
	// Show current navigation path DrawDebugLine and DrawDebugSphere
	// Use the UPathFollowingComponent of the AIController to get the path
	// This function is called while m_ReachedTarget is false 
	// Check void ASDTBaseAIController::Tick for how it works.

	UPathFollowingComponent* PathFollowingComp = GetPathFollowingComponent();
	if (!PathFollowingComp)
	{
		return;
	}

	FNavPathSharedPtr CurrentPath = PathFollowingComp->GetPath();
	if (!CurrentPath.IsValid())
	{
		return;
	}

	const TArray<FNavPathPoint>& points = CurrentPath->GetPathPoints();

	// Draw navigation path.
	for (int32 i = 0; i < points.Num(); ++i)
	{
		DrawDebugSphere(GetWorld(), points[i].Location, 15.f, 8, FColor::Green, false, 0.1f);
	    
		if (i < points.Num() - 1)
		{
			DrawDebugLine(GetWorld(), points[i].Location, points[i + 1].Location, FColor::Red, false, 0.1f, 0, 3.f);
		}
	}
}

BoatState ASDTBoatAIController::GetBoatState()
{
	return m_BoatState;
}

void ASDTBoatAIController::AIStateInterrupted()
{
	StopMovement();

	m_ReachedTarget = false;
}

void ASDTBoatAIController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);

	m_ReachedTarget = true;

	switch (m_BoatState)
	{
		case BoatState::GO_TO_START_BRIDGE:
		{
			m_BoatState = BoatState::WAIT_AT_START_BRIDGE;
			break;
		}
		case BoatState::GO_TO_OPERATOR:
		{
			m_BoatState = BoatState::WAIT_AT_OPERATOR;
			break;
		}
		case BoatState::GO_TO_END_BRIDGE:
		{
			m_BoatState = BoatState::WAIT_AT_END_BRIDGE;
			break;
		}
		case BoatState::GO_TO_DESPAWN:
		{
			m_BoatState = BoatState::DESPAWN;
			break;
		}
	}
}