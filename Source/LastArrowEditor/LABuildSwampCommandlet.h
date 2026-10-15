#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildSwampCommandlet.generated.h"

/**
 * Baut die Sumpf-Ausstattung (Architektur 8.20): Materialien für Gelände, Wasser, Bäume, Koboldburg und Pflanzen sowie die Meshes
 * SM_LATreeDead, SM_LATreeWillow und SM_LAReed unter /Game/LastArrow/Art/World. Zur Laufzeit tauscht ALAAreaDressing sie ein.
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildSwamp
 */
UCLASS()
class ULABuildSwampCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
