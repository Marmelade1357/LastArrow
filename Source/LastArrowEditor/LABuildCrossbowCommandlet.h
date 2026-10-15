#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildCrossbowCommandlet.generated.h"

/**
 * Importiert die verkleinerte Tripo-Armbrust (Art/Armbrust: SM_LACrossbow.fbx und drei Texturen, erzeugt mit Blender aus Tripo3d/*.glb)
 * nach /Game/LastArrow/Art/Armbrust, baut das Material und setzt die Mündungsmarke "Muzzle".
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildCrossbow
 */
UCLASS()
class ULABuildCrossbowCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
