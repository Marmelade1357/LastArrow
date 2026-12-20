#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Run/LARunTypes.h"
#include "LAAreaDressing.generated.h"

class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/** Austausch-Tabellen eines Gebiets (Namen von Meshes und Materialien unter /Game/LastArrow/Art/World), reine Daten für Tests. */
namespace LAAreaTheme
{
	/** Ersatz-Mesh für ein Mesh des Waldes (leer: bleibt). */
	FString MeshFor(ELAArea Area, const FString& MeshName);
	/** Ersatz-Material für ein Material des Waldes (leer: bleibt). */
	FString MaterialFor(ELAArea Area, const FString& MaterialName);
}

/**
 * Kleidet die Karte für das gewählte Gebiet um (Architektur 8.20): tauscht Meshes und Materialien nach der Tabelle in LAAreaTheme
 * (Gelände, Wasser, Bäume, Wiese, Koboldburg). Wartet, bis das Gebiet im GameState steht (Menüauswahl), und wirkt auf jedem
 * Rechner lokal. Die Wege, Tore und das Gelände-Gitter bleiben gleich, nur die Optik ändert sich.
 */
UCLASS()
class LASTARROW_API ALAAreaDressing : public AActor
{
	GENERATED_BODY()

public:
	ALAAreaDressing();
	virtual void Tick(float DeltaSeconds) override;
	/** Die Gebietsoptik noch einmal auf alle Bauteile legen (nach dem Ausbau der Burg kommen neue Meshes dazu). */
	void Refresh() { Apply(Applied); }

private:
	void Apply(ELAArea Area);
	UStaticMesh* LoadMesh(const FString& Name);
	UMaterialInterface* LoadMaterial(const FString& Name);

	/** Mesh und Materialien eines Bauteils, bevor das erste Gebiet darüberlag. */
	struct FOriginal
	{
		TWeakObjectPtr<UStaticMesh> Mesh;
		TArray<TWeakObjectPtr<UMaterialInterface>> Materials;
	};
	TMap<TWeakObjectPtr<UStaticMeshComponent>, FOriginal> Originals;

	ELAArea Applied = ELAArea::Forest;
	int32 SeenStage = 0;
	float ReapplyIn = 0.f;
	float PollTime = 0.f;
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UStaticMesh>> Meshes;
	UPROPERTY(Transient) TMap<FString, TObjectPtr<UMaterialInterface>> Materials;
};
