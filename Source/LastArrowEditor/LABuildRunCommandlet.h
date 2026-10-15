#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildRunCommandlet.generated.h"

/**
 * Legt die Daten des Roguelite-Runs an (Architektur 8): neue Koboldarten, Upgrades, Karten-Pool und den Wellenplan
 * des Waldes unter /Game/LastArrow/Data. Vorher LABuildArrows ausführen.
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildRun
 */
UCLASS()
class ULABuildRunCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
