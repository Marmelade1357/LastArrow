#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Arrows/LAStatMath.h"
#include "Combat/LADamageTypes.h"
#include "LAArrowDefinition.generated.h"

UENUM(BlueprintType)
enum class ELARarity : uint8
{
	Common,
	Uncommon,
	Rare,
	Epic,
	Legendary
};

/** Wie die Waffe in der Hand aussieht (nur Anzeige). */
UENUM(BlueprintType)
enum class ELAWeaponStyle : uint8
{
	Bow,
	Crossbow,
	Rifle,
	Musket
};

/** Was die Waffe verschießt (Aussehen und Verhalten des Geschosses). */
UENUM(BlueprintType)
enum class ELAProjectileKind : uint8
{
	Arrow,
	Bullet,
	Cannonball,
	MusketBall
};

/**
 * Eine Pfeilart als Data Asset (Architektur 8). Ein neuer Pfeil = neues Asset, Werte eintragen, fertig.
 * Mechaniken sind Zahlen (0 = aus), die der Pfeil beim Treffer auswertet; Upgrades verändern sie über Modifikatoren.
 */
UCLASS(BlueprintType)
class LASTARROW_API ULAArrowDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("ArrowType"), GetFName()); }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arrow") FText DisplayName;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arrow", meta = (MultiLine = true)) FText Description;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arrow") ELARarity Rarity = ELARarity::Common;
	/** Farbe von Leuchtspur, Einschlag und Anzeige. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arrow") FLinearColor Color = FLinearColor(1.f, 0.95f, 0.75f);
	/** Shop-Preis in Gold. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Arrow", meta = (ClampMin = "0")) int32 ShopCost = 100;

	/** So viele Pfeile aus dem Köcher kostet ein Schuss. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1")) int32 QuiverCost = 1;
	/** Faktor auf den Direktschaden des Bogens. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0")) float DirectDamageFactor = 1.f;

	// Statuswirkung beim Treffer
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0")) float BurnDps = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0")) float BurnDuration = 0.f;
	/** Tempo-Faktor des Ziels (1 = keine Verlangsamung). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0.05", ClampMax = "1")) float SlowFactor = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0")) float SlowDuration = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0")) float ExplosionRadius = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0")) float ExplosionDamage = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect") ELAElement Element = ELAElement::None;

	// Mechaniken (0 = aus). Zahlen sind Basiswerte; Upgrades des Runs wirken darauf (LAStats).
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) int32 PierceCount = 0;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float PierceDamageFalloff = 0.85f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) int32 RicochetCount = 0;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float RicochetRadius = 900.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float RicochetDamageFalloff = 0.8f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) int32 SplitCount = 0;
	/** Wie oft sich Split-Pfeile selbst wieder teilen dürfen (1 = nur der Hauptpfeil teilt sich). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) int32 SplitGenerations = 1;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float SplitDamageFactor = 0.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float SplitConeDeg = 70.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) int32 ChainJumps = 0;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float ChainDamage = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float ChainRange = 700.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0", ClampMax = "1")) float StunChance = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float StunDuration = 0.8f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float BleedDps = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float BleedDuration = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics") bool bBleedSpreads = false;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0", ClampMax = "1")) float FreezeChance = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float FreezeDuration = 1.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float ExplosionKnockback = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float ExplosionBurnDps = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float MagnetRadius = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float MagnetStrength = 900.f;
	/** Mehrfachschuss: zusätzliche Pfeile pro Schuss und Fächerbreite (Triple Shot = +2, 12 Grad). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) int32 ExtraProjectiles = 0;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mechanics", meta = (ClampMin = "0")) float ExtraProjectileSpreadDeg = 12.f;

	// Waffe (Waffenhändler): der Pfeil-Slot ist zugleich der Waffen-Slot; die Werte hier machen aus der Pfeilart eine eigene Waffe
	/** Aussehen in der Hand (Bogen oder Armbrust). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") ELAWeaponStyle ViewStyle = ELAWeaponStyle::Bow;
	/** Geschoss: Pfeil, Kugel (Gewehr) oder Kanonenkugel. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") ELAProjectileKind ProjectileKind = ELAProjectileKind::Arrow;
	/** Dauerfeuer: solange der Abzug gehalten wird, schießt die Waffe im Takt der Schussfolge (ohne Spannen). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") bool bAutomatic = false;
	/** Magazin: Anzahl Schuss bis zum Nachladen (0 = kein Magazin, es zählt der Köcher). Das Magazin ersetzt dann den Köcher. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0")) int32 MagazineSize = 0;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0")) float ReloadTime = 2.f;
	/** Feste Geschossgeschwindigkeit (0 = wie beim Bogen aus der Spannung). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0")) float FixedProjectileSpeed = 0.f;
	/** Zufällige Streuung in Grad (Kegel um die Zielrichtung). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0")) float SpreadDeg = 0.f;
	/** Wie weit ein getroffener Kobold zurückgeschleudert wird (cm/s Anfangsgeschwindigkeit, 0 = gar nicht). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0")) float HitKnockback = 0.f;
	/** Faktor auf die Zeit zwischen zwei Schüssen (Armbrust: lange Nachladezeit). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0.1")) float FireIntervalFactor = 1.f;
	/** Faktor auf die Spannzeit bis zum vollen Schuss. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0.05")) float ChargeTimeFactor = 1.f;
	/** Höchste Ausbaustufe beim Waffenhändler (Stufe 0 = gekauft). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0")) int32 MaxWeaponLevel = 3;
	/** Preis der ersten Ausbaustufe; jede weitere kostet mal UpgradeCostGrowth mehr. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0")) int32 UpgradeBaseCost = 90;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1")) float UpgradeCostGrowth = 1.6f;
	/** Wirkung jeder Ausbaustufe (wird so oft verrechnet, wie die Stufe hoch ist). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") TArray<FLAStatModifier> LevelModifiers;
	/** Kurzer Text zu jeder Ausbaustufe, z. B. "+15 % Schaden". */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") FText LevelText;

	/** Preis der Ausbaustufe Level + 1 (Level = aktuelle Stufe). */
	int32 GetUpgradeCost(int32 Level) const { return FMath::RoundToInt(float(UpgradeBaseCost) * FMath::Pow(UpgradeCostGrowth, float(FMath::Max(0, Level)))); }

	/** Optik: Einschlag-Effekt (LAFx::EKind: 0 Funken, 1 Feuer, 2 Eis, 3 Explosion, 4 Staub). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0", ClampMax = "4")) uint8 ImpactFx = 0;

	/** Eigene Werte dieses Pfeils (z. B. +20 % Schaden, +1 Abpraller, mehr Schaden gegen Gefrorene). Upgrades des Runs kommen dazu. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effect") TArray<FLAStatModifier> Modifiers;

	/** Trägt Wirkung und Modifikatoren dieser Pfeilart in den Payload ein (Basiswerte stehen schon darin). */
	void ApplyTo(FLAArrowPayload& Payload, const TArray<FLAStatModifier>& RunModifiers) const;

	/** Verrechnet Modifikatoren mit den Werten im Payload (auch für Pfeile ohne Definition). */
	static void ResolveModifiers(FLAArrowPayload& Payload, const TArray<FLAStatModifier>& All);
};
