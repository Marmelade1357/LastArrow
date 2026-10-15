#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LAImportKoboldRigCommandlet.generated.h"

/**
 * Importiert den geskinnten Kobold (Art/KoboldImport/kobold.glb, erzeugt von make_rig.py) als Skeletal Mesh
 * /Game/LastArrow/Art/Ducks/SK_LAKobold, weist die Farb-Materialien zu und schreibt Knochen- und Bounds-Daten ins Log.
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LAImportKoboldRig
 */
UCLASS()
class ULAImportKoboldRigCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
