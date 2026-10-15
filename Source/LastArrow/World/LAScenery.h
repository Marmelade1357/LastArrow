#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAScenery.generated.h"

class ALAEnemyLane;
class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;

/** Eine Art von Szenerie (Baum, Pilz, Fels, Kristall), die zufällig im Gebiet verteilt wird. */
USTRUCT(BlueprintType)
struct FLASceneryKind
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Scenery") TSoftObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "0")) int32 Count = 100;
	UPROPERTY(EditAnywhere, Category = "Scenery") float MinScale = 0.8f;
	UPROPERTY(EditAnywhere, Category = "Scenery") float MaxScale = 1.4f;
	/** Bäume und Felsen halten Pfeile auf und sperren den Weg; Pilze und Kristalle sind reine Optik. */
	UPROPERTY(EditAnywhere, Category = "Scenery") bool bCollision = true;
	UPROPERTY(EditAnywhere, Category = "Scenery") bool bCastShadow = true;
	/** Schwebehöhe über dem Boden (Glühwürmchen). */
	UPROPERTY(EditAnywhere, Category = "Scenery") float HeightMin = 0.f;
	UPROPERTY(EditAnywhere, Category = "Scenery") float HeightMax = 0.f;
	/** Statt des ganzen Gebiets nur dieses Rechteck bepflanzen (dichter Wald, Lichtungen drumherum). */
	UPROPERTY(EditAnywhere, Category = "Scenery") bool bLimitToArea = false;
	UPROPERTY(EditAnywhere, Category = "Scenery") FVector2D LimitMin = FVector2D::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Scenery") FVector2D LimitMax = FVector2D::ZeroVector;
};

/** Rechteck, in dem keine Szenerie steht (Burg, Fluss). */
USTRUCT(BlueprintType)
struct FLASceneryZone
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Scenery") FVector2D Min = FVector2D::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Scenery") FVector2D Max = FVector2D::ZeroVector;
};

/**
 * Der verwunschene Wald: verteilt Bäume, Pilze, Felsen und Kristalle als Instanzen (ein Actor statt hunderter).
 * Die Plätze sind deterministisch (Seed). Um die Lanes bleibt eine Schneise frei, Burg und Fluss bleiben leer.
 */
UCLASS()
class LASTARROW_API ALAScenery : public AActor
{
	GENERATED_BODY()

public:
	ALAScenery();

	virtual void OnConstruction(const FTransform& Transform) override;
	/** Im Spiel (PIE) bleiben die Instanzen aus dem Editor nicht erhalten, sie werden hier neu gesetzt. */
	virtual void BeginPlay() override;

	/** Anzahl aller gesetzten Instanzen (für Tests und Diagnose). */
	int32 GetNumInstances() const;

protected:
	UPROPERTY(EditAnywhere, Category = "Scenery") FVector2D AreaMin = FVector2D(-19000.0, -13000.0);
	UPROPERTY(EditAnywhere, Category = "Scenery") FVector2D AreaMax = FVector2D(10000.0, 13000.0);
	/** Steilere Hänge als diese Neigung (Höhe pro Einheit) bleiben frei. */
	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "0")) float MaxSlope = 0.55f;
	UPROPERTY(EditAnywhere, Category = "Scenery") int32 Seed = 7;
	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "0")) float LaneClearance = 450.f;
	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "0")) float ZoneMargin = 150.f;

	UPROPERTY(EditAnywhere, Category = "Scenery") TArray<FLASceneryKind> Kinds;
	UPROPERTY(EditAnywhere, Category = "Scenery") TArray<FLASceneryZone> KeepOut;
	UPROPERTY(EditAnywhere, Category = "Scenery") TArray<TObjectPtr<ALAEnemyLane>> Lanes;

private:
	void Rebuild();

	UPROPERTY(Transient) TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Instances;
};
