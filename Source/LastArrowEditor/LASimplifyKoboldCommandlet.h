#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LASimplifyKoboldCommandlet.generated.h"

/**
 * Vereinfacht das ganze Kobold-Mesh (Art/KoboldImport/kobold_full.bin) auf wenige tausend Dreiecke und schreibt es als
 * kobold_simple.bin zurück; make_rig.py baut daraus Skelett, Gewichte und die GLB-Datei für den Import.
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LASimplifyKobold [-tris=9000]
 */
UCLASS()
class ULASimplifyKoboldCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
