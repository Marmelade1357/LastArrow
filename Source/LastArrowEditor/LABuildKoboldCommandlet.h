#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildKoboldCommandlet.generated.h"

/**
 * Baut den Kobold aus der Vorlage des Nutzers (Art/KoboldImport/reduced_color.3mf, vorbereitet durch prepare_kobold.py)
 * unter /Game/LastArrow/Art/Ducks: Rumpf, Kopf, Arm, Bein als vereinfachte Meshes mit Farb-Slots und den Gelenken als
 * Sockets am Rumpf (Head, ArmL, LegL, HeadCenter, HeadRadius).
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildKobold
 */
UCLASS()
class ULABuildKoboldCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
