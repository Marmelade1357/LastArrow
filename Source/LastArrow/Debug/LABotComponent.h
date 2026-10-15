#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LABotComponent.generated.h"

class ULABowComponent;
class ALADuckBase;

/**
 * Test-Spieler (nur Entwicklung, Startparameter -LABot): zielt mit Vorhalt auf die gefährlichsten Kobolde, schießt gespannt oder
 * als Schnellschuss und wählt die Pfeilart nach Lage. Dient dazu, komplette Runs im Zeitraffer zu spielen und das Balancing zu messen.
 */
UCLASS(ClassGroup = (LastArrow))
class LASTARROW_API ULABotComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULABotComponent();

	/** Läuft nur, wenn -LABot angegeben ist. */
	static bool IsEnabled();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	ALADuckBase* PickTarget(const FVector& From) const;
	int32 PickKind(const ULABowComponent& Bow, const ALADuckBase& Target) const;
	/** Gold in Tuerme stecken: Plaetze bebauen, dann alle Tuerme abwechselnd auf Schnellfeuer und Durchschlag verbessern. */
	void ManageTowers(float DeltaTime);

	bool bHolding = false;
	double HoldStart = 0.0;
	float AimErrorYaw = 0.f;
	float AimErrorPitch = 0.f;
	float TowerTimer = 0.f;
	bool bNextRapid = true;
};
