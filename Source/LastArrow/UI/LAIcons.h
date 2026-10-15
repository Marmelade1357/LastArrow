#pragma once

#include "CoreMinimal.h"

class UTexture2D;

/** Kleine Symbole, die zur Laufzeit gezeichnet werden (keine Editor-Assets nötig). */
namespace LAIcons
{
	/** Kreispfeil für "neu würfeln": weiße Form auf transparentem Grund, 64 x 64. */
	UTexture2D* Reroll();

	/** Reine Form des Symbols: Deckung 0..1 an einem Punkt (x, y in 0..64), für Tests. */
	float RerollCoverage(float X, float Y);
}
