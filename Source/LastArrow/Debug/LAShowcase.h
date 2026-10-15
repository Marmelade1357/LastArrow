#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Characters/LAKoboldRecipe.h"
#include "LAShowcase.generated.h"

class ALADuckBase;
class ULADuckTypeData;

/**
 * Kobold-Schaufenster (nur Entwicklung, Startparameter -LAShowcase=<Art|All>): ein Kobold steht auf einer freien Fläche und führt
 * der Reihe nach alle Animationen vor (Stehen, Schleichen, Rennen, Angriff, Plündern, Treffer am Körper und am Kopf, Frost,
 * Feuer, Tod), während die Kamera ihn aus der Nähe umkreist. Die Anzeige nennt Art und Phase. Dient dazu, Aussehen und Bewegung zu prüfen.
 */
UCLASS()
class LASTARROW_API ALAShowcase : public AActor
{
	GENERATED_BODY()

public:
	ALAShowcase();

	virtual void Tick(float DeltaSeconds) override;

	enum class EPhase : uint8 { Idle, Walk, Run, Attack, Loot, HitBody, HitHead, Frost, Fire, Death, Count };
	static const TCHAR* PhaseName(EPhase Phase);

	/**
	 * Character-Builder-Modus (Architektur 8.4): die Bühne zeigt genau einen Kobold aus einem Rezept, die Phase wird von Hand
	 * gewählt, die Kamera ist einstellbar. Vor dem Spawn setzen: SpawnActorDeferred, bBuilder = true, FinishSpawning.
	 */
	bool bBuilder = false;
	/** Zeigt den Kobold des Rezepts; Zubehör, Farbe, Größe und Werte werden live übernommen, bei neuer Vorlage entsteht er neu. */
	void SetBuilderRecipe(const FLAKoboldRecipe& Recipe);
	void SetPhase(EPhase NewPhase) { EnterPhase(NewPhase); }
	EPhase GetPhase() const { return Phase; }

	bool bAutoRotate = true;
	float OrbitAngle = 35.f;
	float CameraZoom = 1.25f;     // Abstand, 1 = Standard
	float CameraHeight = 0.f;    // Blickhöhe zusätzlich in cm
	float StageShift = 0.25f;    // Kobold nach rechts aus der Mitte schieben (Platz für das Menü links)

	/** Läuft das Schaufenster gerade? (HUD zeigt dann nur die Beschriftung.) */
	static bool IsActive() { return bActive; }
	static const FString& GetLabel() { return Label; }
	static bool IsBuilderActive() { return bBuilderActive; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void SpawnSubject();
	void EnterPhase(EPhase Phase);
	void UpdateCamera(float DeltaSeconds);
	FVector GroundAt(const FVector& XY) const;

	UPROPERTY(Transient) TObjectPtr<ALADuckBase> Subject;
	UPROPERTY(Transient) TArray<TObjectPtr<ULADuckTypeData>> Types;

	FVector Stage = FVector::ZeroVector;
	int32 TypeIndex = 0;
	EPhase Phase = EPhase::Idle;
	float PhaseTime = 0.f;
	float HitTimer = 0.f;
	int32 OnlyPhase = -1;   // -LAShowcaseOnly=<Phase>: nur diese Phase wiederholen

	// Zustand des Spielers vor dem Builder, um ihn danach wiederherzustellen
	FVector SavedPawnLocation = FVector::ZeroVector;
	FRotator SavedControlRotation = FRotator::ZeroRotator;
	bool bSavedPawnHidden = false;
	float SavedGravity = 1.f;
	bool bSaved = false;
	UPROPERTY(Transient) TObjectPtr<ULADuckTypeData> BuilderType;
	FString BuilderTemplate;

	static bool bActive;
	static FString Label;
	static bool bBuilderActive;
};
