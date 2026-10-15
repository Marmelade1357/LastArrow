#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LAHealthComponent.generated.h"

class ULAHealthComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FLAOnHealthChanged, ULAHealthComponent*, HealthComponent, float, NewHealth, float, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FLAOnDied, ULAHealthComponent*, HealthComponent, AController*, Killer);

/**
 * Lebenspunkte. Schaden wird nur auf dem Server verrechnet, Health wird repliziert.
 * Die Delegates feuern auf Server und Clients gleich, damit UI und Effekte überall gleich reagieren.
 * Auf Clients ist Killer immer nullptr.
 */
UCLASS(ClassGroup = (LastArrow), meta = (BlueprintSpawnableComponent))
class LASTARROW_API ULAHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULAHealthComponent();

	/** Nur Server. Gibt den tatsächlich abgezogenen Schaden zurück. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Health")
	float ApplyDamage(float Amount, AActor* DamageCauser, AController* InstigatorController);

	/** Nur Server. Stellt Lebenspunkte wieder her (nie über das Maximum, nie bei Toten). Gibt zurück, wie viel wirklich geheilt wurde. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Health")
	float Heal(float Amount);

	/** Nur Server. Füllt die Lebenspunkte wieder auf (z. B. Dummy-Respawn). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Health")
	void ResetHealth();

	/** Nur Server. Für den HealthMultiplier der Wellen. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Health")
	void SetMaxHealth(float NewMaxHealth, bool bRefill);

	UFUNCTION(BlueprintPure, Category = "Health") float GetHealth() const { return Health; }
	UFUNCTION(BlueprintPure, Category = "Health") float GetMaxHealth() const { return MaxHealth; }
	UFUNCTION(BlueprintPure, Category = "Health") float GetHealthPercent() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }
	UFUNCTION(BlueprintPure, Category = "Health") bool IsAlive() const { return Health > 0.f; }

	UPROPERTY(BlueprintAssignable, Category = "Health") FLAOnHealthChanged OnHealthChanged;
	UPROPERTY(BlueprintAssignable, Category = "Health") FLAOnDied OnDied;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditAnywhere, Replicated, BlueprintReadOnly, Category = "Health", meta = (ClampMin = "1"))
	float MaxHealth = 100.f;

	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Health")
	float Health = 0.f;

private:
	UFUNCTION()
	void OnRep_Health(float OldHealth);

	void SetHealth(float NewHealth, AController* Killer);
};
