#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildArrowsCommandlet.generated.h"

/**
 * Legt die Pfeil-Definitionen (Architektur 8) unter /Game/LastArrow/Data/Arrows an oder aktualisiert sie.
 * Neue Pfeile entstehen sonst im Editor als Data Asset "LAArrowDefinition".
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildArrows
 */
UCLASS()
class ULABuildArrowsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
