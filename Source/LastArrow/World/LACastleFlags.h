#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/StaticMeshComponent.h"
#include "LACastleFlags.generated.h"

/**
 * Wehende Fahnen auf den Türmen der Menschenburg (Architektur 8.8). Das Tuch ist ein eigenes Gitter-Mesh (SM_LAFlag, Material
 * mit Windwelle im Vertex-Shader), kostet also keine CPU-Zeit. Die Aufbauplätze entsprechen den Fahnenstangen in SM_LACastle.
 */
UCLASS()
class LASTARROW_API ALACastleFlags : public AActor
{
	GENERATED_BODY()

public:
	ALACastleFlags();

	/** Mittelpunkte der Tücher (Stangenseite bei y = 0 des Tuchs) für die Burgstufe: sie wandern mit den Ecktürmen und begehbaren Türmen. */
	static TArray<FVector> FlagLocations(int32 Stage = 0);

	/** Fahnen für eine Burgstufe neu aufstellen (die alten werden entfernt). */
	void Rebuild(int32 Stage);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Cloths;
	/** Häuser im Hof (Tripo-Modell) samt ihrer Kollisionskästen; sie wandern mit den Seitenmauern, wenn die Burg wächst. */
	UPROPERTY(Transient) TArray<TObjectPtr<UActorComponent>> HouseParts;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> HouseMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> ClothMesh;
};
