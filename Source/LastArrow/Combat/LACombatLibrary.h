#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Combat/LADamageTypes.h"
#include "LACombatLibrary.generated.h"

UCLASS()
class LASTARROW_API ULACombatLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Schaden-Multiplikator für Kopftreffer. */
	static constexpr float WeakSpotMultiplier = 2.f;

	/**
	 * Nur Server. Verrechnet einen Pfeiltreffer auf ein ILACombatTarget.
	 * Feuer (Brennen) und Blitz (Kette) kommen in Schritt 5 dazu.
	 */
	static FLAHitInfo ApplyArrowHit(AActor* DamageCauser, AActor* TargetActor, const FLAArrowPayload& Payload, bool bWeakSpot, const FVector& ShotDirection = FVector::ZeroVector);
};
