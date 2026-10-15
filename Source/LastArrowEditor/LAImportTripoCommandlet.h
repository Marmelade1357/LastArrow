#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LAImportTripoCommandlet.generated.h"

/**
 * Importiert alle Tripo-Modelle aus Art/Tripo/<Gruppe>/ (je Gruppe: <Gruppe>.fbx und weitere .fbx, dazu <Gruppe>_base.png, _normal.png, _rough.png;
 * erzeugt mit Blender aus Tripo3d/*.glb) nach /Game/LastArrow/Art/Tripo/<Gruppe>/: Material M_<Gruppe> und je FBX ein SM_<Name>.
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LAImportTripo [-Group=Stall]
 */
UCLASS()
class ULAImportTripoCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
