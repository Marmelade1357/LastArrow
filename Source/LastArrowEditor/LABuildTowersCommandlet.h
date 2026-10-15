#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildTowersCommandlet.generated.h"

/**
 * Baut die Modelle der Türme (Architektur 8.27) unter /Game/LastArrow/Art/Towers: Sockel (Steinturm mit Zinnen), drehbarer Kopf (Ballista
 * mit Bogen), Turmplatz (Marker), Fähnchen (Schnellfeuer) und Glühkugel (Durchschlag).
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildTowers
 */
UCLASS()
class ULABuildTowersCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
