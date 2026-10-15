#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "Combat/LADamageTypes.h"
#include "LABowTypes.generated.h"

/** Fertig berechnete Bogenwerte. Werden einmal pro Run aus den Upgrades gebaut (Schritt 5), nicht pro Schuss. */
USTRUCT(BlueprintType)
struct FLABowStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float FireInterval = 0.35f;        // Nachladen nach jedem Schuss
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float ChargeTime = 0.7f;           // bis voll gespannt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float BaseDamage = 25.f;           // Schnellschuss
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float FullChargeDamageMul = 2.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float FullChargeBonus = 1.2f;      // "Volltreffer"
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float MinSpeed = 3000.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float MaxSpeed = 6500.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float MinGravity = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float MaxGravity = 0.6f;           // gespannt = flacher und weiter, aber der Pfeil fällt immer sichtbar
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") int32 ArrowCount = 1;              // Multishot
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float SpreadAngleDeg = 0.f;        // Fächerbreite aus der Hüfte
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float AdsSpreadScale = 0.4f;       // beim Zielen wird der Fächer enger
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") int32 Ricochets = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float RicochetRadius = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float BurnDps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float BurnDuration = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") int32 ChainJumps = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bow") float ChainDamage = 0.f;

	// Köcher (Architektur 7.16): Pfeile werden verbraucht, füllen sich nach und kommen bei Abschüssen zurück
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quiver") float MaxArrows = 24.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quiver") float ArrowRegenPerSecond = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Quiver") float KillRefund = 1.f;
};

/** Ein Schuss, so wie er vom Client an den Server und vom Server an alle geht. */
USTRUCT()
struct FLAShot
{
	GENERATED_BODY()

	UPROPERTY() FVector_NetQuantize10 Muzzle = FVector::ZeroVector;
	UPROPERTY() FVector_NetQuantizeNormal AimDir = FVector::ForwardVector;
	UPROPERTY() FVector_NetQuantizeNormal Up = FVector::UpVector;
	UPROPERTY() float Charge = 0.f;
	UPROPERTY() bool bAiming = false;
	/** Pfeilart (LABowFeel::EArrowKind) */
	UPROPERTY() uint8 Kind = 0;
};
