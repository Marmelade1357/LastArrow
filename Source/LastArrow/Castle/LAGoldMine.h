#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAGoldMine.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class ALATreasureVault;

/**
 * Goldmine (Architektur 8): ein Gebäude, das das Upgrade "Goldmine" im Schlosshof baut. Sie bringt in festen Abständen Gold in den
 * Beutel der Schatzkammer, solange der Run läuft. Nur der Server rechnet; Aussehen und Funken sehen alle (repliziert).
 */
UCLASS()
class LASTARROW_API ALAGoldMine : public AActor
{
	GENERATED_BODY()

public:
	ALAGoldMine();

	virtual void Tick(float DeltaSeconds) override;

	/** Nur Server, direkt nach dem Spawn. */
	void InitMine(ALATreasureVault* InVault, int32 InGoldPerPayout, float InInterval);

	/** Zeit bis zur nächsten Auszahlung (Tests und Anzeige). */
	float GetTimeToPayout() const { return Interval - Timer; }
	int32 GetGoldPerPayout() const { return GoldPerPayout; }
	int32 GetTotalPaid() const { return TotalPaid; }

protected:
	virtual void BeginPlay() override;

	UFUNCTION(NetMulticast, Unreliable) void Multicast_Payout();

private:
	UStaticMeshComponent* AddPart(const TCHAR* Name, class UStaticMesh* Mesh, const FVector& Location, const FVector& Scale, const FLinearColor& Color, const FRotator& Rotation = FRotator::ZeroRotator);

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Nuggets;
	UPROPERTY(Transient) TObjectPtr<ALATreasureVault> Vault;

	int32 GoldPerPayout = 5;
	float Interval = 6.f;
	float Timer = 0.f;
	int32 TotalPaid = 0;
	float PulseAge = 100.f;
	float NuggetScale = 0.28f;
	bool bHasTripoModel = false;
	bool bProbed = false;
	/** Lage der Lore im Tripo-Modell (vorn am Eingang, rechts davon), cm vom Standort. */
	float CartForward = 185.f;
	float CartRight = -20.f;
};
