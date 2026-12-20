#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Enemies/LAKoboldProps.h"
#include "LADuckTypeData.generated.h"

class ALADuckBase;
class UStateTree;

/** Werte und Klasse einer Entenart. Eine neue Art braucht nur ein neues Asset (Architektur 2.4, 6.1). */
UCLASS(BlueprintType)
class LASTARROW_API ULADuckTypeData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("DuckType"), GetFName()); }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Duck") TSubclassOf<ALADuckBase> DuckClass;

	/** Verhalten der Ente; Schema "StateTree AI Component". */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Duck") TObjectPtr<UStateTree> StateTree;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1")) float MaxHealth = 100.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "50")) float WalkSpeed = 350.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0")) int32 StealAmount = 25;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0")) float StructureDamage = 10.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.1")) float AttackInterval = 1.f;

	/** Aussehen: Federfarbe und Größe des Modells (Spiel-Werte wie die Kapsel bleiben gleich). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look") FLinearColor BodyTint = FLinearColor(1.f, 0.85f, 0.15f, 1.f);
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0.3", ClampMax = "3")) float BodyScale = 1.f;

	/** Berserker: 4 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0")) float StructureDamageMultiplier = 1.f;

	/** Schaden am Herz des Schlosses, wenn der Kobold die Kammer plündert. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0")) float HeartDamage = 10.f;

	/** Zubehör, an dem man die Art erkennt (Schild, Krone, Bogen ...). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look") TArray<ELAKoboldProp> Props;
	/** Eigene Platzierung der Teile (Character Builder). Leer = Standard-Platzierungen der Props. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look") TArray<FLAPropPlacement> PropOverrides;

	/** Animations-Feinabstimmung (Character Builder): X Schrittweite, Y Armschwung, Z Hüpfen; 1 = unverändert. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look") FVector AnimTweaks = FVector::OneVector;

	/** Gold für die Schatzkammer, wenn der Kobold stirbt (Upgrades erhöhen es). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Reward", meta = (ClampMin = "0")) int32 KillGold = 3;

	// Eigenschaften der Koboldarten (Architektur 8). 0 oder aus = Standardkobold.
	/** Schild: Treffer von vorn auf den Körper richten nur diesen Anteil des Schadens an (1 = kein Schild). Kopftreffer und Durchschlag ignorieren ihn teilweise. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0", ClampMax = "1")) float ShieldFrontFactor = 1.f;
	/** Heiler: stellt alle HealInterval Sekunden HealAmount Lebenspunkte bei Kobolden im Umkreis wieder her (nicht sich selbst). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0")) float HealAmount = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0.5")) float HealInterval = 2.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0")) float HealRadius = 600.f;
	/** Sprenger: explodiert beim Tod und verletzt Tore und Mauern im Umkreis. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0")) float DeathExplosionRadius = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0")) float DeathExplosionStructureDamage = 0.f;
	/** Sprenger: Lunte in Sekunden, nachdem er am Tor angekommen ist; danach zündet er sich selbst (0 = greift normal an). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0")) float FuseTime = 0.f;
	/** Schaden an Bauwerken im Radius, wenn er am Tor zündet (Radius = DeathExplosionRadius). Beim Abschuss gilt der kleinere DeathExplosionStructureDamage. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0")) float FuseBlastDamage = 0.f;
	/** Bogenschütze: bleibt so weit vor dem Tor stehen und beschießt es von dort. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0")) float AttackStandOff = 0.f;
	/** Elite: Name im Anzeigetext und Rang (0 normal, 1 Elite, 2 Boss) für Anzeige und Belohnung. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0", ClampMax = "2")) int32 Rank = 0;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits") FText DisplayName;

	/** Frostzauberer: friert Türme in dieser Entfernung (cm) ein; 0 = kann es nicht. Alle Interval Sekunden ein Zauber, der Turm ist Duration Sekunden fast gelähmt. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0")) float TowerFreezeRange = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0.5")) float TowerFreezeInterval = 6.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0.5")) float TowerFreezeDuration = 9.f;

	/** Beschwörer: ruft alle SummonInterval Sekunden SummonCount Kobolde der Art SummonType herbei (höchstens SummonLimit insgesamt), sobald er im Feld steht. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits") TObjectPtr<ULADuckTypeData> SummonType;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0")) float SummonInterval = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "1")) int32 SummonCount = 2;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "1")) int32 SummonLimit = 6;
	/** Tunnelgräber: gräbt sich DigStartDistance (cm) vor dem geschlossenen Tor ein (unsichtbar, nicht zu treffen) und taucht nach DigTime Sekunden hinter dem Tor auf; 0 = kann es nicht. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0")) float DigStartDistance = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Traits", meta = (ClampMin = "0.5")) float DigTime = 3.f;

	/** Ab diesem Abstand zum Ziel (Tor oder Kammer) stürmt die Ente los; 0 = nie. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0")) float RushDistance = 0.f;
};
