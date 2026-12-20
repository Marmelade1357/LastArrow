#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildBiomesCommandlet.generated.h"

/**
 * Baut die Materialien für Frostland und Aschland (Architektur 8.35) unter /Game/LastArrow/Art/World. Zur Laufzeit tauscht ALAAreaDressing sie
 * nach der Tabelle in LAAreaTheme gegen die Wald-Materialien. Die Bäume und Pflanzen des Sumpfes (LABuildSwamp) werden dabei mitgenutzt.
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildBiomes
 */
UCLASS()
class ULABuildBiomesCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
