#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAShieldDome.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * Schildkuppel des Feindes (Architektur 8.10): eine Halbkugel um die Koboldburg (SM_LAShieldDome, Material M_LAShield mit
 * Randleuchten und Leuchtraster). Sie zeigt, wo der Spieler nicht weiter darf (`LALayout::ClampToPlayArea`), und blitzt auf,
 * wenn er dagegenläuft. Reine Optik, ohne Kollision.
 */
UCLASS()
class LASTARROW_API ALAShieldDome : public AActor
{
	GENERATED_BODY()

public:
	ALAShieldDome();
	virtual void Tick(float DeltaSeconds) override;

	/** Lässt die Kuppel kurz aufblitzen (Spieler stößt an). */
	static void Flash(UWorld* World);

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Material;
	float PulseValue = 0.f;
	float OpenValue = 0.f;   // 0 geschlossen, 1 offen (weich überblendet)
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Blocker;
};
