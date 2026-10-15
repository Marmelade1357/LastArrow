#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/LACombatTarget.h"
#include "LACarrierBird.generated.h"

class ALADuckBase;
class ALAEnemyLane;
class USphereComponent;
class ULAHealthComponent;

/**
 * Trägervogel: packt einen Kobold am Burgtor des Feindes, fliegt über das Feld und setzt ihn kurz vor deinem Tor ab, an der Mauer der Verteidiger
 * vorbei. Der Kobold ruht auf dem Flug (kein Verhalten, keine Kollision) und läuft nach der Landung auf seinem Weg weiter.
 */
UCLASS()
class LASTARROW_API ALACarrierBird : public AActor, public ILACombatTarget
{
	GENERATED_BODY()

public:
	ALACarrierBird();
	virtual void Tick(float DeltaSeconds) override;

	// ILACombatTarget: Pfeile und Türme können den Vogel abschießen; dann fällt sein Kobold
	virtual ULAHealthComponent* GetHealthComponent() const override { return Health; }
	/** Fluggeschwindigkeit (cm/s) für das Vorhalten der Türme. */
	FVector GetAirVelocity() const { return bDying ? FVector::ZeroVector : AirVelocity; }
	/** Geflogene Strecke ab dem Feindtor (zum Vergleichen mit dem Fortschritt der Kobolde). */
	float GetFlownDistance() const { return Flown; }

	/** Nur Server. Spawnt einen Vogel am Anfang des Wegs, der den Kobold zum Absetzpunkt vor dem Tor trägt. */
	static ALACarrierBird* Deliver(UWorld* World, ALADuckBase* Cargo, ALAEnemyLane* Lane);

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> HitSphere;
	UPROPERTY(VisibleAnywhere) TObjectPtr<ULAHealthComponent> Health;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> RootLeft;
	UPROPERTY(Transient) TObjectPtr<USceneComponent> RootRight;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WingLeft;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WingRight;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> TipLeft;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> TipRight;

	TWeakObjectPtr<ALADuckBase> Cargo;
	TWeakObjectPtr<ALAEnemyLane> Lane;
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	float DropDistance = 0.f;
	float Flown = 0.f;
	float Length = 1.f;
	float Age = 0.f;
	float LeaveTime = -1.f;
	bool bDropped = false;
	UFUNCTION() void HandleDied(ULAHealthComponent* HealthComp, AController* Killer);
	/** Lässt den Kobold los (am Ziel oder wenn der Vogel getroffen wurde). bFall: er fällt aus der Luft und nimmt Schaden. */
	void ReleaseCargo(bool bFall);
	virtual void BeginPlay() override;

	FVector AirVelocity = FVector::ZeroVector;
	bool bDying = false;
	float FallSpeed = 0.f;
	static constexpr float BirdHealth = 45.f;
	static constexpr float FlightSpeed = 620.f;
	static constexpr float FlightHeight = 1300.f;
};
