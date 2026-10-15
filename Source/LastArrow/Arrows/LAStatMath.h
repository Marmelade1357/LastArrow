#pragma once

#include "CoreMinimal.h"
#include "LAStatMath.generated.h"

/** Werte, die Upgrades verändern können. Neue Werte hier anhängen; Pfeile und Bogen lesen sie über LAStats::Resolve. */
UENUM(BlueprintType)
enum class ELAStat : uint8
{
	Damage,
	AttackSpeed,
	CritChance,
	CritMultiplier,
	ProjectileSpeed,
	ProjectileCount,
	Range,
	PierceCount,
	RicochetCount,
	RicochetDamage,
	SplitCount,
	ExplosionRadius,
	ExplosionDamage,
	StatusDuration,
	DotDamage,
	ChainJumps,
	ChainRange,
	// Globale Werte (Spieler und Wirtschaft)
	GoldFromKills,
	ChestGold,
	MaxHealth,
	HealPower,
	MoveSpeed,
	LootChance,
	StartGold,
	GoldPerWave,   // Goldmine: Gold nach jedem geschafften Kampfschritt
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ELAStatOp : uint8
{
	Add,        // + Wert (zuerst)
	Increase,   // + Wert Prozent, alle Increase-Werte werden addiert (0.1 = +10 %)
	More        // × (1 + Wert), jeder einzeln, multipliziert sich (zuletzt)
};

/** Statusbits am Ziel für Bedingungen ("mehr Schaden gegen Gefrorene"). Gleiche Bits wie Kobold-StatusFlags. */
UENUM(BlueprintType, meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class ELATargetStatus : uint8
{
	None = 0,
	Burning = 1 << 0,
	Slowed = 1 << 1,
	Frozen = 1 << 2,
	Bleeding = 1 << 3,
};
ENUM_CLASS_FLAGS(ELATargetStatus)

USTRUCT(BlueprintType)
struct FLAStatModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modifier") ELAStat Stat = ELAStat::Damage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modifier") ELAStatOp Op = ELAStatOp::Increase;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modifier") float Value = 0.f;
	/** Gilt nur, wenn das Ziel ALLE diese Status trägt (0 = immer). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modifier", meta = (Bitmask, BitmaskEnum = "/Script/LastArrow.ELATargetStatus")) int32 RequiredStatus = 0;
};

/** Reine Rechenregeln, ohne Spielwelt testbar. */
namespace LAStats
{
	/** (Basis + Σ Add) × (1 + Σ Increase) × Π (1 + More). Modifikatoren mit nicht erfülltem Status zählen nicht. */
	inline float Resolve(float Base, const TArray<FLAStatModifier>& Mods, ELAStat Stat, int32 TargetStatus = 0)
	{
		float Add = 0.f;
		float Increase = 0.f;
		float More = 1.f;
		for (const FLAStatModifier& Mod : Mods)
		{
			if (Mod.Stat != Stat || (Mod.RequiredStatus & TargetStatus) != Mod.RequiredStatus)
			{
				continue;
			}
			switch (Mod.Op)
			{
			case ELAStatOp::Add: Add += Mod.Value; break;
			case ELAStatOp::Increase: Increase += Mod.Value; break;
			case ELAStatOp::More: More *= (1.f + Mod.Value); break;
			}
		}
		return (Base + Add) * FMath::Max(0.f, 1.f + Increase) * More;
	}

	/** Ganzzahl-Werte (Anzahl Abpraller usw.): gerundet, nie unter 0. */
	inline int32 ResolveCount(float Base, const TArray<FLAStatModifier>& Mods, ELAStat Stat, int32 TargetStatus = 0)
	{
		return FMath::Max(0, FMath::RoundToInt(Resolve(Base, Mods, Stat, TargetStatus)));
	}
}
