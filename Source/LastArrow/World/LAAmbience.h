#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAAmbience.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMeshComponent;

/**
 * Belebtes Gelände (Architektur 8.13): Blumenwiesen in Farbinseln, Pilzringe und ein paar Vögel, die über dem Wald kreisen.
 * Alles entsteht lokal aus festen Zufallszahlen (gleich auf allen Rechnern), nur Optik, ohne Kollision und ohne Einfluss auf Wege.
 */
UCLASS()
class LASTARROW_API ALAAmbience : public AActor
{
	GENERATED_BODY()

public:
	ALAAmbience();
	virtual void Tick(float DeltaSeconds) override;

	/** Ist die Stelle frei (Weg, Fluss, Burgen, Spielfeldrand)? Reine Funktion, für Tests. */
	static bool IsFreeSpot(double X, double Y);
	/** Zaun der Spielfeldgrenze neu setzen (Stufe = Ausbaustufe der Burg). */
	void RebuildFence(int32 Stage);

protected:
	virtual void BeginPlay() override;

private:
	struct FBird
	{
		TObjectPtr<UStaticMeshComponent> Body;
		TObjectPtr<UStaticMeshComponent> WingLeft;
		TObjectPtr<UStaticMeshComponent> WingRight;
		TObjectPtr<USceneComponent> RootLeft;    // Schulter links (Ursprung des linken Flügels)
		TObjectPtr<USceneComponent> RootRight;   // Schulter rechts, gespiegelt: dieselbe Bewegung wie links ergibt eine echte Spiegelung
		TObjectPtr<UStaticMeshComponent> TipLeft;
		TObjectPtr<UStaticMeshComponent> TipRight;
		FVector2D Center = FVector2D::ZeroVector;
		float Radius = 800.f;
		float Height = 1000.f;
		float Speed = 0.3f;
		float Phase = 0.f;
	};

	void SpawnFlowers();
	void SpawnMushroomRings();
	void SpawnBirds();
	void SpawnTuftsAndBushes();
	/** Holzzaun an den beiden Längsseiten des Spielfelds (|y| = PlayMaxAbsY): zeigt, wo die Spielfigur nicht weiter darf. */
	void SpawnBorderFence(int32 Stage = 0);

	UPROPERTY(Transient) TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Instanced;
	TArray<FBird> Birds;
	UPROPERTY(Transient) TObjectPtr<UHierarchicalInstancedStaticMeshComponent> FenceComponent;
	float Age = 0.f;
};
