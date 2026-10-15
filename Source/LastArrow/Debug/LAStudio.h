#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAStudio.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/**
 * Bildstudio (nur Entwicklung, Startparameter -LAStudio): fotografiert nacheinander alle Bauteile des Spiels (Türme, Kobolde, Bogen, Vögel, Burgteile,
 * Pflanzen ...) vor einem gleichmäßig hellen Hintergrund aus fünf Blickrichtungen (vorn, rechts, hinten, links und schräg von oben). Die Bilder
 * dienen als Vorlage für Bild-zu-3D-Werkzeuge (z. B. Tripo). Ausgabe: Export/TripoRefs/<Gruppe>/<Name>/<Ansicht>.png.
 * -LAStudioOnly=<Teil des Namens> beschränkt auf passende Einträge (z. B. Frost3 oder Kobold).
 */
UCLASS()
class LASTARROW_API ALAStudio : public AActor
{
	GENERATED_BODY()

public:
	ALAStudio();
	virtual void Tick(float DeltaSeconds) override;
	static bool IsActive() { return bActive; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	struct FEntry
	{
		FString Group;
		FString Name;
		TFunction<void(ALAStudio&)> Spawn;
	};
	TArray<FEntry> Entries;
	int32 EntryIndex = -1;
	int32 ViewIndex = -1;
	int32 WaitFrames = 0;
	bool bShotTaken = false;
	float Radius = 100.f;
	FVector ObjectCenter = FVector::ZeroVector;

	UPROPERTY(Transient) TObjectPtr<USceneComponent> Pivot;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Backdrop;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Fill;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> Spawned;

	void BuildEntryList();
	void BeginEntry();
	void EndEntry();
	void PlaceView(int32 View);
	void Shoot(int32 View);
	void AddMesh(const TCHAR* Group, const FString& Name, const TArray<FString>& MeshNames, const FString& Folder);
	AActor* SpawnMesh(const FString& Folder, const FString& MeshName, const FVector& Offset = FVector::ZeroVector, float Scale = 1.f);

	static bool bActive;
};
