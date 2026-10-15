#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildDucksCommandlet.generated.h"

/**
 * Erzeugt das Entenmodell, die Materialien und den goldenen Beutesack unter /Game/LastArrow/Art/Ducks
 * und setzt Farbe und Größe der vier Entenarten (Architektur 7.6).
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildDucks
 */
UCLASS()
class ULABuildDucksCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
