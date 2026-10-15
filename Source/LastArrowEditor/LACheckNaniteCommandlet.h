#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LACheckNaniteCommandlet.generated.h"

/**
 * Diagnose für die VSM-Warnung "Non-Nanite Marking Job Queue overflow": listet alle Static Meshes des Spiels mit Nanite-Status,
 * Dreieckszahl und Ausdehnung sowie die Static-Mesh-Komponenten im Testlevel, die nicht über Nanite laufen.
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LACheckNanite
 */
UCLASS()
class ULACheckNaniteCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
