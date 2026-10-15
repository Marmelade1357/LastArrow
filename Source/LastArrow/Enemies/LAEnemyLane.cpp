#include "Enemies/LAEnemyLane.h"
#include "Castle/LADefenseStructure.h"
#include "Components/SplineComponent.h"

ALAEnemyLane::ALAEnemyLane()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;   // steht im Level; Server und Clients haben dieselbe Lane

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	RootComponent = Spline;
	LanePoints = { FVector::ZeroVector, FVector(1000.f, 0.f, 0.f) };
}

void ALAEnemyLane::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildSpline();
}

void ALAEnemyLane::BeginPlay()
{
	Super::BeginPlay();
	RebuildSpline();   // falls LanePoints ohne erneutes Construction Script geändert wurden (z. B. per Werkzeug)
	RecomputeGateDistance();
}

void ALAEnemyLane::SetLanePoints(const TArray<FVector>& WorldPoints)
{
	LanePoints.Reset(WorldPoints.Num());
	for (const FVector& Point : WorldPoints)
	{
		LanePoints.Add(GetActorTransform().InverseTransformPosition(Point));
	}
	RebuildSpline();
	RecomputeGateDistance();
}

void ALAEnemyLane::SetBlockingStructure(ALADefenseStructure* Structure)
{
	BlockingStructure = Structure;
	RecomputeGateDistance();
}

void ALAEnemyLane::RebuildSpline()
{
	Spline->ClearSplinePoints(false);
	for (int32 Index = 0; Index < LanePoints.Num(); ++Index)
	{
		Spline->AddSplinePoint(LanePoints[Index], ESplineCoordinateSpace::Local, false);
		Spline->SetSplinePointType(Index, ESplinePointType::Linear, false);
	}
	Spline->UpdateSpline();
}

void ALAEnemyLane::RecomputeGateDistance()
{
	GateDistance = -1.f;
	if (BlockingStructure && GetNumPoints() >= 2)
	{
		const float Key = Spline->FindInputKeyClosestToWorldLocation(BlockingStructure->GetActorLocation());
		GateDistance = Spline->GetDistanceAlongSplineAtSplineInputKey(Key);
	}
}

float ALAEnemyLane::GetLength() const
{
	return Spline->GetSplineLength();
}

int32 ALAEnemyLane::GetNumPoints() const
{
	return Spline->GetNumberOfSplinePoints();
}

float ALAEnemyLane::GetPointDistance(int32 Index) const
{
	return Spline->GetDistanceAlongSplineAtSplinePoint(Index);
}

FVector ALAEnemyLane::GetPointLocation(int32 Index) const
{
	return Spline->GetLocationAtSplinePoint(Index, ESplineCoordinateSpace::World);
}

FVector ALAEnemyLane::GetLocationAtDistance(float Distance) const
{
	return Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
}

int32 ALAEnemyLane::FindNextPointIndex(float Distance) const
{
	for (int32 Index = 0; Index < GetNumPoints(); ++Index)
	{
		if (GetPointDistance(Index) > Distance + 1.f)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 ALAEnemyLane::FindPrevPointIndex(float Distance) const
{
	for (int32 Index = GetNumPoints() - 1; Index >= 0; --Index)
	{
		if (GetPointDistance(Index) < Distance - 1.f)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool ALAEnemyLane::IsGateBlocking() const
{
	return BlockingStructure && !BlockingStructure->IsDestroyed() && GateDistance >= 0.f;
}

float ALAEnemyLane::GetGateAttackDistance() const
{
	return FMath::Max(0.f, GateDistance - GateStandOff);
}

FVector ALAEnemyLane::GetGateAttackLocation() const
{
	return GetLocationAtDistance(GetGateAttackDistance());
}
