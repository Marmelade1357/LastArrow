#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/LACombatTarget.h"
#include "Combat/LADamageTypes.h"
#include "Enemies/LAKoboldProps.h"
#include "Enemies/LAAffix.h"
#include "LADuckBase.generated.h"

class USphereComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class ULAHealthComponent;
class ULADuckTypeData;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UMaterialInterface;
class ALAEnemyLane;
class ALADefenseStructure;
class ALATreasureVault;
class ALAGoldPile;

/**
 * Eine Ente. Werte kommen aus ULADuckTypeData, das Verhalten aus dem StateTree des ALADuckAIController (nur Server).
 * Meldet sich auf allen Maschinen in der ULAEnemyRegistry an.
 */
UCLASS()
class LASTARROW_API ALADuckBase : public ACharacter, public ILACombatTarget
{
	GENERATED_BODY()

public:
	ALADuckBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** Nur Server. Spawnt eine Ente am Anfang der Lane und initialisiert sie vor BeginPlay und Possess. */
	/** Mit AtLocation und StartProgress erscheint der Kobold mitten auf dem Weg (Beschwörer): sein Verhalten startet gleich mit dem richtigen Fortschritt. */
	static ALADuckBase* SpawnDuck(UWorld* World, const ULADuckTypeData* Type, ALAEnemyLane* InLane, float HealthMultiplier, const FVector* AtLocation = nullptr, float StartProgress = 0.f);

	/** Nur Server, vor FinishSpawning. Übernimmt Typwerte, Lane und den HealthMultiplier der Welle. */
	void InitDuck(const ULADuckTypeData* Type, ALAEnemyLane* InLane, float HealthMultiplier);

	virtual void Tick(float DeltaSeconds) override;

	// ILACombatTarget
	virtual ULAHealthComponent* GetHealthComponent() const override { return Health; }
	virtual bool IsWeakSpotHit(const FVector& Start, const FVector& End) const override;
	virtual bool IsShootable() const override;
	virtual void OnArrowHit(const FLAArrowPayload& Payload, bool bWeakSpot, const FVector& HitLocation) override;
	virtual int32 GetTargetStatusMask() const override { return StatusFlags; }
	virtual float ModifyIncomingDamage(float Damage, const FLAArrowPayload& Payload, bool bWeakSpot, const FVector& ShotDirection) const override;

	/** Angriffspunkt vor dem Tor dieses Kobolds: Bogenschützen bleiben weiter weg stehen. */
	float GetGateAttackDistance() const;
	FVector GetGateAttackLocation() const;

	/** Nur Server. Brennen (Schaden pro Sekunde über eine Dauer; erneutes Anzünden verlängert nur) und Verlangsamung. */
	void ApplyBurn(float Dps, float Duration, AController* InInstigator);
	void ApplySlow(float Factor, float Duration);
	bool IsBurning() const { return (StatusFlags & 1) != 0; }
	bool IsChilled() const { return (StatusFlags & 2) != 0; }
	bool IsFrozen() const { return (StatusFlags & 4) != 0; }
	bool IsBleeding() const { return (StatusFlags & 8) != 0; }
	bool IsStunned() const { return StunTime > 0.f; }
	/** Nur Server. Blutung stapelt sich (bis MaxStacks), jeder Stapel blutet Dps pro Sekunde; bSpread: springt beim Tod auf einen Nachbarn. */
	void ApplyBleed(float DpsPerStack, float Duration, int32 MaxStacks, AController* InInstigator, bool bSpread);
	/** Nur Server. Einfrieren (Gefroren-Status, steht still) und Betäuben (steht still, ohne Status). */
	void ApplyFreeze(float Duration);
	void ApplyStun(float Duration);
	/** Nur Server. Zieht den Kobold waagerecht mit Velocity (Magnet-Pfeil, Rückstoß); schwere Kobolde (Tank) bleiben stehen. */
	void Pull(const FVector& Velocity);
	/** Treffer mit Wucht (Muskete): kurz zurückfliegen und die Rückstoß-Animation abspielen (nicht bei Schweren und Toten). */
	void KnockBack(const FVector& Direction, float Speed);
	bool IsHeavy() const { return BodyScale > 1.25f; }
	/** Tunnelgräber: gräbt er gerade (unsichtbar) oder ist er schon hinter dem Tor aufgetaucht? */
	bool IsDigging() const { return bDigging; }
	bool IsPastGate() const { return bPastGate; }
	int32 GetSummonedTotal() const { return SummonedTotal; }
	/** Nur Server. Zufällige Eigenschaften des Endlos-Laufs (Bits aus LAAffix); wirkt sofort und färbt das Modell auf allen Maschinen. */
	void ApplyAffixes(uint8 Mask);
	uint8 GetAffixes() const { return Affixes; }
	bool HasAffix(uint8 Bit) const { return (Affixes & Bit) != 0; }
	/** Letzter Zug (Magnet, Rückstoß), für Tests. */
	const FVector& GetLastPull() const { return LastPull; }
	bool IsHitReactActive() const { return HitReactAge >= 0.f; }

	/** Treffer-Pop und Todes-Schrumpfen (Architektur 7.4); Zugriffe auch für Tests. */
	bool IsHitPopActive() const { return PopAge >= 0.f; }
	FVector GetBodyVisualScale() const;
	bool IsBodyVisible() const;
	/** Nur Server: setzt das Zubehör neu (Character Builder, Vorschau). */
	void SetPropPlacements(const TArray<FLAPropPlacement>& Placements);
	/** Character Builder: Aussehen, Größe, Zubehör und Animations-Feinabstimmung eines Typs live übernehmen (ohne neu zu erzeugen). */
	void ApplyPreviewType(const class ULADuckTypeData* Type);
	/** Character Builder: Lauftempo (0..1) für die Gehanimation auf der Stelle; negativ = echtes Tempo. */
	void SetPreviewSpeed(float Speed01) { PreviewSpeed = Speed01; }
	/** Läuft der Kobold mit dem Skelett (SK_LAKobold) statt mit starren Teilen? */
	bool UsesRig() const { return bUseRig; }

	/** Aussehen aus den Typdaten (repliziert, damit auch Mitspieler die Art erkennen). */
	FLinearColor GetBodyTint() const { return BodyTint; }
	float GetBodyScale() const { return BodyScale; }

	/** Angriffsanimation am Tor: läuft als Schleife über ein Angriffsintervall, der Treffer landet am Ende. */
	void SetAttacking(bool bNewAttacking);
	bool IsAttacking() const { return bAttacking; }
	/** Sprenger: Lunte zünden (am Tor); nach FuseTime explodiert er und zerstört sich dabei. Nur Server. */
	void StartFuse();
	bool IsFusing() const { return bFusing; }
	/** Seitlicher Versatz auf dem Weg (cm, nach links positiv): jeder Kobold hat seine eigene Spur, so kommen schnelle an langsamen vorbei. */
	float GetLaneOffset() const { return LaneOffset; }
	void SetLaneOffset(float Offset) { LaneOffset = Offset; }
	bool IsRanged() const;
	float GetAttackPhase() const;

	/** Plünderanimation an der Schatztruhe (Pick-Hiebe), solange die Ente die Kammer ausräumt. */
	void SetLooting(bool bNewLooting);
	bool IsLooting() const { return bLooting; }

	/** Mitte der Kopf-Trefferzone (Kopftreffer-Prüfung und Tests). */
	FVector GetHeadWorldLocation() const;
	/** Höhe der Kopfmitte über den Füßen im Modellmaß (Standardgröße); kommt aus dem Rumpfmesh. */
	float GetHeadCenterModelHeight() const { return HeadCenterLocal.Z; }

	const ULADuckTypeData* GetTypeData() const { return TypeData; }
	ALAEnemyLane* GetLane() const { return Lane; }
	/** Nur Server. Vom Vogel getragen: Verhalten und Bewegung ruhen, Kollision aus. */
	void SetCarried(bool bInCarried);
	bool IsCarried() const { return bCarried; }
	/** Entwicklung: Zustand für das Log (Bewegungsmodus, Tempo, Verhalten laeuft/pausiert). */
	FString DebugState() const;

	// Zustand für den StateTree; die Conditions lesen nur, die Tasks schreiben

	float GetLaneProgress() const { return LaneProgress; }
	void SetLaneProgress(float Distance) { LaneProgress = Distance; }
	bool IsAtLaneEnd() const;

	/** Steht die Ente am Angriffspunkt vor dem Tor ihrer Lane, und steht das Tor noch? */
	bool IsBlockedByStructure() const;
	ALADefenseStructure* GetBlockingStructure() const;

	ALATreasureVault* GetVault() const;
	bool IsInLootZone() const;

	int32 GetStealAmount() const;
	float GetHeartDamage() const;
	float GetStructureDamagePerHit() const;
	float GetAttackInterval() const;

	/** Nur Server. Startet das Plündern; die Animation läuft über BP_OnStartLooting auf allen Maschinen. */
	void StartLooting();

	/** Nur Server. Beute nach dem Plündern, auch 0, wenn die Kammer leer war. Danach flieht die Ente. */
	void SetLoot(int32 Gold);
	bool HasLooted() const { return bHasLooted; }
	UFUNCTION(BlueprintPure, Category = "Duck") int32 GetCarriedGold() const { return CarriedGold; }

	/** Ansturm (Berserker): schneller, solange das Ziel näher als RushDistance ist. */
	void UpdateRush(const FVector& Target);
	void SetRushing(bool bNewRushing);
	bool IsRushing() const { return bRushing; }

	/** Nur Server. Die Ente hat mit der Beute den Rand erreicht: Sie verschwindet, das Gold ist verloren. */
	void Escape();
	bool HasEscaped() const { return bEscaped; }

	UFUNCTION(BlueprintPure, Category = "Duck") bool IsDying() const { return bDying; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<USphereComponent> Head;
	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<UStaticMeshComponent> HeadMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck") TObjectPtr<ULAHealthComponent> Health;

	/** Goldsack als Markierung für Beuteträger (Architektur 3.3). */
	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<UStaticMeshComponent> SackMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Duck", meta = (ClampMin = "1")) float RushSpeedMultiplier = 1.8f;

	UPROPERTY(ReplicatedUsing = OnRep_CarriedGold, BlueprintReadOnly, Category = "Duck") int32 CarriedGold = 0;

	UFUNCTION(BlueprintImplementableEvent, Category = "Duck") void BP_OnStartLooting();
	UFUNCTION(BlueprintImplementableEvent, Category = "Duck") void BP_OnCarryingChanged(int32 NewCarriedGold);

	UPROPERTY(EditDefaultsOnly, Category = "Duck") TSubclassOf<ALAGoldPile> GoldPileClass;
	UPROPERTY(EditDefaultsOnly, Category = "Duck", meta = (ClampMin = "0.1")) float CorpseLifetime = 2.f;

	UPROPERTY(ReplicatedUsing = OnRep_Dying, BlueprintReadOnly, Category = "Duck") bool bDying = false;

	UFUNCTION(BlueprintImplementableEvent, Category = "Duck") void BP_OnDied();

	UPROPERTY(ReplicatedUsing = OnRep_Look, BlueprintReadOnly, Category = "Duck") FLinearColor BodyTint = FLinearColor(1.f, 0.85f, 0.15f, 1.f);
	UPROPERTY(ReplicatedUsing = OnRep_Look, BlueprintReadOnly, Category = "Duck") float BodyScale = 1.f;
	/** Zubehör-Maske (ELAKoboldProp), repliziert, damit alle die Art am Aussehen erkennen. */
	UPROPERTY(ReplicatedUsing = OnRep_Look) int32 PropMask = 0;
	/** Eigene Platzierungen (Character Builder) als Text; leer = Standard der Maske. */
	UPROPERTY(ReplicatedUsing = OnRep_Look) FString PropData;
	/** Schrittweite, Armschwung, Hüpfen (Character Builder). */
	UPROPERTY(ReplicatedUsing = OnRep_Look) FVector AnimTweaks = FVector::OneVector;
	/** Eigenschaften (LAAffix), repliziert für Färbung und Markierung über dem Kopf. */
	UPROPERTY(ReplicatedUsing = OnRep_Look) uint8 Affixes = 0;

	/** Enten-Modell, Goldsack-Material (Editor-Befehl LABuildDucks); fehlen sie, bleibt der Platzhalter. */
	/** Geskinnter Kobold mit Skelett (Architektur 7.17); fehlt das Asset, bleiben die starren Teile. */
	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<USkeletalMeshComponent> KoboldMesh;
	UPROPERTY(EditDefaultsOnly, Category = "Duck") TSoftObjectPtr<USkeletalMesh> KoboldMeshAsset;

	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<UStaticMeshComponent> HeadPart;
	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<UStaticMeshComponent> WingLeftPart;
	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<UStaticMeshComponent> WingRightPart;
	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<UStaticMeshComponent> LegLeftPart;
	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<UStaticMeshComponent> LegRightPart;

	UPROPERTY(EditDefaultsOnly, Category = "Duck") TSoftObjectPtr<UStaticMesh> DuckMeshAsset;   // Rumpf
	UPROPERTY(EditDefaultsOnly, Category = "Duck") TSoftObjectPtr<UStaticMesh> HeadMeshAsset;
	UPROPERTY(EditDefaultsOnly, Category = "Duck") TSoftObjectPtr<UStaticMesh> WingMeshAsset;
	UPROPERTY(EditDefaultsOnly, Category = "Duck") TSoftObjectPtr<UStaticMesh> LegMeshAsset;

	UPROPERTY(ReplicatedUsing = OnRep_Attacking, BlueprintReadOnly, Category = "Duck") bool bAttacking = false;
	UPROPERTY(Replicated) bool bFusing = false;
	float FuseAge = 0.f;
	bool bDetonated = false;
	void Detonate();
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Duck") float AttackPeriod = 1.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Duck") bool bLooting = false;

	/** Statuseffekte (Bit 0 brennt, Bit 1 verlangsamt), repliziert für die Färbung auf allen Maschinen. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Duck") uint8 StatusFlags = 0;
	/** Zähler der Treffer: ändert er sich, spielen alle Maschinen die Treffer-Reaktion ab (Kopftreffer: stärker). */
	UPROPERTY(ReplicatedUsing = OnRep_HitReact) uint8 HitSerial = 0;
	UPROPERTY(Replicated) bool bLastHitHead = false;
	UPROPERTY(EditDefaultsOnly, Category = "Duck") TSoftObjectPtr<UMaterialInterface> SackMaterialAsset;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Duck") TObjectPtr<const ULADuckTypeData> TypeData;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Duck") TObjectPtr<ALAEnemyLane> Lane;

private:
	UFUNCTION() void OnRep_CarriedGold();
	UFUNCTION(NetMulticast, Unreliable) void Multicast_StartLooting();
	void UpdateSackVisuals();
	UFUNCTION() void HandleDied(ULAHealthComponent* HealthComp, AController* Killer);
	UFUNCTION() void HandleHealthChanged(ULAHealthComponent* HealthComp, float NewHealth, float Delta);
	UFUNCTION() void OnRep_Dying();
	UFUNCTION() void OnRep_Look();
	UFUNCTION() void OnRep_Attacking();
	UFUNCTION() void OnRep_HitReact();
	void StartHitReact(bool bHead);
	/** Tempo aus Typwert, Ansturm und Verlangsamung. */
	void RecomputeSpeed();
	void UpdateStatus(float DeltaSeconds);
	/** Nur Server. Heiler-Aura. */
	void UpdateTraits(float DeltaSeconds);
	/** Nur Server. Frostzauberer: friert den nächsten Turm in Reichweite ein. */
	void UpdateTowerFreeze(float DeltaSeconds);
	float FreezeCastTimer = 0.f;
	bool bCarried = false;
	UPROPERTY(ReplicatedUsing = OnRep_Knock) uint8 KnockCounter = 0;
	UFUNCTION() void OnRep_Knock() { KnockAge = 0.f; }
	float KnockAge = -1.f;
	UPROPERTY(Replicated) bool bCarriedRep = false;   // Clients: für die Gleit-Animation
	float AirTimeNow = -1.f;
	float LandAgeNow = -1.f;
	bool bWasFallingNow = false;
	float LandStillTime = 0.f;   // Server: nach der Landung kurz still
	FCollisionResponseContainer SavedResponses;   // Kapselreaktionen vor dem Tragen
	/** Nur Server. Gold für den Abschuss und Sprengung beim Tod. */
	void RewardAndExplode(AController* Killer);
	float HealTimer = 0.f;
	float AffixHealTimer = 0.f;
	/** Nur Server: Beschwörer und Tunnelgräber. */
	void UpdateSummon(float DeltaSeconds);
	void UpdateDig(float DeltaSeconds);
	void StartDig();
	void FinishDig();
	float SummonTimer = 0.f;
	int32 SummonedTotal = 0;
	float SpawnHealthMultiplier = 1.f;
	bool bDigging = false;
	bool bPastGate = false;
	float DigAge = 0.f;
	int32 DigDebugSecond = -1;
	float RegenCarry = 0.f;
	/** Farbige Kugel über dem Kopf, solange der Kobold Eigenschaften trägt. */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> AffixGem;
	void UpdateAffixGem();
	FVector LastPull = FVector::ZeroVector;
	/** Gibt der Animation des Skeletts Tempo, Angriff, Plündern und Treffer vor. */
	void UpdateRig(float DeltaSeconds);
	bool bUseRig = false;
	FString BuiltPropKey;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> PropComponents;
	void BuildProps();
	/** Farbe und Größe auf das Modell anwenden; läuft auf Server und Clients. */
	void ApplyLook();
	float PreviewSpeed = -1.f;
	/** Sekunden, die der Kobold steht, obwohl er laufen sollte (Wächter gegen Hängenbleiben). */
	float StuckTime = 0.f;
	/** Wie oft er an derselben Stelle (Fortschritt) hängen blieb: ab der zweiten Rettung geht es weiter nach vorn. */
	int32 StuckRescues = 0;
	float StuckRescueProgress = -1.f;
	void UpdateStuckWatchdog(float DeltaSeconds);
	/** Ausblenden und Kollision aus. Läuft auf Server und Clients, mehrfacher Aufruf ist harmlos. */
	void ApplyDyingVisuals();
	/** Nur Server. Lässt die Beute als GoldPile fallen. */
	void DropLoot();

	float LaneProgress = 0.f;

	/** Gelenke und Kopf-Trefferzone im Körperraum (Füße bei 0); kommen als Sockets aus dem Rumpfmesh, sonst Vorgaben. */
	FVector HeadJoint = FVector(10.f, 0.f, 90.f);
	FVector ArmJoint = FVector(-4.f, 30.f, 76.f);
	FVector LegJoint = FVector(2.f, 13.f, 34.f);
	FVector HeadCenterLocal = FVector(16.f, 0.f, 136.f);
	float HeadHitRadius = 22.f;

	/** Farbe auf Rumpf, Kopf und beide Flügel (Material-Instanzen mit Parameter "Color"). */
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> TintMaterials;
	float AttackTime = 0.f;
	float LootTime = 0.f;
	/** Grundgröße des Meshes (Platzhalter-Zylinder oder Entenmodell) ohne Typ-Faktor. */
	FVector MeshBaseScale = FVector::OneVector;
	/** Jeder Kobold startet mit eigener Schrittphase und eigenem Atemtakt, sonst marschiert eine Gruppe im Gleichschritt. */
	float WaddleTime = FMath::FRand() * 10.f;
	float AnimOffset = FMath::FRand() * 60.f;
	/** Für Anlauf- und Kurvenneigung: Tempo und Blickrichtung des letzten Bilds, geglättet. */
	float LaneOffset = 0.f;
	float PrevSpeed01 = 0.f;
	float PrevYaw = 0.f;
	float SmoothAccel = 0.f;
	float SmoothTurn = 0.f;
	uint8 DeathKindByte = 0;
	FVector BodyBaseScale = FVector::OneVector;
	FVector HeadBaseScale = FVector::OneVector;
	float PopAge = -1.f;
	/** Sekunden seit dem Tod (Skelett-Kobold fällt um, schrumpft erst danach weg); -1 = lebt. */
	float DeathAge = -1.f;
	bool bShrinkStarted = false;
	float HitReactAge = -1.f;
	float HitReactStrength = 1.f;
	bool bHitReactHead = false;
	float BurnTime = 0.f;
	float BurnDps = 0.f;
	float BurnCarry = 0.f;
	TWeakObjectPtr<AController> BurnInstigator;
	float SlowTime = 0.f;
	float BleedTime = 0.f;
	float BleedPerStack = 0.f;
	int32 BleedStacks = 0;
	int32 BleedMaxStacks = 5;
	float BleedCarry = 0.f;
	bool bBleedSpreads = false;
	TWeakObjectPtr<AController> BleedInstigator;
	float FreezeTime = 0.f;
	float StunTime = 0.f;
	float SlowFactor = 1.f;
	float StatusTintAge = 0.f;
	bool bTintedByStatus = false;
	float PopStrength = 1.f;
	float ShrinkAge = -1.f;
	bool bDyingVisualsApplied = false;
	static constexpr float HitPopDuration = 0.14f;
	static constexpr float DeathShrinkDuration = 0.3f;
	bool bHasLooted = false;
	bool bRushing = false;
	bool bEscaped = false;
};
