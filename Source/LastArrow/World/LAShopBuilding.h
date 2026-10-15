#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/StaticMeshComponent.h"
#include "LAShopBuilding.generated.h"

/**
 * Händlerstand im Burghof (Architektur 8.9). Das Gebäude ist nur Optik und Kollision (SM_LAShop); wer in der Nähe steht und
 * R drückt, öffnet das Händlerfenster. Der Stand lehnt an der Rückwand der Burg und zeigt in den Hof.
 */
UCLASS()
class LASTARROW_API ALAShopBuilding : public AActor
{
	GENERATED_BODY()

public:
	ALAShopBuilding();

	/** Platz des Standes (Level-Koordinaten) und Reichweite, aus der man handeln kann. */
	static FVector ShopLocation() { return FVector(-10250.0, -650.0, 0.0); }   // an der Rueckwand der Burg (Innenseite bei -10410, der Stand ist 218 tief), schaut in den Hof
	static constexpr double UseRange = 520.0;

	static bool IsInRange(const FVector& Point) { return FVector::Dist2D(Point, ShopLocation()) <= UseRange; }
	static ALAShopBuilding* Find(UWorld* World);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	/** Schwebende Goldmünze und Schriftzug über dem Stand: von weitem zu finden. */
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Coin;
	UPROPERTY(Transient) TObjectPtr<class UTextRenderComponent> Label;
	float Age = 0.f;
	/** Höhe von Münze und Schriftzug über dem Boden (je nach Modell). */
	float MarkerHeight = 430.f;
};
