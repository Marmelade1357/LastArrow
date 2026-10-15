#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "LAWeaponCatalog.generated.h"

class ULAArrowDefinition;

/** Sortiment des Waffenhändlers: Waffen sind Pfeil-Definitionen (ein Slot = eine Waffe). Die Reihenfolge ist die Reihenfolge im Fenster. */
UCLASS(BlueprintType)
class LASTARROW_API ULAWeaponCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("WeaponCatalog"), GetFName()); }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons") TArray<TObjectPtr<ULAArrowDefinition>> Weapons;

	/** Lädt das Sortiment (nullptr, wenn der Editor-Befehl LABuildArrows noch nicht gelaufen ist). */
	static const ULAWeaponCatalog* Get();
};
