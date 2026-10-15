#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAEnemyLane.generated.h"

class USplineComponent;
class ALADefenseStructure;

/**
 * Angriffsroute vom Spawn (Punkt 0) bis in die LootZone der Schatzkammer (letzter Punkt).
 * Punkt 0 ist zugleich der Fluchtpunkt. Die Punkte werden als LanePoints gesetzt (mit Widget im Editor),
 * daraus entsteht ein linearer Spline. Alle Distanzen sind Spline-Distanzen ab Punkt 0.
 */
UCLASS()
class LASTARROW_API ALAEnemyLane : public AActor
{
	GENERATED_BODY()

public:
	ALAEnemyLane();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** Setzt die Punkte in Weltkoordinaten (Tests, Werkzeuge) und baut Spline und Tor-Distanz neu. */
	void SetLanePoints(const TArray<FVector>& WorldPoints);
	void SetBlockingStructure(ALADefenseStructure* Structure);

	USplineComponent* GetSpline() const { return Spline; }
	ALADefenseStructure* GetBlockingStructure() const { return BlockingStructure; }

	float GetLength() const;
	int32 GetNumPoints() const;
	float GetPointDistance(int32 Index) const;
	FVector GetPointLocation(int32 Index) const;
	FVector GetLocationAtDistance(float Distance) const;

	/** Erster Punkt hinter Distance, sonst INDEX_NONE. */
	int32 FindNextPointIndex(float Distance) const;
	/** Letzter Punkt vor Distance, sonst INDEX_NONE. */
	int32 FindPrevPointIndex(float Distance) const;

	/** Steht das Tor dieser Lane noch? */
	bool IsGateBlocking() const;
	/** Spline-Distanz des Tors, -1 ohne Tor. */
	float GetGateDistance() const { return GateDistance; }
	/** Hier bleiben die Enten vor dem Tor stehen und greifen an. */
	float GetGateAttackDistance() const;
	FVector GetGateAttackLocation() const;
	/** So nah am Angriffspunkt gilt eine Ente als "am Tor", damit auch hintere Enten im Gedränge angreifen. */
	float GetGateReachRadius() const { return GateReachRadius; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Lane") TObjectPtr<USplineComponent> Spline;

	/** Lokale Punkte relativ zum Actor. Punkt 0 = Spawn und Fluchtpunkt, letzter Punkt in der LootZone. */
	UPROPERTY(EditAnywhere, Category = "Lane", meta = (MakeEditWidget))
	TArray<FVector> LanePoints;

	UPROPERTY(EditAnywhere, Category = "Lane") TObjectPtr<ALADefenseStructure> BlockingStructure;
	UPROPERTY(EditAnywhere, Category = "Lane", meta = (ClampMin = "0")) float GateStandOff = 150.f;
	UPROPERTY(EditAnywhere, Category = "Lane", meta = (ClampMin = "0")) float GateReachRadius = 400.f;

private:
	void RebuildSpline();
	void RecomputeGateDistance();

	float GateDistance = -1.f;
};
