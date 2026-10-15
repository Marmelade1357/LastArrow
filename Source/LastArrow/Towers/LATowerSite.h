#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Towers/LATowerMath.h"
#include "LATowerSite.generated.h"

class ALATower;
class UStaticMeshComponent;

/** Aktionen am Turmplatz (über den Spieler an den Server geschickt). */
UENUM()
enum class ELATowerAction : uint8
{
	Build,
	UpgradeRapid,
	UpgradePower,
	Sell,
	CycleTarget,
	UpgradeAllRapid,
	UpgradeAllPower,
	BuildCannon,
	BuildFrost,
	BuildMint,
	ToggleAir
};

/**
 * Ein Platz, auf dem ein Turm stehen kann (Architektur 8.27): zwei je Tor, vor der Burgmauer neben dem Anmarschweg. Der Platz trägt den Turm,
 * verwaltet Kauf, Verbesserung und Verkauf gegen das Gold der Schatzkammer und ist für alle Spieler sichtbar.
 */
UCLASS()
class LASTARROW_API ALATowerSite : public AActor
{
	GENERATED_BODY()

public:
	ALATowerSite();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	ALATower* GetTower() const { return Tower; }
	bool HasTower() const { return Tower != nullptr; }

	/** Nur Server. Führt eine Aktion aus und bucht das Gold; false, wenn sie nicht erlaubt oder nicht bezahlbar ist. */
	bool Perform(ELATowerAction Action);

	/** Wie viele Türme in der Welt diesen Weg noch verbessern können und was das zusammen kostet (für die Anzeige). */
	static void CountUpgradable(const UWorld* World, LATower::EPath Path, int32& OutCount, int32& OutCost);

	/** Nächster Platz zu einem Ort innerhalb von MaxDistance (Spieler, HUD), sonst null. */
	static ALATowerSite* FindNearest(const UWorld* World, const FVector& Location, float MaxDistance);

protected:
	virtual void BeginPlay() override;
	UFUNCTION() void OnRep_Tower();

	UPROPERTY(ReplicatedUsing = OnRep_Tower) TObjectPtr<ALATower> Tower;
	UPROPERTY(VisibleAnywhere, Category = "Site") TObjectPtr<UStaticMeshComponent> Marker;
};
