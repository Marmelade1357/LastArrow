#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildBowFxCommandlet.generated.h"

/**
 * Importiert die Bogen- und Kobold-Sounds (Art/Audio/SW_LA_*.wav, erzeugt von make_sounds.py) nach /Game/LastArrow/Audio
 * und baut Leuchtspur, Effekt-Kugel und deren Materialien unter /Game/LastArrow/Art/Bow (Architektur 7.16).
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildBowFx
 */
UCLASS()
class ULABuildBowFxCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
