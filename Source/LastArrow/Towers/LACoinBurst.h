#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LACoinBurst.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * Auszahlungseffekt des Münzturms: ein paar Münzen springen heraus, dazu steigt ein "+Gold" auf und verblasst. Rein optisch (läuft auf jedem
 * Rechner lokal, wird nicht repliziert) und räumt sich nach gut einer Sekunde selbst auf.
 */
UCLASS()
class LASTARROW_API ALACoinBurst : public AActor
{
	GENERATED_BODY()

public:
	ALACoinBurst();
	virtual void Tick(float DeltaSeconds) override;

	static ALACoinBurst* Spawn(UWorld* World, const FVector& Location, int32 Gold);

private:
	struct FBit { UStaticMeshComponent* Mesh = nullptr; FVector Velocity = FVector::ZeroVector; float Spin = 0.f; };
	TArray<FBit> Bits;
	UPROPERTY(Transient) TObjectPtr<UTextRenderComponent> Text;
	float Age = 0.f;
	static constexpr float Lifetime = 1.3f;
};
