#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/LACombatTarget.h"
#include "LATrainingDummy.generated.h"

class UCapsuleComponent;
class USphereComponent;
class UStaticMeshComponent;
class ULAHealthComponent;

/**
 * Zielscheiben-Ente zum Testen von Bogen, Treffern und Kopftreffern.
 * Steht still, stirbt und steht nach RespawnDelay wieder auf. Wird in Schritt 3 durch ALADuckBase ergänzt.
 */
UCLASS()
class LASTARROW_API ALATrainingDummy : public AActor, public ILACombatTarget
{
	GENERATED_BODY()

public:
	ALATrainingDummy();

	// ILACombatTarget
	virtual ULAHealthComponent* GetHealthComponent() const override { return Health; }
	virtual bool IsWeakSpotHit(const FVector& Start, const FVector& End) const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Dummy") TObjectPtr<UCapsuleComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Dummy") TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere, Category = "Dummy") TObjectPtr<USphereComponent> Head;
	UPROPERTY(VisibleAnywhere, Category = "Dummy") TObjectPtr<UStaticMeshComponent> HeadMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Dummy") TObjectPtr<ULAHealthComponent> Health;

	UPROPERTY(EditAnywhere, Category = "Dummy") float RespawnDelay = 3.f;

	UFUNCTION(BlueprintImplementableEvent, Category = "Dummy") void BP_OnDamaged(float NewHealth, float Delta);
	UFUNCTION(BlueprintImplementableEvent, Category = "Dummy") void BP_OnDied();
	UFUNCTION(BlueprintImplementableEvent, Category = "Dummy") void BP_OnRespawned();

private:
	UFUNCTION() void HandleHealthChanged(ULAHealthComponent* HealthComp, float NewHealth, float Delta);
	UFUNCTION() void HandleDied(ULAHealthComponent* HealthComp, AController* Killer);

	void Respawn();
	void SetAliveVisuals(bool bAlive);

	FTimerHandle RespawnTimer;
};
