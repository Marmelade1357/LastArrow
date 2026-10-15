#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/LASfx.h"
#include "LADebris.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;

/**
 * Kleines herumfliegendes Teil, nur zur Optik: Patronenhülsen und das ausgeworfene Magazin des Gewehrs. Fällt mit Schwerkraft, dreht sich,
 * springt vom Boden ab (mit leisem Klirren) und schrumpft am Ende weg. Wird nicht repliziert, keine Kollision mit dem Spiel.
 */
UCLASS()
class LASTARROW_API ALADebris : public AActor
{
	GENERATED_BODY()

public:
	ALADebris();

	static ALADebris* Spawn(UWorld* World, UStaticMesh* Mesh, UMaterialInterface* Material, const FTransform& Where, const FVector& Velocity,
		const FVector& SpinDegPerSecond, float Lifetime, ELASfx BounceSound = ELASfx::Count, float BounceVolume = 0.4f, float BouncePitch = 1.f, const FVector& ShapeScale = FVector::OneVector);

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Body;
	FVector Velocity = FVector::ZeroVector;
	FVector Spin = FVector::ZeroVector;
	float Age = 0.f;
	float Life = 2.f;
	FVector StartScale = FVector::OneVector;
	ELASfx Sound = ELASfx::Count;
	float SoundVolume = 0.4f;
	float SoundPitch = 1.f;
	bool bResting = false;
	int32 Bounces = 0;
};
