#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "LARunSave.generated.h"

/** Ein gebauter Turm im Speicherstand: Platz (Weltposition), Art, Stufen und Zielwahl. */
USTRUCT()
struct FLASavedTower
{
	GENERATED_BODY()

	UPROPERTY() FVector2D Site = FVector2D::ZeroVector;
	UPROPERTY() uint8 Kind = 0;
	UPROPERTY() uint8 Rapid = 0;
	UPROPERTY() uint8 Power = 0;
	UPROPERTY() uint8 Target = 0;
};

/** Gespeicherter Run (ein Platz): wird im Pausenmenü geschrieben und im Hauptmenü fortgesetzt. Beim Laden beginnt der gespeicherte Schritt von vorn. */
UCLASS()
class LASTARROW_API ULARunSave : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* SlotName = TEXT("DDRun");

	UPROPERTY() int32 Area = 0;
	UPROPERTY() int32 Chapter = 1;       // Kapitelnummer (1 = erstes)
	UPROPERTY() int32 Step = 0;          // absoluter Schritt im (angehängten) Plan
	UPROPERTY() int32 Wave = 0;
	UPROPERTY() int32 Gold = 0;
	UPROPERTY() float Heart = 0.f;
	UPROPERTY() TArray<FString> Arrows;                // je Slot der Pfad des Pfeil-Assets, leer = frei
	UPROPERTY() TArray<FString> Upgrades;              // Pfad des Upgrade-Assets
	UPROPERTY() TArray<int32> UpgradeStacks;           // Stufe je Upgrade, gleiche Reihenfolge
	UPROPERTY() TArray<FLASavedTower> Towers;
	UPROPERTY() FDateTime SavedAt;

	static bool Exists();
	static ULARunSave* LoadSaved();
	bool Write();
	static void Delete();
};
