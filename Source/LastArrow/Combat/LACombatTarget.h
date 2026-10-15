#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Combat/LADamageTypes.h"
#include "LACombatTarget.generated.h"

class ULAHealthComponent;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class ULACombatTarget : public UInterface
{
	GENERATED_BODY()
};

/** Alles, was Pfeile treffen und verletzen können: Enten, Dummies, später Strukturen. */
class LASTARROW_API ILACombatTarget
{
	GENERATED_BODY()

public:
	virtual ULAHealthComponent* GetHealthComponent() const = 0;

	virtual bool IsAlive() const;

	/** Können Pfeile das Ziel gerade treffen? Kobolde in ihrer Burg sind geschützt. */
	virtual bool IsShootable() const { return true; }

	/** Server: ein Pfeil hat getroffen (nach dem Schaden). Für Treffer-Reaktion und Statuseffekte der Ziele. */
	virtual void OnArrowHit(const FLAArrowPayload& Payload, bool bWeakSpot, const FVector& HitLocation) {}

	/** Server: ändert den Schaden eines Pfeiltreffers (Schild von vorn). ShotDirection = Flugrichtung, Nullvektor = unbekannt. */
	virtual float ModifyIncomingDamage(float Damage, const FLAArrowPayload& Payload, bool bWeakSpot, const FVector& ShotDirection) const { return Damage; }

	/** Statusbits des Ziels (ELATargetStatus), für Schadensbedingungen. */
	virtual int32 GetTargetStatusMask() const { return 0; }

	/** Liegt die Strecke Start -> End im Schwachpunkt (Kopf)? Standard: kein Schwachpunkt. */
	virtual bool IsWeakSpotHit(const FVector& Start, const FVector& End) const { return false; }
};
