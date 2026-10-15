#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildCastleCommandlet.generated.h"

/**
 * Erzeugt die Burg (Mauern mit Zinnen, Türme, Bergfried, Hofboden), das Holztor und die Schatztruhe
 * unter /Game/LastArrow/Art/Castle (Architektur 7.7).
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildCastle
 */
UCLASS()
class ULABuildCastleCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
