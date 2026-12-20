#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Run/LARunTypes.h"
#include "Run/LARunMath.h"
#include "LARunDirector.generated.h"

class ALAEnemyLane;
class ALATreasureVault;
class ULALoadoutComponent;
class ALAGoldMine;

/**
 * Führt den Run (Architektur 8): Vorbereitung, Wellen, Elite, Boss, Belohnung, Shop, bis das Gebiet geschafft ist.
 * Nur auf dem Server aktiv; der Zustand wird über ALAGameState an alle gespiegelt. Der Plan kommt aus ULARunPlan (Data Asset),
 * Karten für Belohnung und Shop aus ULALootPool.
 */
UCLASS()
class LASTARROW_API ALARunDirector : public AActor
{
	GENERATED_BODY()

public:
	ALARunDirector();

	virtual void Tick(float DeltaSeconds) override;

	/** Plan und Karten-Pool setzen und starten (Tests und Spiel). Ohne Aufruf lädt BeginPlay die Standard-Assets. */
	/** bEndless: nach dem Boss wächst die Burg und der Plan beginnt größer von vorn (nur im echten Spiel; Tests laufen wie bisher bis zum Ende). */
	void StartRun(ULARunPlan* InPlan, ULALootPool* InPool, bool bEndless = false);
	/** Nur Server. Burg auf die Stufe ausbauen: Tore und Wege der neuen Stufe entstehen, die Wege werden neu geordnet. */
	void ExpandCastle(int32 NewStage);
	int32 GetStage() const { return Stage; }
	int32 GetChapter() const { return Chapter; }
	/** Hauptmenü: "Spiel starten" gedrückt (Server). Startet den Run, falls er noch wartet. */
	void StartFromMenu(ELAArea Area = ELAArea::Forest);

	/** Nur Server. Spieler wählt eine Karte (Belohnung: gratis, Shop: kostet Gold). ReplaceSlot nur nötig, wenn alle Pfeil-Slots voll sind. */
	bool ChooseOffer(AActor* Buyer, int32 OfferIndex, int32 ReplaceSlot = INDEX_NONE);
	/** Nur Server. Händler im Burghof: kaufen, Sortiment erneuern (kostet Gold) und verkaufen, jederzeit während des Runs. */
	bool ShopBuy(AActor* Buyer, int32 Index, int32 ReplaceSlot = INDEX_NONE);
	bool ShopReroll();
	/** Reste des früheren Händlers mit Bogenverbesserungen (außer Betrieb, siehe RollShop). */
	bool ShopBuyDisabled(AActor* Buyer, int32 Index, int32 ReplaceSlot = -1);
	bool ShopRerollDisabled();
	bool ShopSellDisabled(AActor* Seller, bool bArrow, int32 Index);
	/** Index = Pfeil-Slot (bArrow) oder Nummer in der Upgrade-Liste. */
	bool ShopSell(AActor* Seller, bool bArrow, int32 Index);
	/** Nur Server. Waffenhändler am Stand: Waffe aus dem Sortiment kaufen (ReplaceSlot: welche Waffe ersetzt wird, wenn alle Plätze belegt sind), ausbauen, verkaufen. */
	bool WeaponBuy(AActor* Buyer, int32 CatalogIndex, int32 ReplaceSlot = INDEX_NONE);
	bool WeaponUpgrade(AActor* Buyer, int32 Slot);
	/** Nur Server. Goldsenken im Turmkommando: Kind 0 Herz heilen, 1 Herz ausbauen, 2 Tore verstärken. */
	bool BuyCastleUpgrade(uint8 Kind);
	/** Lebenspunkte eines Tores heute: Grundwert aus der Balancing-Tabelle mal die Torstufe. */
	float GetGateMaxHealth() const;
	void ApplyGateLevel();
	bool WeaponSell(AActor* Seller, int32 Slot);
	/** Verkaufspreis einer Waffe: die Hälfte von dem, was sie samt Ausbau gekostet hat. */
	int32 GetWeaponSellPrice(const class ULAArrowDefinition* Weapon, int32 Level) const;
	/** Verkaufspreis eines Pfeils oder Upgrades (Anzeige und Verkauf nutzen dieselbe Zahl). */
	int32 GetSellPrice(const UObject* Item) const;
	/** Nur Server. Routenwahl vor einer normalen Welle (nur in der Vorbereitung, einmal). */
	bool ChooseRoute(bool bHard);
	/** Nur Server. Würfelt eine Belohnungskarte neu (pro Karte einmal, kostenlos). */
	bool RerollOffer(int32 Index);
	/** Nimmt Angebote aus Laden und Kartenwahl, die nach einem Kauf nicht mehr gelten (voll ausgebaut, Pfeil schon da). */
	void PruneOffers(AActor* Buyer);
	TWeakObjectPtr<ULALoadoutComponent> LastBuyerLoadout;
	/** Nur Server. Verlässt den Shop. */
	void ContinueFromShop();
	/** Nur Server. Überspringt Vorbereitung oder Belohnung (Werkzeug, Tests). */
	void SkipPhase();
	/**
	 * Entwicklung: springt zum Anfang von Kapitel Nr (1 = erstes). Nach vorn werden die Kapitel samt Burgausbau angelegt,
	 * zurück springt der Plan nur auf den Anfang des Kapitels (die Burg bleibt so groß wie sie ist). Alle Kobolde verschwinden.
	 */
	bool JumpToChapter(int32 ChapterNumber, int32 AbsoluteStep = INDEX_NONE);
	/** Nur Server. Schreibt Kapitel, Schritt, Gold, Herz, Bogen und Türme in den Speicherplatz (Pausenmenü). */
	bool SaveRun(const ULALoadoutComponent* Loadout, FString& OutSummary) const;
	/** Nur Server. Setzt einen gespeicherten Run fort: Gebiet starten, zum Schritt springen, Bogen und Türme wiederherstellen. */
	bool ResumeRun(const class ULARunSave* Save, ULALoadoutComponent* Loadout);
	/** Entwicklung: beendet den laufenden Schritt (Welle: alle Kobolde weg, sonst die Phase überspringen). */
	void DevSkipStep();
	int32 GetChapterNumber() const { return Chapter + 1; }

	/** Tests: Loadout vorgeben, wenn es keinen Spieler-Controller gibt. */
	void SetLoadoutOverride(ULALoadoutComponent* InLoadout);
	int32 GetNumMines() const { return Mines.Num(); }
	ELARunPhase GetPhase() const { return Phase; }
	int32 GetStepIndex() const { return StepIndex; }
	int32 GetWaveNumber() const { return WaveNumber; }
	const ULARunPlan* GetPlan() const { return Plan; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Run") TSoftObjectPtr<ULARunPlan> PlanAsset;
	UPROPERTY(EditDefaultsOnly, Category = "Run") TSoftObjectPtr<ULALootPool> PoolAsset;
	/** Zentrale Balancing-Tabelle; fehlt sie, gelten die Standardwerte unten. */
	UPROPERTY(EditDefaultsOnly, Category = "Run") TSoftObjectPtr<ULABalanceData> BalanceAsset;
	/** Gold, das beim Einkaufen mindestens im Beutel bleibt (0 = alles ausgeben erlaubt; das Herz ist das Leben). */
	UPROPERTY(EditDefaultsOnly, Category = "Run", meta = (ClampMin = "0")) int32 ShopReserve = 0;

	/** Bauplätze der Goldminen, relativ zur Schatzkammer. */
	UPROPERTY(EditDefaultsOnly, Category = "Run|Mines") TArray<FVector> MineSites;
	/** Nach so vielen Angeboten ohne seltene Karte ist die nächste garantiert. */
	UPROPERTY(EditDefaultsOnly, Category = "Run", meta = (ClampMin = "1")) int32 PityAfter = 3;
	/** Wie viele zuletzt gezeigte Karten bei der nächsten Auswahl wenn möglich fehlen. */
	UPROPERTY(EditDefaultsOnly, Category = "Run", meta = (ClampMin = "0")) int32 RecentMemory = 6;

private:
	void AdvanceStep();
	/** Der Plan ist zu Ende: im endlosen Run ein neues Kapitel anhängen und die Burg ausbauen. */
	bool TryAppendChapter();
	void CollectLanes();
	/** Nur Server: Turmplätze für die Seiten (zwei je Tor). */
	void SpawnTowerSites(int32 FromSide, int32 ToSide);
	void BeginStep();
	void BeginWave(const FLARunStep& Step);
	void BeginOffers(const FLARunStep& Step);
	void CompleteStep();
	void TickWave(float DeltaSeconds);
	void PublishState();
	/** Maximum des Herzens und Goldminen an die Upgrades des Spielers anpassen. */
	void SyncHeartAndMines();
	/** Nur Entwicklung (-LABot): wählt Karten, kauft im Shop und schreibt Messwerte ins Log. */
	void BotDecide(float DeltaSeconds);
	float BotScore(const UObject* Item, const ULALoadoutComponent& Loadout) const;
	void LogBalance(const TCHAR* What) const;
	double StepStartTime = 0.0;
	float BotWait = 0.f;
	void RollOffers(const FLARunStep& Step);
	/** Würfelt Count Karten nach den Regeln aus Seltenheit, Pity und Gedächtnis; bPriced = mit Shop-Preisen. */
	TArray<FLAOffer> BuildOffers(int32 Count, bool bPriced, bool bBoost = false, const TArray<const UObject*>* Exclude = nullptr);
	/** Gruppen einer normalen Welle nach der Routenwahl: Anzahl und Zusatzgegner. */
	TArray<FLAWaveGroup> BuildRouteGroups(const FLARunStep& Step, bool bApplies, bool bHard) const;
	FString DescribeRoute(const FLARunStep& Step, bool bHard) const;
	void PublishRoute();
	/** Sekunden, die das Schild des Feindes in einer Elite- oder Bosswelle noch offen steht. */
	float ShieldOpenLeft = 0.f;
	static constexpr float ShieldOpenSeconds = 25.f;
	void SetShieldOpen(bool bOpen);
	bool bRoutePending = false;
	bool bRouteApplies = false;   // diese Welle hatte eine Routenwahl
	bool bRouteHard = false;
	bool bLastWaveHard = false;
	bool bRewardBoost = false;
	float WaveHealthFactor = 1.f;
	float EasyHealth = 0.85f;
	float EasyCount = 0.8f;
	float HardHealth = 1.4f;
	float HardCount = 1.3f;
	float HardGold = 1.5f;
	float HardDepthBoost = 0.35f;
	void RollShop();
	/** Prüft und wendet eine Karte an (Pfeil in Slot, Upgrade, Herz-Heilung); bezahlt bei Cost > 0. */
	bool TryAcquire(AActor* Buyer, const FLAOffer& Offer, int32 ReplaceSlot);
	int32 ShopRerolls = 0;
	int32 ShopOfferCount = 5;
	int32 ShopRerollBase = 40;
	int32 ShopRerollStep = 20;
	float ShopSellRatio = 0.5f;
	ULALoadoutComponent* FindLoadout(AActor* Buyer) const;
	bool CanUseWeaponMerchant(AActor* Who) const;
	UFUNCTION() void HandleVaultEmptied();

	UPROPERTY(Transient) TObjectPtr<ULARunPlan> Plan;
	UPROPERTY(Transient) TObjectPtr<ULARunPlan> BasePlan;   // Plan ohne die angehängten Kapitel
	bool bEndless = false;
	/** Gebiet, in dem der Lauf begann, und die Pläne der Gebiete (nur im echten Spiel gefüllt): nach jedem Boss wechselt das Gebiet. */
	ELAArea StartArea = ELAArea::Forest;
	float GateBaseHealth = 0.f;   // Grundwert ohne Verstärkung (aus der Balancing-Tabelle oder dem ersten Tor)
	UPROPERTY(Transient) TMap<ELAArea, TObjectPtr<ULARunPlan>> AreaPlans;
	/** Erster Schritt jedes Kapitels im Plan (Index = Kapitel, 0 = erstes). */
	TArray<int32> ChapterFirst;
	/** Setzt Gebiet und Optik für das Kapitel (0 = erstes). */
	void ApplyChapterArea(int32 ChapterIndex);
	int32 Stage = 0;
	int32 Chapter = 0;
	UPROPERTY(Transient) TObjectPtr<ULALootPool> Pool;
	UPROPERTY(Transient) TObjectPtr<ULABalanceData> BalanceData;
	LARun::FBalance Balance;
	UPROPERTY(Transient) TArray<TObjectPtr<ALAEnemyLane>> Lanes;
	UPROPERTY(Transient) TObjectPtr<ALATreasureVault> Vault;
	UPROPERTY(Transient) TArray<TObjectPtr<ALAGoldMine>> Mines;
	TWeakObjectPtr<ULALoadoutComponent> LoadoutOverride;

	ELARunPhase Phase = ELARunPhase::Prep;
	int32 StepIndex = -1;
	int32 WaveNumber = 0;
	double PhaseEndTime = 0.0;
	bool bStarted = false;

	// Welle
	/** Gruppen der laufenden Welle: die des Plans plus eingesetzte eigene Kobolde (Character Builder). */
	UPROPERTY(Transient) TArray<FLAWaveGroup> WaveGroups;
	bool bAwaitingMenu = false;
	TArray<LARun::FSpawnEvent> Schedule;
	int32 NextEvent = 0;
	float Clock = 0.f;

	// Karten
	FRandomStream Rng;
	FRandomStream AffixRng;   // würfelt die Eigenschaften der Kobolde
	TArray<int32> RecentKeys;
	int32 RollsSinceRare = 0;
	float QuickWait = 0.f;
	float NavWaited = 0.f;
	bool bNavRebuilt = false;
};
