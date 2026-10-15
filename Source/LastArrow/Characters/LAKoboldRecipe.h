#pragma once

#include "CoreMinimal.h"
#include "Enemies/LAKoboldProps.h"
#include "LAKoboldRecipe.generated.h"

/**
 * Ein selbst gebauter Kobold (Character Builder, Architektur 8.4): Werte, Fähigkeiten, Aussehen, Zubehör mit Platzierung,
 * Animations-Feinabstimmung und Einsatz in den Wellen. Wird als JSON unter Saved/LACharacters gespeichert.
 */
USTRUCT(BlueprintType)
struct FLAKoboldRecipe
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kobold") FString Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kobold") FString DisplayName = TEXT("Neuer Kobold");
	/** Vorlage für Klasse und Verhalten (Standard, Tank, Speed ...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kobold") FString Template = TEXT("Standard");

	// Werte
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats") float BodyScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats") float MaxHealth = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats") float WalkSpeed = 350.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats") float StructureDamage = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats") float AttackInterval = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats") float HeartDamage = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats") int32 StealAmount = 25;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats") int32 KillGold = 3;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats") float RushDistance = 0.f;

	// Fähigkeiten
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Abilities") float ShieldFrontFactor = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Abilities") float HealAmount = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Abilities") float HealRadius = 600.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Abilities") float StandOff = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Abilities") float DeathExplosionRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Abilities") float DeathExplosionStructureDamage = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Abilities") float FuseTime = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Abilities") float FuseBlastDamage = 0.f;

	// Aussehen
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look") FLinearColor BodyTint = FLinearColor(0.14f, 0.2f, 0.03f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look") TArray<FLAPropPlacement> Props;

	// Animation (1 = unverändert)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") float StrideScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") float ArmSwingScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") float BobScale = 1.f;

	// Einsatz in den Wellen
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Run") bool bUseInRuns = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Run") int32 FromStep = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Run") int32 PerWave = 2;
};
