#include "Enemies/StateTree/LADuckMovement.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyLane.h"
#include "Navigation/PathFollowingComponent.h"

bool LADuckMovement::PickForwardTarget(const ALADuckBase& Duck, FVector& OutLocation, float& OutDistance, bool& bOutIsGate)
{
	const ALAEnemyLane* Lane = Duck.GetLane();
	if (!Lane)
	{
		return false;
	}
	const float Progress = Duck.GetLaneProgress();
	const int32 Next = Lane->FindNextPointIndex(Progress);
	const float AttackDistance = Duck.GetGateAttackDistance();

	if (Lane->IsGateBlocking() && Progress < AttackDistance - 1.f
		&& (Next == INDEX_NONE || Lane->GetPointDistance(Next) >= AttackDistance))
	{
		OutLocation = Duck.GetGateAttackLocation();
		OutDistance = AttackDistance;
		bOutIsGate = true;
		return true;
	}
	if (Next == INDEX_NONE)
	{
		return false;
	}
	OutLocation = Lane->GetPointLocation(Next);
	// Eigene Spur: seitlich versetzt, solange der Weg im freien Gelaende liegt (im Burghof bleibt die Fuehrung eng)
	if (OutLocation.X > -8300.0)
	{
		const FVector From = Next > 0 ? Lane->GetPointLocation(Next - 1) : Duck.GetActorLocation();
		const FVector Direction = (OutLocation - From).GetSafeNormal2D();
		OutLocation += FVector(-Direction.Y, Direction.X, 0.0) * Duck.GetLaneOffset();
	}
	OutDistance = Lane->GetPointDistance(Next);
	bOutIsGate = false;
	return true;
}

bool LADuckMovement::PickBackwardTarget(const ALADuckBase& Duck, FVector& OutLocation, float& OutDistance)
{
	const ALAEnemyLane* Lane = Duck.GetLane();
	const int32 Prev = Lane ? Lane->FindPrevPointIndex(Duck.GetLaneProgress()) : INDEX_NONE;
	if (Prev == INDEX_NONE)
	{
		return false;
	}
	OutLocation = Lane->GetPointLocation(Prev);
	OutDistance = Lane->GetPointDistance(Prev);
	return true;
}

bool LADuckMovement::Start(AAIController& Controller, const FVector& Target)
{
	const EPathFollowingRequestResult::Type Result = Controller.MoveToLocation(Target, /*AcceptanceRadius*/ 50.f,
		/*bStopOnOverlap*/ true, /*bUsePathfinding*/ true, /*bProjectDestinationToNavigation*/ true,
		/*bCanStrafe*/ false, /*FilterClass*/ nullptr, /*bAllowPartialPath*/ true);
	return Result != EPathFollowingRequestResult::Failed;
}

LADuckMovement::EResult LADuckMovement::Poll(const AAIController& Controller, const FVector& Target, float ReachRadius)
{
	const APawn* Pawn = Controller.GetPawn();
	if (!Pawn)
	{
		return EResult::Failed;
	}
	if (FVector::Dist2D(Pawn->GetActorLocation(), Target) <= ReachRadius)
	{
		return EResult::Reached;
	}
	return Controller.GetMoveStatus() == EPathFollowingStatus::Idle ? EResult::Failed : EResult::Moving;
}
