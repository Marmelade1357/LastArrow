#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Weapons/LAImpactFxMath.h"
#include "LAImpactFx.generated.h"

class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Kurzer Einschlag-Effekt aus leuchtenden Kugeln (ein Blitz und herausfliegende Teilchen), ohne Partikelsystem-Assets.
 * Nur Optik, nicht repliziert: Jede Maschine spawnt ihn selbst, wo ihr Pfeil einschlägt.
 */
UCLASS()
class LASTARROW_API ALAImpactFx : public AActor
{
	GENERATED_BODY()

public:
	ALAImpactFx();

	static ALAImpactFx* Spawn(UWorld* World, const FVector& Location, const FVector& Normal, LAFx::EKind Kind, const FLinearColor& Tint, float Scale = 1.f);

	virtual void Tick(float DeltaSeconds) override;

private:
	void Init(const FVector& Normal, LAFx::EKind Kind, const FLinearColor& Tint);

	struct FParticle
	{
		UStaticMeshComponent* Component = nullptr;
		FVector Velocity = FVector::ZeroVector;
	};

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Flash;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Material;
	TArray<FParticle> Particles;
	LAFx::FStyle Style;
	float Age = 0.f;
};
