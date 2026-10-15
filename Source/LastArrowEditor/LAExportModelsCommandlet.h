#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LAExportModelsCommandlet.generated.h"

/**
 * Exportiert Modelle als FBX für Blender (Animationen und Nachbearbeitung): Vögel (Körper, Flügel, Flügelspitze), auf Wunsch weitere Teile.
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LAExportModels [-Out=C:/Pfad] [-Set=Birds|Kobold|Towers|All]
 * Standardziel ist der Ordner Export im Projekt. Dazu entsteht eine Textdatei mit den Aufbau-Maßen (Drehpunkte und Verschiebungen).
 */
UCLASS()
class ULAExportModelsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
