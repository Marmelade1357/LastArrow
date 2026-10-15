#pragma once

#include "CoreMinimal.h"

class APlayerController;

/**
 * Gemeinsame Verwaltung von Maus und Eingabe für alle Fenster (Menü, Pause, Route, Belohnung, Turmkommando ...): Jedes Fenster meldet sich
 * mit sich selbst als Marke an und wieder ab. Solange mindestens ein Fenster offen ist, zeigt sich der Mauszeiger und die Spielfigur steht still;
 * erst wenn das letzte Fenster zugeht, gehört die Eingabe wieder dem Spiel. So kann ein schließendes Fenster einem später geöffneten
 * (z. B. der Belohnungswahl nach einer Welle) nicht mehr die Maus wegnehmen.
 */
namespace LAUiInput
{
	void Acquire(APlayerController* PC, const void* Token);
	void Release(APlayerController* PC, const void* Token);
	bool IsAnyOpen(const APlayerController* PC);
}
