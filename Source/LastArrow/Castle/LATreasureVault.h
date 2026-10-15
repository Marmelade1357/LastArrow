#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LATreasureVault.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FLAOnGoldChanged, int32, NewGold, int32, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FLAOnVaultEmptied);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FLAOnHeartChanged, float, NewHeart, float, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FLAOnHeartDestroyed);

/**
 * Die Schatzkammer mit dem Herz des Schlosses. Das Herz hat Lebenspunkte: Bei 0 endet der Run.
 * Gold ist reine Währung (Beutel): Kobolde stehlen es, Abschüsse und Goldminen füllen es, der Shop gibt es aus.
 * Alles ändert sich nur auf dem Server und wird repliziert; die Delegates feuern überall.
 */
UCLASS()
class LASTARROW_API ALATreasureVault : public AActor
{
	GENERATED_BODY()

public:
	ALATreasureVault();

	/** Nur Server. Ein Kobold schlägt aufs Herz. Gibt zurück, wie viel wirklich abgezogen wurde; bei 0 endet der Run. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Heart")
	float DamageHeart(float Amount);
	/** Nur Server. Heilt das Herz (nie über das Maximum). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Heart")
	float HealHeart(float Amount);
	/** Nur Server. Neues Maximum (Upgrades); bHealDelta füllt den Zuwachs sofort auf. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Heart")
	void SetMaxHeart(float NewMax, bool bHealDelta);

	UFUNCTION(BlueprintPure, Category = "Heart") float GetHeart() const { return Heart; }
	UFUNCTION(BlueprintPure, Category = "Heart") float GetMaxHeart() const { return MaxHeart; }
	UFUNCTION(BlueprintPure, Category = "Heart") float GetBaseHeart() const { return StartHeart; }
	UFUNCTION(BlueprintPure, Category = "Heart") float GetHeartPercent() const { return MaxHeart > 0.f ? Heart / MaxHeart : 0.f; }
	UFUNCTION(BlueprintPure, Category = "Heart") bool IsHeartDestroyed() const { return Heart <= 0.f; }

	/** Nur Server. Eine Ente nimmt Gold mit. Gibt zurück, wie viel sie wirklich bekommen hat. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Vault")
	int32 StealGold(int32 Amount);

	/** Nur Server. Zurückgeholte Beute oder Goldbonus nach jeder 5. Welle. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Vault")
	void AddGold(int32 Amount);

	/** Nur Server. Gold ausgeben (Shop). Gelingt nur, wenn danach mindestens Reserve übrig bleibt. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Vault")
	bool SpendGold(int32 Amount, int32 Reserve);

	/** Nur Server. Startwerte eines Runs setzen (Balancing-Tabelle): Beutel und Herz werden darauf gefüllt. */
	void ConfigureStart(int32 InStartGold, float InStartHeart);

	/** Nur Server. Neuer Run. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Vault")
	void ResetVault();

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category = "Vault") int32 GetGold() const { return Gold; }
	UFUNCTION(BlueprintPure, Category = "Vault") int32 GetStartGold() const { return StartGold; }
	UFUNCTION(BlueprintPure, Category = "Vault") bool IsEmpty() const { return Gold <= 0; }

	/** Ort, an dem Enten plündern (für die KI in Schritt 3). */
	UBoxComponent* GetLootZone() const { return LootZone; }

	UPROPERTY(BlueprintAssignable, Category = "Vault") FLAOnGoldChanged OnGoldChanged;
	/** Der Goldbeutel ist leer (kein Run-Ende mehr). */
	UPROPERTY(BlueprintAssignable, Category = "Vault") FLAOnVaultEmptied OnVaultEmptied;
	UPROPERTY(BlueprintAssignable, Category = "Heart") FLAOnHeartChanged OnHeartChanged;
	/** Das Herz ist zerstört: der Run ist verloren. */
	UPROPERTY(BlueprintAssignable, Category = "Heart") FLAOnHeartDestroyed OnHeartDestroyed;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, Category = "Vault") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Vault") TObjectPtr<UStaticMeshComponent> GoldMesh;
	UPROPERTY(VisibleAnywhere, Category = "Vault") TObjectPtr<UBoxComponent> LootZone;

	/** Das Herz des Schlosses als schwebender, pulsierender Kristall über der Truhe. */
	UPROPERTY(VisibleAnywhere, Category = "Heart") TObjectPtr<UStaticMeshComponent> HeartMesh;
	UPROPERTY(VisibleAnywhere, Category = "Heart") TObjectPtr<UPointLightComponent> HeartLight;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> HeartMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vault", meta = (ClampMin = "1"))
	int32 StartGold = 1000;

	/** Truhe mit Goldhaufen (Editor-Befehl LABuildCastle); fehlt sie, bleibt der Platzhalter-Würfel. */
	UPROPERTY(EditDefaultsOnly, Category = "Vault") TSoftObjectPtr<UStaticMesh> VaultMeshAsset;

	UPROPERTY(ReplicatedUsing = OnRep_Gold, BlueprintReadOnly, Category = "Vault")
	int32 Gold = 0;

	/** Lebenspunkte des Herzens zu Beginn eines Runs (Upgrades erhöhen das Maximum). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Heart", meta = (ClampMin = "1")) float StartHeart = 120.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Heart") float MaxHeart = 0.f;
	UPROPERTY(ReplicatedUsing = OnRep_Heart, BlueprintReadOnly, Category = "Heart") float Heart = 0.f;

private:
	UFUNCTION()
	void OnRep_Gold(int32 OldGold);
	UFUNCTION()
	void OnRep_Heart(float OldHeart);
	void SetHeart(float NewHeart);
	float HeartTime = 0.f;

	void SetGold(int32 NewGold);
};
