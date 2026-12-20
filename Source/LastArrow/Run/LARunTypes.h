#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Arrows/LAArrowDefinition.h"
#include "LARunTypes.generated.h"

class ULADuckTypeData;
class ULAUpgradeDefinition;

/** Wo der Run gerade steht (für alle Spieler repliziert, Anzeige und Ablauf). */
UENUM(BlueprintType)
enum class ELARunPhase : uint8
{
	Prep,           // Vorbereitung vor einem Schritt (Countdown)
	Wave,           // Kobolde greifen an (auch Elite und Boss)
	Reward,         // Belohnung: eine Karte aus mehreren wählen
	Shop,           // Shop: mit Gold kaufen
	AreaComplete,   // Gebiet geschafft
	Failed          // Schatzkammer leer
};

UENUM(BlueprintType)
enum class ELARunStepType : uint8
{
	Wave,
	Elite,
	Boss,
	Reward,
	Shop
};

/** Eine Gruppe gleicher Kobolde in einem Schritt. */
USTRUCT(BlueprintType)
struct FLAWaveGroup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave") TObjectPtr<ULADuckTypeData> Type;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = "1")) int32 Count = 5;
	/** Sekunden nach Wellenbeginn, bis die Gruppe losgeht. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = "0")) float StartDelay = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave", meta = (ClampMin = "0.1")) float Interval = 1.5f;
	/** Weg: -1 = reihum auf alle Wege verteilt, sonst Nummer des Wegs (0 = Mitte, 1 = Süd, 2 = Nord, je nach Level). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave") int32 Lane = -1;
	/** Vögel tragen diese Kobolde über das Feld und setzen sie direkt vor deinem Tor ab. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave") bool bAirborne = false;
};

/** Gebiet eines Runs: eigene Optik (Gelände, Wasser, Bäume, Licht), eigene Kobold-Arten und eigener Wellenplan. */
UENUM(BlueprintType)
enum class ELAArea : uint8
{
	Forest,   // Verzauberter Wald
	Swamp,    // Nebelsumpf
	Frost,    // Frostland (nur im Endlos-Lauf nach dem zweiten Boss)
	Ember,    // Aschland
	Count UMETA(Hidden)
};

namespace LAArea
{
	/** So viele Gebiete bietet das Menü zum Start an; Frostland und Aschland kommen erst im Endlos-Lauf. */
	constexpr int32 MenuCount = 2;

	inline const TCHAR* Name(ELAArea Area)
	{
		switch (Area)
		{
		case ELAArea::Swamp: return TEXT("Nebelsumpf");
		case ELAArea::Frost: return TEXT("Frostland");
		case ELAArea::Ember: return TEXT("Aschland");
		default: return TEXT("Verzauberter Wald");
		}
	}
	inline const TCHAR* Description(ELAArea Area)
	{
		switch (Area)
		{
		case ELAArea::Swamp: return TEXT("Dichter Nebel, dunkles Wasser, tote Bäume. Giftige Sumpfkobolde, Froschreiter und der Moorkönig.");
		case ELAArea::Frost: return TEXT("Schnee, Eis und kahle Tannen. Die Kobolde sind abgehärtet.");
		case ELAArea::Ember: return TEXT("Asche, Glut und schwarzer Fels. Hier brennt der Boden.");
		default: return TEXT("Sonnige Wiesen, Fluss und Wald. Die ersten Kobolde greifen an.");
		}
	}
	/** Pfad des Wellenplans des Gebiets (Data Asset, erzeugt von LABuildRun). */
	inline const TCHAR* PlanPath(ELAArea Area)
	{
		switch (Area)
		{
		case ELAArea::Swamp: return TEXT("/Game/LastArrow/Data/Runs/DA_Run_Swamp.DA_Run_Swamp");
		case ELAArea::Frost: return TEXT("/Game/LastArrow/Data/Runs/DA_Run_Frost.DA_Run_Frost");
		case ELAArea::Ember: return TEXT("/Game/LastArrow/Data/Runs/DA_Run_Ember.DA_Run_Ember");
		default: return TEXT("/Game/LastArrow/Data/Runs/DA_Run_Forest.DA_Run_Forest");
		}
	}
	inline ELAArea FromIndex(int32 Index)
	{
		return Index >= 0 && Index < int32(ELAArea::Count) ? ELAArea(Index) : ELAArea::Forest;
	}
	/** Gebiet im Kapitel Chapter (0 = erstes), wenn der Lauf in StartArea begann: nach jedem Boss das nächste Gebiet der Reihe. */
	inline ELAArea InChapter(ELAArea StartArea, int32 Chapter)
	{
		return ELAArea((int32(StartArea) + FMath::Max(Chapter, 0)) % int32(ELAArea::Count));
	}
}

/** Wetter einer Welle (Wellen-Modifikator): Optik plus kleiner Goldbonus für die erschwerte Sicht. */
UENUM(BlueprintType)
enum class ELAWeather : uint8
{
	Clear,
	Fog,
	Rain,
	Dusk,
	Count UMETA(Hidden)
};

/** Ein Schritt des Runs: Welle, Elite, Boss, Belohnung oder Shop (Architektur 8). */
USTRUCT(BlueprintType)
struct FLARunStep
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Step") ELARunStepType Type = ELARunStepType::Wave;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Step") FText Title;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Step") TArray<FLAWaveGroup> Groups;
	/** Lebenspunkte der Kobolde dieses Schritts (Schwierigkeit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Step", meta = (ClampMin = "0.1")) float HealthMultiplier = 1.f;
	/** Gold für die Schatzkammer, wenn der Schritt geschafft ist. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Step", meta = (ClampMin = "0")) int32 BonusGold = 0;
	/** Zahl der Karten bei Belohnung und Shop. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Step", meta = (ClampMin = "1", ClampMax = "6")) int32 OfferCount = 3;
	/** Wetter und Tageszeit dieser Welle. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Step") ELAWeather Weather = ELAWeather::Clear;
	/** Zusätzliche Gegner auf der schweren Route (nur normale Wellen). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Step") TArray<FLAWaveGroup> HardGroups;
	/** Kapitel des Endlos-Laufs, zu dem der Schritt gehört (0 = erstes): bestimmt die zufälligen Eigenschaften der Kobolde. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Step") int32 Chapter = 0;
	/** Vorbereitungszeit vor dem Schritt in Sekunden. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Step", meta = (ClampMin = "0")) float PrepTime = 6.f;
};

/** Der ganze Ablauf eines Gebiets als Data Asset: Wellen, Belohnungen, Shops, Elite, Boss. */
UCLASS(BlueprintType)
class LASTARROW_API ULARunPlan : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("RunPlan"), GetFName()); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Run") FText AreaName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Run") TArray<FLARunStep> Steps;
	/** So viele Kobolde dürfen gleichzeitig leben; die Wellenuhr hält an, bis wieder Platz ist. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Run", meta = (ClampMin = "1")) int32 MaxAlive = 24;
};

/** Alles, was Belohnung und Shop anbieten können: Pfeile und Upgrades. */
UCLASS(BlueprintType)
class LASTARROW_API ULALootPool : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("LootPool"), GetFName()); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot") TArray<TObjectPtr<ULAArrowDefinition>> Arrows;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot") TArray<TObjectPtr<ULAUpgradeDefinition>> Upgrades;
};

/** Zentrale Balancing-Tabelle des Runs (Architektur 8): alle wichtigen Stellschrauben an einem Ort. */
UCLASS(BlueprintType)
class LASTARROW_API ULABalanceData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("Balance"), GetFName()); }

	/** Gewichte der Seltenheiten beim Kartenzug: Common, Uncommon, Rare, Epic, Legendary. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cards") TArray<float> RarityWeights = { 60.f, 26.f, 10.f, 3.5f, 0.5f };
	/** Preisaufschlag je Seltenheit gegenüber dem Basispreis im Upgrade. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop") TArray<float> RarityPriceMultipliers = { 1.f, 1.15f, 1.4f, 1.8f, 2.5f };
	/** Seltene Karten werden bis zu (1 + Wert)-mal wahrscheinlicher, je weiter der Run ist. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cards", meta = (ClampMin = "0")) float DepthRareBoost = 2.f;
	/** Nach so vielen Angeboten ohne seltene Karte ist die nächste garantiert. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cards", meta = (ClampMin = "1")) int32 PityAfter = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cards", meta = (ClampMin = "0")) int32 RecentMemory = 6;
	/** Gold, das beim Einkaufen mindestens in der Schatzkammer bleibt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0")) int32 ShopReserve = 0;
	/** Globale Faktoren: Gold pro Abschuss, Schritt-Boni, Lebenspunkte der Kobolde. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = "0")) float KillGoldScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = "0")) float StepBonusScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty", meta = (ClampMin = "0.1")) float EnemyHealthScale = 1.f;
	/** Start des Runs: Gold im Beutel, Lebenspunkte des Herzens, Lebenspunkte der Tore, Heilung des Herzens nach jedem Kampfschritt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Start", meta = (ClampMin = "0")) int32 StartGold = 260;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Start", meta = (ClampMin = "1")) float StartHeart = 150.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Start", meta = (ClampMin = "1")) float GateHealth = 2500.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Start", meta = (ClampMin = "0")) float HeartRegenPerFightStep = 10.f;
	/** Goldmine: Gold pro Auszahlung und Sekunden zwischen den Auszahlungen (je Mine). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = "1")) int32 MineGold = 5;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = "0.5")) float MineInterval = 6.f;

	// Routenwahl vor normalen Wellen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Route", meta = (ClampMin = "0.1")) float EasyHealthScale = 0.85f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Route", meta = (ClampMin = "0.1")) float EasyCountScale = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Route", meta = (ClampMin = "0.1")) float HardHealthScale = 1.4f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Route", meta = (ClampMin = "0.1")) float HardCountScale = 1.3f;
	/** Bonusgold der Welle auf der schweren Route (Faktor). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Route", meta = (ClampMin = "1")) float HardGoldScale = 1.5f;
	/** Wie viel seltener die Belohnungskarten nach einer schweren Welle fallen (Aufschlag auf die Tiefe 0..1; mindestens eine seltene Karte ist sicher). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Route", meta = (ClampMin = "0", ClampMax = "1")) float HardRewardDepthBoost = 0.35f;

	// Händler (Gebäude im Burghof)
	/** Wie viele Waren der Händler anbietet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "1", ClampMax = "8")) int32 ShopOfferCount = 5;
	/** Preis für das Erneuern des Sortiments; jedes weitere Erneuern vor der nächsten Welle kostet RerollPriceStep mehr. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0")) int32 ShopRerollBase = 40;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0")) int32 ShopRerollStep = 20;
	/** Anteil des Kaufpreises, den der Händler beim Verkauf zahlt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shop", meta = (ClampMin = "0", ClampMax = "1")) float ShopSellRatio = 0.5f;
};

/** Eine Karte in Belohnung oder Shop. */
USTRUCT(BlueprintType)
struct FLAOffer
{
	GENERATED_BODY()

	/** ULAArrowDefinition oder ULAUpgradeDefinition. */
	UPROPERTY(BlueprintReadOnly, Category = "Offer") TObjectPtr<UObject> Item;
	UPROPERTY(BlueprintReadOnly, Category = "Offer") int32 Cost = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Offer") ELARarity Rarity = ELARarity::Common;
	UPROPERTY(BlueprintReadOnly, Category = "Offer") bool bSold = false;
	/** Diese Karte wurde schon einmal neu gewürfelt (pro Karte nur einmal). */
	UPROPERTY(BlueprintReadOnly, Category = "Offer") bool bRerolled = false;
};
