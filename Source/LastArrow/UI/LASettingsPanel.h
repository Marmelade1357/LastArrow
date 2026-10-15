#pragma once

#include "CoreMinimal.h"

class SWidget;
class UGameInstance;

namespace LASettingsPanel
{
	/**
	 * Einstellungsseite (Architektur 8.16) mit Reitern Ton, Grafik, Sicht und Steuerung, Anzeige, Tasten. Gemeinsam für Hauptmenü und
	 * Pausenmenü. Änderungen wirken sofort und werden beim Zurückgehen gespeichert. OnBack wird danach aufgerufen.
	 * StartTab: 0 Ton, 1 Grafik, 2 Sicht und Steuerung, 3 Anzeige, 4 Tasten.
	 */
	TSharedRef<SWidget> Build(UGameInstance* GameInstance, TFunction<void()> OnBack, int32 StartTab = 0);
}
