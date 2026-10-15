#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LAStatMath.h"
#include "LAUpgradeDefinition.generated.h"

UENUM(BlueprintType)
enum class ELAUpgradeScope : uint8
{
	Bow,      // wirkt auf alle Pfeile und den Bogen (Schaden, Angriffstempo, Krit ...)
	Arrow,    // wirkt nur auf TargetArrow (+1 Abpraller, +25 % Explosionsradius ...)
	Global    // Spieler und Wirtschaft (Gold, Leben, Lauftempo, Beute)
};

/**
 * Ein Upgrade des Runs (Architektur 8) als Data Asset. Die Wirkung steht in Modifikatoren (LAStats) und optional in einem
 * Flag für neue Mechaniken (Legendary), das die Spiellogik abfragt, z. B. "ChainReaction".
 */
UCLASS(BlueprintType)
class LASTARROW_API ULAUpgradeDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("Upgrade"), GetFName()); }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Upgrade") FText DisplayName;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Upgrade", meta = (MultiLine = true)) FText Description;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Upgrade") ELARarity Rarity = ELARarity::Common;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Upgrade") ELAUpgradeScope Scope = ELAUpgradeScope::Bow;
	/** Nur bei Scope Arrow: für welchen Pfeil. Leer = für alle Pfeile. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Upgrade") TObjectPtr<ULAArrowDefinition> TargetArrow;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Upgrade", meta = (ClampMin = "0")) int32 ShopCost = 100;
	/** Wie oft das Upgrade im Run gewählt werden darf. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Upgrade", meta = (ClampMin = "1")) int32 MaxStacks = 5;
	/** Gewicht beim Ziehen aus dem Pool (zusätzlich zur Seltenheit). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Upgrade", meta = (ClampMin = "0")) float Weight = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Upgrade") TArray<FLAStatModifier> Modifiers;
	/** Größer als 0: Sofort-Effekt. Heilt das Herz des Schlosses um so viel, wird nicht im Run gespeichert und ist beliebig oft kaufbar. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Upgrade", meta = (ClampMin = "0")) float HealHeart = 0.f;
	/** Schaltet eine Mechanik frei, die die Spiellogik per HasFlag abfragt (z. B. Legendary "Kettenreaktion"). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Upgrade") FName GrantsFlag;
};
