#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Arrows/LAStatMath.h"
#include "LALoadoutComponent.generated.h"

class ULAArrowDefinition;
class ULAUpgradeDefinition;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FLAOnLoadoutChanged);

USTRUCT(BlueprintType)
struct FLAOwnedUpgrade
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Upgrade") TObjectPtr<ULAUpgradeDefinition> Definition;
	UPROPERTY(BlueprintReadOnly, Category = "Upgrade") int32 Stacks = 1;
};

/** Reine Regeln für die Pfeil-Slots, ohne Spielwelt testbar. */
namespace LALoadout
{
	/** Erster freier Slot oder INDEX_NONE. */
	inline int32 FirstFreeSlot(const TArray<bool>& Occupied)
	{
		return Occupied.Find(false);
	}

	/** Nächster belegter Slot ab Current in Richtung Direction (±1); bleibt bei Current, wenn es keinen anderen gibt. */
	inline int32 NextOccupied(const TArray<bool>& Occupied, int32 Current, int32 Direction)
	{
		const int32 Count = Occupied.Num();
		for (int32 Step = 1; Step <= Count; ++Step)
		{
			const int32 Index = ((Current + Direction * Step) % Count + Count) % Count;
			if (Occupied[Index])
			{
				return Index;
			}
		}
		return Current;
	}
}

/**
 * Pfeil-Slots und Upgrades des laufenden Runs (Architektur 8). Der Server verändert, alle sehen es (repliziert).
 * Der Bogen liest daraus Pfeilart und Modifikatoren. Der Spieler hat nie mehr als MaxSlots Pfeile und muss entscheiden, was er behält.
 */
UCLASS(ClassGroup = (LastArrow), meta = (BlueprintSpawnableComponent))
class LASTARROW_API ULALoadoutComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxSlots = 3;

	ULALoadoutComponent();

	/** Nur Server. Legt den Pfeil in den ersten freien Slot; gibt den Slot zurück oder INDEX_NONE, wenn alle belegt sind. */
	int32 GiveArrow(ULAArrowDefinition* Arrow);
	/** Nur Server. Ersetzt den Pfeil in einem Slot (der alte ist weg). */
	bool SetSlot(int32 Slot, ULAArrowDefinition* Arrow);
	/** Nur Server. Leert einen Slot (Verkauf); der letzte Pfeil bleibt, false dann. */
	bool ClearSlot(int32 Slot);
	/** Nur Server. Senkt die Stufe des Upgrades um eins (Verkauf); bei Stufe 0 verschwindet es. */
	bool RemoveUpgradeStack(const ULAUpgradeDefinition* Upgrade);
	/** Nur Server. Erhöht die Stufe des Upgrades; false, wenn das Maximum erreicht ist. */
	bool AddUpgrade(ULAUpgradeDefinition* Upgrade);
	/** Nur Server. Dauerhafte Boni aus der Meta-Progression, gelten den ganzen Run. */
	void SetMetaModifiers(const TArray<FLAStatModifier>& Mods);

	/** Ausbaustufe der Waffe im Slot (0 = wie gekauft). */
	int32 GetLevel(int32 Slot) const { return SlotLevels.IsValidIndex(Slot) ? int32(SlotLevels[Slot]) : 0; }
	/** Nur Server. Setzt die Ausbaustufe der Waffe im Slot. */
	bool SetLevel(int32 Slot, int32 Level);

	/** Nur Server. Neuer Run: Basis-Pfeil in Slot 0, alles andere weg. */
	void ResetRun();

	const ULAArrowDefinition* GetSlot(int32 Slot) const { return Slots.IsValidIndex(Slot) ? Slots[Slot].Get() : nullptr; }
	UFUNCTION(BlueprintPure, Category = "Loadout") int32 GetSlotCount() const { return MaxSlots; }
	int32 FindSlot(const ULAArrowDefinition* Arrow) const;
	bool HasFreeSlot() const { return FirstFree() != INDEX_NONE; }
	int32 FirstFree() const;
	TArray<bool> GetOccupied() const;

	const TArray<FLAOwnedUpgrade>& GetUpgrades() const { return Upgrades; }
	const TArray<FLAStatModifier>& GetMetaModifiers() const { return MetaModifiers; }
	int32 GetStacks(const ULAUpgradeDefinition* Upgrade) const;
	bool HasFlag(FName Flag) const;
	/** Summe der Stufen aller Upgrades mit diesem Flag (z. B. Anzahl der Goldminen). */
	int32 GetStacksForFlag(FName Flag) const;

	/** Modifikatoren für einen Pfeil: Bogen- und globale Upgrades plus die, die auf genau diesen Pfeil zielen. ForArrow = nullptr: nur Bogen-weite. */
	void GatherModifiers(const ULAArrowDefinition* ForArrow, TArray<FLAStatModifier>& Out) const;
	/** Globaler Wert (Gold pro Kill, Lauftempo ...) mit allen Upgrades verrechnet. */
	float ResolveGlobal(ELAStat Stat, float Base) const;

	UPROPERTY(BlueprintAssignable, Category = "Loadout") FLAOnLoadoutChanged OnChanged;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Pfeil, mit dem jeder Run beginnt. */
	UPROPERTY(EditDefaultsOnly, Category = "Loadout") TSoftObjectPtr<ULAArrowDefinition> StartArrow;

	UPROPERTY(ReplicatedUsing = OnRep_Loadout) TArray<TObjectPtr<ULAArrowDefinition>> Slots;
	UPROPERTY(ReplicatedUsing = OnRep_Loadout) TArray<uint8> SlotLevels;
	UPROPERTY(ReplicatedUsing = OnRep_Loadout) TArray<FLAOwnedUpgrade> Upgrades;
	UPROPERTY(ReplicatedUsing = OnRep_Loadout) TArray<FLAStatModifier> MetaModifiers;

private:
	UFUNCTION() void OnRep_Loadout();
	void Changed();
};
