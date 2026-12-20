#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/SaveGame.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LAStatMath.h"
#include "LAMetaTypes.generated.h"

/** Dauerhaftes Upgrade (Architektur 8): bleibt nach dem Run erhalten und wird mit Scherben gekauft. */
UCLASS(BlueprintType)
class LASTARROW_API ULAMetaUpgradeDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("MetaUpgrade"), GetFName()); }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meta") FText DisplayName;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meta", meta = (MultiLine = true)) FText Description;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meta", meta = (ClampMin = "1")) int32 MaxLevel = 5;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meta", meta = (ClampMin = "0")) int32 BaseCost = 30;
	/** Jede Stufe kostet so viel mal mehr als die vorige. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meta", meta = (ClampMin = "1")) float CostGrowth = 1.5f;
	/** Wirkung pro Stufe; bei mehreren Stufen wird sie entsprechend oft verrechnet. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meta") TArray<FLAStatModifier> ModifiersPerLevel;
	/** Schaltet diesen Pfeil frei (für Pfeile, die nicht von Anfang an im Pool sind). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Meta") TObjectPtr<ULAArrowDefinition> UnlocksArrow;
};

/** Alle dauerhaften Upgrades des Spiels. */
UCLASS(BlueprintType)
class LASTARROW_API ULAMetaCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("MetaCatalog"), GetFName()); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meta") TArray<TObjectPtr<ULAMetaUpgradeDefinition>> Upgrades;
};

/** Gespeicherter Fortschritt zwischen den Runs. */
UCLASS()
class LASTARROW_API ULAMetaSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 Shards = 0;
	UPROPERTY() TMap<FName, int32> Levels;
	UPROPERTY() int32 Runs = 0;
	UPROPERTY() int32 Wins = 0;
	UPROPERTY() int32 BestStep = 0;
	/** Beste Läufe im Endlos-Modus: erreichtes Kapitel (1 = erstes), Wellen und Abschüsse. */
	UPROPERTY() int32 BestChapter = 0;
	UPROPERTY() int32 BestWaves = 0;
	UPROPERTY() int32 BestKills = 0;
	/** Name des Pfeil-Assets, mit dem jeder neue Run zusätzlich startet (leer = nur der Basis-Pfeil). */
	UPROPERTY() FName StartArrow;
};
