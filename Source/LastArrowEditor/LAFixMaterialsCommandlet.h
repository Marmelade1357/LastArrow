#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LAFixMaterialsCommandlet.generated.h"

/**
 * Setzt bei allen Materialien des Spiels die Nutzungs-Markierung "Nanite" (und die für Instanzen und Skelett) und speichert sie.
 * Ohne die Markierung meldet jeder Editor-Start "missing usage flag Nanite" und kompiliert die Materialien neu.
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LAFixMaterials
 */
UCLASS()
class ULAFixMaterialsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
