#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Weapons/LABowFeelMath.h"
#include "Weapons/LABowTypes.h"
#include "Arrows/LAStatMath.h"
#include "LABowComponent.generated.h"

class ALAArrowProjectile;
class ULAArrowDefinition;
class ULALoadoutComponent;
class APawn;
class UAudioComponent;
class USceneComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FLAOnChargeStarted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FLAOnBowFired, float, Charge, bool, bFullCharge);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLAOnHitConfirmed, const FLAHitInfo&, HitInfo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLAOnChargeStage, int32, Stage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLAOnArrowKindChanged, int32, Kind);
/** Das Magazin ist leer: das Nachladen beginnt und dauert so viele Sekunden. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FLAOnReloadStarted, float, Seconds);

/**
 * Bogen: Antippen = Schnellschuss, Halten und Loslassen = gespannter Schuss (Architektur 3.1a / 4.3).
 * Netzwerk (Architektur 5.2): Der Schütze sieht seinen Pfeil sofort, der Server simuliert die echten Pfeile,
 * alle anderen bekommen eine kosmetische Kopie.
 * Dazu (Architektur 7.16): vier Spannungsstufen mit Rast-Klick, Köcher mit Nachschub, vier Pfeilarten, Sounds.
 */
UCLASS(ClassGroup = (LastArrow), meta = (BlueprintSpawnableComponent))
class LASTARROW_API ULABowComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULABowComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Eingabe des lokal steuernden Spielers. */
	UFUNCTION(BlueprintCallable, Category = "Bow") void PressFire();
	UFUNCTION(BlueprintCallable, Category = "Bow") void ReleaseFire();
	UFUNCTION(BlueprintCallable, Category = "Bow") void SetAiming(bool bNewAiming) { bAiming = bNewAiming; }

	/** Spannung 0..1 mit ease-out. */
	UFUNCTION(BlueprintPure, Category = "Bow") float GetCharge() const;
	UFUNCTION(BlueprintPure, Category = "Bow") bool IsCharging() const { return bCharging; }
	UFUNCTION(BlueprintPure, Category = "Bow") bool IsAiming() const { return bAiming; }
	UFUNCTION(BlueprintPure, Category = "Bow") const FLABowStats& GetStats() const { return Stats; }

	/** Spannungsstufe 0..3 (Schnell, halb, fast voll, voll). */
	UFUNCTION(BlueprintPure, Category = "Bow") int32 GetChargeStage() const { return bCharging ? LABowFeel::StageOf(GetCharge()) : -1; }

	// Köcher
	UFUNCTION(BlueprintPure, Category = "Bow") int32 GetArrowsLeft() const { return ArrowsLeft; }
	UFUNCTION(BlueprintPure, Category = "Bow") int32 GetMaxArrows() const { return FMath::RoundToInt(Stats.MaxArrows); }
	UFUNCTION(BlueprintPure, Category = "Bow") bool IsAmmoEnabled() const;
	// Magazin (Gewehr): ersetzt den Köcher; die Zahl zählt nur beim Schützen
	UFUNCTION(BlueprintPure, Category = "Bow") bool UsesMagazine(int32 Kind) const;
	UFUNCTION(BlueprintPure, Category = "Bow") int32 GetMagRounds(int32 Kind) const;
	UFUNCTION(BlueprintPure, Category = "Bow") int32 GetMagSize(int32 Kind) const;
	UFUNCTION(BlueprintPure, Category = "Bow") bool IsReloading() const;
	/** Reicht der Köcher für einen Schuss der gewählten Pfeilart? */
	UFUNCTION(BlueprintPure, Category = "Bow") bool CanAffordSelected() const;

	// Pfeilarten (lokal gewählt, im Schuss mitgeschickt)
	UFUNCTION(BlueprintCallable, Category = "Bow") void SelectKind(int32 Kind);
	UFUNCTION(BlueprintCallable, Category = "Bow") void CycleKind(int32 Direction);
	UFUNCTION(BlueprintPure, Category = "Bow") int32 GetSelectedKind() const { return SelectedKind; }

	/** Verbindet den Bogen mit den Pfeil-Slots und Upgrades des Spielers (Architektur 8). Ohne Loadout gelten die vier eingebauten Pfeilarten. */
	void SetLoadout(ULALoadoutComponent* InLoadout);
	UFUNCTION(BlueprintPure, Category = "Bow") bool HasLoadout() const { return Loadout.IsValid(); }
	/** Anzahl wählbarer Pfeilarten (Slots mit Loadout, sonst 4). */
	UFUNCTION(BlueprintPure, Category = "Bow") int32 GetKindCount() const;
	UFUNCTION(BlueprintPure, Category = "Bow") bool IsKindAvailable(int32 Kind) const;
	const ULAArrowDefinition* GetDefinition(int32 Kind) const;
	int32 GetKindCost(int32 Kind) const;
	float GetFireInterval() const;
	/** Schussfolge einer bestimmten Waffe (der Server prüft damit den Schuss des Clients, nicht die selbst gewählte Waffe). */
	float GetFireIntervalFor(int32 Kind) const;
	float GetChargeTime() const;

	/** Werte setzen, z. B. aus den Upgrades. Muss auf Server und Schütze gleich sein. */
	void SetStats(const FLABowStats& NewStats) { Stats = NewStats; }

	/** Woher die Pfeile starten (Socket am Bogen-Mesh). Ohne Muzzle: Punkt vor der Kamera. */
	UFUNCTION(BlueprintCallable, Category = "Bow")
	void SetMuzzle(USceneComponent* InMuzzleComponent, FName InSocketName);

	/** Position der Mündung, falls ein Muzzle gesetzt ist; sonst Nullvektor (für Zielhilfen). */
	FVector GetMuzzleWorldLocation() const;

	/** Server: ein echter Pfeil hat getroffen. Leitet den Hitmarker an den Schützen weiter und gibt bei Abschüssen Pfeile zurück. */
	void NotifyHitConfirmed(const FLAHitInfo& HitInfo);

	UPROPERTY(BlueprintAssignable, Category = "Bow") FLAOnChargeStarted OnChargeStarted;
	UPROPERTY(BlueprintAssignable, Category = "Bow") FLAOnBowFired OnFired;
	/** Nur beim Schützen: Treffer bestätigt (Hitmarker, Treffer-Sound). */
	UPROPERTY(BlueprintAssignable, Category = "Bow") FLAOnHitConfirmed OnHitConfirmed;
	/** Beim Schützen: eine höhere Spannungsstufe wurde erreicht (Rast-Klick, Anzeige). */
	UPROPERTY(BlueprintAssignable, Category = "Bow") FLAOnChargeStage OnChargeStage;
	UPROPERTY(BlueprintAssignable, Category = "Bow") FLAOnArrowKindChanged OnArrowKindChanged;
	UPROPERTY(BlueprintAssignable, Category = "Bow") FLAOnReloadStarted OnReloadStarted;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") FLABowStats Stats;
	UPROPERTY(EditDefaultsOnly, Category = "Bow") TSubclassOf<ALAArrowProjectile> ArrowClass;

	/** Pfeilarten als Data Assets, Index = Pfeilart (Slot). Leer = eingebaute Werte (Normal, Feuer, Eis, Spreng). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") TArray<TObjectPtr<ULAArrowDefinition>> ArrowDefinitions;
	/** Upgrades des laufenden Runs; gelten für alle Pfeile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") TArray<FLAStatModifier> RunModifiers;

	/** Tipp so kurz vor Ende des Nachladens wird als Schnellschuss nachgeholt. */
	UPROPERTY(EditDefaultsOnly, Category = "Bow") float BufferWindow = 0.15f;

	/** Ab dieser Spannung gilt ein Schuss als voll gespannt. */
	UPROPERTY(EditDefaultsOnly, Category = "Bow") float FullChargeThreshold = 0.99f;

	/** Server-Prüfung: so weit darf die gemeldete Muzzle vom Pawn entfernt sein. */
	UPROPERTY(EditDefaultsOnly, Category = "Bow|Network") float MaxMuzzleDistance = 300.f;

	/** Server-Prüfung: Toleranz für Ping-Schwankungen beim Nachladen. */
	UPROPERTY(EditDefaultsOnly, Category = "Bow|Network") float FireIntervalTolerance = 0.75f;

private:
	UFUNCTION(Server, Reliable)
	void Server_Fire(const FLAShot& Shot);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_FireCosmetic(const FLAShot& Shot);

	UFUNCTION(Client, Unreliable)
	void Client_HitConfirmed(const FLAHitInfo& HitInfo);

	void BeginCharge();
	bool IsAutomatic(int32 Kind) const;
	/** Dauerfeuer: ein Schuss ohne Spannen. */
	void FireAutomatic();
	void OnReady();
	void PlayNock();
	void Fire(float Charge);
	void StopDrawSound();
	void PlayFireSfx(const FLAShot& Shot, bool bLocalShooter);

	FLAShot BuildShot(float Charge) const;
	bool ValidateShot(const FLAShot& Shot);
	void SpawnArrows(const FLAShot& Shot, bool bCosmetic);
	FLAArrowPayload BuildPayload(float Charge, int32 Kind) const;
	void GatherModifiers(const ULAArrowDefinition* Definition, TArray<FLAStatModifier>& Out) const;
	TArray<FLAStatModifier> BowWideModifiers() const;
	UFUNCTION() void HandleLoadoutChanged();
	FVector GetMuzzleLocation(const FVector& ViewLoc, const FRotator& ViewRot) const;

	/** Server: Pfeile aus dem Köcher nehmen; false, wenn nicht genug da sind. */
	bool TryConsume(int32 Cost);
	void RegenQuiver();
	void RefreshArrowsLeft();

	APawn* GetPawn() const;
	bool IsLocallyControlled() const;

	UPROPERTY() TWeakObjectPtr<USceneComponent> MuzzleComponent;
	FName MuzzleSocket = NAME_None;

	bool bTriggerHeld = false;
	/** Schuss im Magazin je Slot (-1 = voll). */
	TArray<int32> MagRounds;
	double ReloadEndTime = 0.0;
	bool bCharging = false;
	bool bBufferedTap = false;
	bool bAiming = false;
	double ChargeStartTime = 0.0;
	double NextReadyTime = 0.0;
	double LastServerShotTime = -1000.0;
	double LastEmptyClickTime = -1000.0;
	int32 LastStage = 0;
	int32 SelectedKind = 0;
	TWeakObjectPtr<ULALoadoutComponent> Loadout;
	FTimerHandle ReadyTimer;
	FTimerHandle NockTimer;
	FTimerHandle RegenTimer;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> DrawSound;

	/** Sichtbarer Köcherstand (repliziert); der genaue Wert mit Bruchteilen lebt nur auf dem Server. */
	UPROPERTY(Replicated) int32 ArrowsLeft = 24;
	float QuiverFloat = 24.f;
};
