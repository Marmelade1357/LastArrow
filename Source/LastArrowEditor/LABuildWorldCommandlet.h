#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildWorldCommandlet.generated.h"

/**
 * Erzeugt die Außenwelt unter /Game/LastArrow/Art/World: verwunschene Bäume, leuchtende Pilze, Felsen, Kristalle,
 * Berge, die Holzbrücke und die Materialien dazu (Architektur 7.9).
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildWorld
 */
UCLASS()
class ULABuildWorldCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
