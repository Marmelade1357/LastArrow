#include "Enemies/StateTree/LADuckTasks.h"
#include "LastArrow.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Castle/LADefenseStructure.h"
#include "Castle/LATreasureVault.h"
#include "Components/BoxComponent.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyArrow.h"
#include "Data/LADuckTypeData.h"
#include "Enemies/LAEnemyLane.h"
#include "Enemies/StateTree/LADuckMovement.h"
#include "StateTreeExecutionContext.h"

namespace
{
	/** MoveTo starten; scheitert es sofort, nach RetryDelay neu versuchen. */
	void StartMove(AAIController& Controller, const FVector& Target, float& RetryIn)
	{
		RetryIn = LADuckMovement::Start(Controller, Target) ? 0.f : LADuckMovement::RetryDelay;
	}

	/** Wartezeit nach einem Fehlschlag abarbeiten. true = in diesem Tick nichts weiter tun. */
	bool TickRetry(AAIController& Controller, const FVector& Target, float& RetryIn, float DeltaTime)
	{
		if (RetryIn <= 0.f)
		{
			return false;
		}
		RetryIn -= DeltaTime;
		if (RetryIn <= 0.f)
		{
			StartMove(Controller, Target, RetryIn);
		}
		return true;
	}

	/** Fehlschlag merken; gewarnt wird nur einmal pro Zustand, Enten im Gedränge warten sonst einfach. */
	void HandleMoveFailure(const ALADuckBase& Duck, float& RetryIn, bool& bWarned)
	{
		if (!bWarned)
		{
			UE_LOG(LogLastArrow, Warning, TEXT("%s: MoveTo gescheitert, versuche es alle %.1f s erneut"),
				*Duck.GetName(), LADuckMovement::RetryDelay);
			bWarned = true;
		}
		RetryIn = LADuckMovement::RetryDelay;
	}
}

// ---------- FollowLane ----------

EStateTreeRunStatus FLATask_FollowLane::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.Actor || !Data.AIController || !Data.Actor->GetLane())
	{
		return EStateTreeRunStatus::Failed;
	}
	Data.bWarnedMoveFailure = false;
	if (!LADuckMovement::PickForwardTarget(*Data.Actor, Data.TargetLocation, Data.TargetDistance, Data.bTargetIsGate))
	{
		return EStateTreeRunStatus::Succeeded;
	}
	StartMove(*Data.AIController, Data.TargetLocation, Data.RetryIn);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FLATask_FollowLane::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	ALADuckBase& Duck = *Data.Actor;
	AAIController& Controller = *Data.AIController;
	const ALAEnemyLane* Lane = Duck.GetLane();

	if (TickRetry(Controller, Data.TargetLocation, Data.RetryIn, DeltaTime))
	{
		return EStateTreeRunStatus::Running;
	}

	// Das Tor ist gefallen, während die Ente noch unterwegs war: gleich weiter zum nächsten Punkt
	if (Data.bTargetIsGate && !Lane->IsGateBlocking())
	{
		if (!LADuckMovement::PickForwardTarget(Duck, Data.TargetLocation, Data.TargetDistance, Data.bTargetIsGate))
		{
			return EStateTreeRunStatus::Succeeded;
		}
		StartMove(Controller, Data.TargetLocation, Data.RetryIn);
		return EStateTreeRunStatus::Running;
	}

	// Ansturm zählt bis zum Tor bzw. bis zum Lane-Ende bei der Kammer
	Duck.UpdateRush(Data.bTargetIsGate ? Data.TargetLocation : Lane->GetPointLocation(Lane->GetNumPoints() - 1));

	const float ReachRadius = Data.bTargetIsGate ? Lane->GetGateReachRadius() : LADuckMovement::PointReachRadius;
	switch (LADuckMovement::Poll(Controller, Data.TargetLocation, ReachRadius))
	{
	case LADuckMovement::EResult::Reached:
		Duck.SetLaneProgress(Data.TargetDistance);
		if (Data.bTargetIsGate
			|| !LADuckMovement::PickForwardTarget(Duck, Data.TargetLocation, Data.TargetDistance, Data.bTargetIsGate))
		{
			return EStateTreeRunStatus::Succeeded;
		}
		StartMove(Controller, Data.TargetLocation, Data.RetryIn);
		break;
	case LADuckMovement::EResult::Failed:
		HandleMoveFailure(Duck, Data.RetryIn, Data.bWarnedMoveFailure);
		break;
	default:
		break;
	}
	return EStateTreeRunStatus::Running;
}

void FLATask_FollowLane::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
	if (Data.Actor)
	{
		Data.Actor->SetRushing(false);
	}
}

// ---------- Escape ----------

EStateTreeRunStatus FLATask_Escape::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.Actor || !Data.AIController || !Data.Actor->GetLane())
	{
		return EStateTreeRunStatus::Failed;
	}
	Data.bWarnedMoveFailure = false;
	if (Data.Actor->HasEscaped())
	{
		return EStateTreeRunStatus::Running;
	}
	if (!LADuckMovement::PickBackwardTarget(*Data.Actor, Data.TargetLocation, Data.TargetDistance))
	{
		Data.Actor->Escape();
		return EStateTreeRunStatus::Running;
	}
	StartMove(*Data.AIController, Data.TargetLocation, Data.RetryIn);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FLATask_Escape::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	ALADuckBase& Duck = *Data.Actor;
	AAIController& Controller = *Data.AIController;

	// Nach Escape() wartet die Ente nur noch auf ihr Ende; kein Neustart des Baums
	if (Duck.HasEscaped() || TickRetry(Controller, Data.TargetLocation, Data.RetryIn, DeltaTime))
	{
		return EStateTreeRunStatus::Running;
	}

	switch (LADuckMovement::Poll(Controller, Data.TargetLocation, LADuckMovement::PointReachRadius))
	{
	case LADuckMovement::EResult::Reached:
		Duck.SetLaneProgress(Data.TargetDistance);
		if (!LADuckMovement::PickBackwardTarget(Duck, Data.TargetLocation, Data.TargetDistance))
		{
			Duck.Escape();
			break;
		}
		StartMove(Controller, Data.TargetLocation, Data.RetryIn);
		break;
	case LADuckMovement::EResult::Failed:
		HandleMoveFailure(Duck, Data.RetryIn, Data.bWarnedMoveFailure);
		break;
	default:
		break;
	}
	return EStateTreeRunStatus::Running;
}

void FLATask_Escape::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
}

// ---------- AttackStructure ----------

EStateTreeRunStatus FLATask_AttackStructure::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.Actor)
	{
		return EStateTreeRunStatus::Failed;
	}
	if (!Data.Actor->IsBlockedByStructure())
	{
		return EStateTreeRunStatus::Succeeded;
	}
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
	Data.TimeToNextHit = Data.Actor->GetAttackInterval();
	if (Data.Actor->GetTypeData() && Data.Actor->GetTypeData()->FuseTime > 0.f)
	{
		Data.Actor->StartFuse();   // Sprenger: Lunte statt Schlag, die Explosion macht der Kobold selbst
		return EStateTreeRunStatus::Running;
	}
	Data.Actor->SetAttacking(true);   // Angriffsschleife startet mit dem Schlagtakt, der Treffer landet am Schleifenende
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FLATask_AttackStructure::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	ALADuckBase& Duck = *Data.Actor;
	ALADefenseStructure* Structure = Duck.GetBlockingStructure();
	if (!Structure || !Duck.IsBlockedByStructure())
	{
		return EStateTreeRunStatus::Succeeded;   // Tor gefallen: Root wählt FollowLane
	}

	Data.TimeToNextHit -= DeltaTime;
	if (Data.TimeToNextHit <= 0.f)
	{
		if (Duck.IsRanged())
		{
			ALAEnemyArrow::Fire(Duck.GetWorld(), Duck.GetHeadWorldLocation() + FVector(0.0, 0.0, -20.0), Structure, Duck.GetStructureDamagePerHit(), &Duck);
		}
		else if (!Duck.IsFusing())
		{
			Structure->DamageStructure(Duck.GetStructureDamagePerHit(), &Duck);
		}
		Data.TimeToNextHit += Duck.GetAttackInterval();
	}
	return EStateTreeRunStatus::Running;
}

void FLATask_AttackStructure::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.Actor)
	{
		Data.Actor->SetAttacking(false);
	}
}

// ---------- PushToVault ----------

EStateTreeRunStatus FLATask_PushToVault::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const ALATreasureVault* Vault = Data.Actor ? Data.Actor->GetVault() : nullptr;
	if (!Data.AIController || !Vault || !Vault->GetLootZone())
	{
		return EStateTreeRunStatus::Failed;
	}
	if (Data.Actor->IsInLootZone())
	{
		return EStateTreeRunStatus::Succeeded;
	}
	Data.bWarnedMoveFailure = false;
	Data.TargetLocation = Vault->GetLootZone()->GetComponentLocation();
	StartMove(*Data.AIController, Data.TargetLocation, Data.RetryIn);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FLATask_PushToVault::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	ALADuckBase& Duck = *Data.Actor;
	AAIController& Controller = *Data.AIController;

	if (Duck.IsInLootZone())
	{
		return EStateTreeRunStatus::Succeeded;
	}
	if (TickRetry(Controller, Data.TargetLocation, Data.RetryIn, DeltaTime))
	{
		return EStateTreeRunStatus::Running;
	}
	Duck.UpdateRush(Data.TargetLocation);

	switch (LADuckMovement::Poll(Controller, Data.TargetLocation, LADuckMovement::PointReachRadius))
	{
	case LADuckMovement::EResult::Reached:
		return EStateTreeRunStatus::Succeeded;
	case LADuckMovement::EResult::Failed:
		HandleMoveFailure(Duck, Data.RetryIn, Data.bWarnedMoveFailure);
		break;
	default:
		break;
	}
	return EStateTreeRunStatus::Running;
}

void FLATask_PushToVault::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
	if (Data.Actor)
	{
		Data.Actor->SetRushing(false);
	}
}

// ---------- StealGold ----------

EStateTreeRunStatus FLATask_StealGold::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.Actor)
	{
		return EStateTreeRunStatus::Failed;
	}
	if (Data.Actor->HasLooted())
	{
		return EStateTreeRunStatus::Succeeded;
	}
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
	Data.Elapsed = 0.f;
	Data.Actor->StartLooting();
	Data.Actor->SetLooting(true);   // Pick-Hiebe an der Truhe, solange geplündert wird
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FLATask_StealGold::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.Elapsed += DeltaTime;
	if (Data.Elapsed < Data.LootDuration)
	{
		return EStateTreeRunStatus::Running;
	}

	ALADuckBase& Duck = *Data.Actor;
	ALATreasureVault* Vault = Duck.GetVault();
	const int32 Taken = Vault ? Vault->StealGold(Duck.GetStealAmount()) : 0;
	if (Vault)
	{
		Vault->DamageHeart(Duck.GetHeartDamage());   // plündern verletzt das Herz des Schlosses
	}
	Duck.SetLoot(Taken);   // auch 0: die Ente flieht trotzdem (Architektur 6.2)
	return EStateTreeRunStatus::Succeeded;
}

void FLATask_StealGold::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.Actor)
	{
		Data.Actor->SetLooting(false);
	}
}
