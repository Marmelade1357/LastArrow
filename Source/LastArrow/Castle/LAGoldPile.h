#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAGoldPile.generated.h"

class UStaticMeshComponent;
class ALATreasureVault;

/**
 * Beute eines getöteten Trägers. Liegt kurz, fliegt dann zur Schatzkammer und bringt das Gold zurück (Architektur 3.3).
 * Bewegt sich nur auf dem Server; Clients sehen die Bewegung über die Replikation.
 */
UCLASS()
class LASTARROW_API ALAGoldPile : public AActor
{
	GENERATED_BODY()

public:
	ALAGoldPile();

	virtual void Tick(float DeltaSeconds) override;

	/** Nur Server, direkt nach dem Spawn. */
	void InitPile(int32 InAmount, ALATreasureVault* InVault);

	UFUNCTION(BlueprintPure, Category = "GoldPile") int32 GetAmount() const { return Amount; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "GoldPile") TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditDefaultsOnly, Category = "GoldPile", meta = (ClampMin = "0")) float LaunchDelay = 1.f;
	UPROPERTY(EditDefaultsOnly, Category = "GoldPile", meta = (ClampMin = "1")) float FlySpeed = 900.f;
	UPROPERTY(EditDefaultsOnly, Category = "GoldPile", meta = (ClampMin = "1")) float ArriveDistance = 60.f;

	UFUNCTION(BlueprintImplementableEvent, Category = "GoldPile") void BP_OnArrived();

private:
	UPROPERTY() TObjectPtr<ALATreasureVault> Vault;

	int32 Amount = 0;
	float Age = 0.f;
};
