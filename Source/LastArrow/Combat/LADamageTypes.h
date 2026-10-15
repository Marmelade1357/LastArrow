#pragma once

#include "CoreMinimal.h"
#include "Arrows/LAStatMath.h"
#include "LADamageTypes.generated.h"

class AController;
class ULABowComponent;

UENUM(BlueprintType)
enum class ELAElement : uint8
{
	None,
	Fire,
	Lightning
};

/** Alles, was ein Pfeil beim Treffer anrichtet. Wird beim Abschuss aus den Bogenwerten gebaut. */
USTRUCT(BlueprintType)
struct FLAArrowPayload
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float Damage = 25.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float GravityScale = 0.3f;   // aus der Spannung
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") ELAElement Element = ELAElement::None;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float BurnDps = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float BurnDuration = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") int32 ChainJumps = 0;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float ChainDamage = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float ChainRadius = 700.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") int32 RicochetsLeft = 0;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float RicochetRadius = 900.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float RicochetDamageFalloff = 0.75f;
	/** Pfeilart (LABowFeel::EArrowKind: 0 normal, 1 Feuer, 2 Eis, 3 Sprengpfeil) und ihre Wirkung beim Treffer. */
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") uint8 ArrowKind = 0;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float SlowFactor = 1.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float SlowDuration = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float ExplosionRadius = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float ExplosionDamage = 0.f;
	/** Faktor auf den Direktschaden beim Treffer (Eis 0.8, Spreng 0.6). */
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float DirectDamageFactor = 1.f;

	// Mechaniken aus der Pfeil-Definition und den Run-Upgrades (Architektur 8)
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float CritChance = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float CritMultiplier = 2.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float RangeMultiplier = 1.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") int32 PierceLeft = 0;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float PierceDamageFalloff = 0.85f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") int32 SplitCount = 0;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") int32 SplitGenerations = 0;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float SplitDamageFactor = 0.5f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float SplitConeDeg = 70.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float StunChance = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float StunDuration = 0.8f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float BleedDps = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float BleedDuration = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") bool bBleedSpreads = false;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float FreezeChance = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float FreezeDuration = 1.5f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float ExplosionKnockback = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float ExplosionBurnDps = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float MagnetRadius = 0.f;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float MagnetStrength = 900.f;
	/** Legendär: Kobolde, die durch eine Explosion sterben, lösen dort eine weitere aus (höchstens 3 Stufen). */
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") bool bChainReaction = false;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") int32 ChainReactionDepth = 0;
	/** Bedingte Schadens-Modifikatoren (gegen Gefrorene, Brennende, Blutende ...), erst beim Treffer verrechnet. */
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") TArray<FLAStatModifier> ConditionalDamage;
	/** Optik aus der Pfeil-Definition (sonst aus der Pfeilart). Fx: LAFx::EKind. */
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") bool bHasDefinition = false;
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") FLinearColor Color = FLinearColor(1.f, 0.95f, 0.75f);
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") uint8 FxKind = 0;
	/** Geschossart: 0 Pfeil, 1 Kugel, 2 Kanonenkugel (ELAProjectileKind). */
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") uint8 ProjectileKind = 0;
	/** Rückstoß beim Treffer (cm/s), z. B. Muskete. */
	UPROPERTY(BlueprintReadWrite, Category = "Arrow") float HitKnockback = 0.f;

	TWeakObjectPtr<AController> InstigatorController;
	TWeakObjectPtr<ULABowComponent> SourceBow;   // für Hitmarker beim Schützen
};

/** Ergebnis eines Treffers, für Hitmarker und Statistiken. */
USTRUCT(BlueprintType)
struct FLAHitInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Hit") float Damage = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Hit") bool bWeakSpot = false;
	UPROPERTY(BlueprintReadOnly, Category = "Hit") bool bKilled = false;
	UPROPERTY(BlueprintReadOnly, Category = "Hit") bool bCrit = false;
	/** Wo der Pfeil getroffen hat (Schadenszahlen am Treffer). */
	UPROPERTY(BlueprintReadOnly, Category = "Hit") FVector HitLocation = FVector::ZeroVector;
};
