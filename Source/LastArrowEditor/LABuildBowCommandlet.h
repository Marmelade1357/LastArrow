#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildBowCommandlet.generated.h"

/**
 * Erzeugt Bogen, Sehne, Pfeil und Materialien unter /Game/LastArrow/Art/Bow (Architektur 7.2).
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildBow
 */
UCLASS()
class ULABuildBowCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
