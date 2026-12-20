#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Arrows/LAStatMath.h"
#include "LAMetaSubsystem.generated.h"

class ULAArrowDefinition;
class ULAMetaCatalog;
class ULAMetaSave;
class ULAMetaUpgradeDefinition;

/**
 * Dauerhafter Fortschritt des Spielers (Architektur 8): Scherben, gekaufte Meta-Upgrades, freigeschaltete Pfeile.
 * Lebt in der GameInstance, speichert in den Slot "DDMeta". Jeder Spieler hat sein eigenes Profil.
 */
UCLASS()
class LASTARROW_API ULAMetaSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Test und Spiel: Profil ohne Speicherstand (frisch) oder aus dem Slot. */
	void ResetProfile(bool bSave = false);

	int32 GetShards() const;
	int32 GetLevel(const ULAMetaUpgradeDefinition* Upgrade) const;
	int32 GetNextCost(const ULAMetaUpgradeDefinition* Upgrade) const;
	bool CanBuy(const ULAMetaUpgradeDefinition* Upgrade) const;
	/** Kauft die nächste Stufe und speichert. */
	bool Purchase(const ULAMetaUpgradeDefinition* Upgrade);

	/** Pfeile aus dem Pool sind nur wählbar, wenn kein Meta-Upgrade sie sperrt oder das Upgrade gekauft ist. */
	bool IsArrowUnlocked(const ULAArrowDefinition* Arrow) const;

	/** Freigeschaltete Pfeile, mit denen man einen Run beginnen kann, und die gewählte Wahl (nullptr = nur Basis-Pfeil). */
	TArray<ULAArrowDefinition*> GetUnlockedStartArrows() const;
	ULAArrowDefinition* GetStartArrow() const;
	void SetStartArrow(const ULAArrowDefinition* Arrow);

	/** Modifikatoren aller gekauften Stufen. */
	void GatherModifiers(TArray<FLAStatModifier>& Out) const;
	float ResolveStat(ELAStat Stat, float Base) const;

	/** Rechnet einen beendeten Run ab (genau einmal pro Run aufrufen), gibt die verdienten Scherben zurück. */
	int32 AwardRun(int32 StepsCompleted, int32 Kills, bool bWon);

	/** Merkt sich den Lauf als Bestleistung, wenn er weiter kam als alle davor (genau einmal pro Run aufrufen). Gibt zurück, ob es ein neuer Rekord ist. */
	bool RecordRun(int32 Chapter, int32 Waves, int32 Kills);

	const ULAMetaCatalog* GetCatalog() const { return Catalog; }
	void SetCatalog(ULAMetaCatalog* InCatalog) { Catalog = InCatalog; }
	const ULAMetaSave* GetSave() const { return Save; }

private:
	void Persist() const;

	UPROPERTY(Transient) TObjectPtr<ULAMetaSave> Save;
	UPROPERTY(Transient) TObjectPtr<ULAMetaCatalog> Catalog;
	bool bPersistence = true;
};
