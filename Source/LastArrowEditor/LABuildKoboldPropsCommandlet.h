#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildKoboldPropsCommandlet.generated.h"

/**
 * Baut die Zubehör-Teile der Kobolde (Waffen, Schild, Bogen, Stab, Sack, Fass, Helm, Krone, Umhang, Schulterpanzer, Irokese)
 * als Static Meshes mit Materialien unter /Game/LastArrow/Art/Props (Architektur 8.4).
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildKoboldProps
 */
UCLASS()
class ULABuildKoboldPropsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
