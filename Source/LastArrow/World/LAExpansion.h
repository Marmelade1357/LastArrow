#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAExpansion.generated.h"

class UStaticMeshComponent;

/**
 * Optik der wachsenden Burg (Architektur 8.26), läuft auf jedem Rechner: liest die Ausbaustufe aus dem GameState und tauscht dann die
 * Burg gegen die ausgebaute Fassung (mehr Tore, Türme und Mauern), legt die Wege der neuen Stufe auf das Gelände und rückt den Zaun der
 * Spielfeldgrenze nach außen. Tore und Wege (die Spielobjekte) legt der RunDirector auf dem Server an.
 */
UCLASS()
class LASTARROW_API ALAExpansion : public AActor
{
	GENERATED_BODY()

public:
	ALAExpansion();
	virtual void Tick(float DeltaSeconds) override;

	/** Stufe, deren Optik gerade steht. */
	int32 GetAppliedStage() const { return Applied; }

private:
	void ApplyStage(int32 Stage);

	int32 Applied = 0;
	float PollTime = 0.f;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Roads;
};
