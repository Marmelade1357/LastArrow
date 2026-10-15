#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildStateTreeCommandlet.generated.h"

/**
 * Baut /Game/LastArrow/AI/ST_Duck aus dem Code und trägt ihn in die DA_Duck_*-Assets ein.
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildStateTree
 * Der StateTree-Editor lässt sich nicht über die Objekt-Werkzeuge von unreal-mcp bedienen, daher dieser Weg.
 */
UCLASS()
class ULABuildStateTreeCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
