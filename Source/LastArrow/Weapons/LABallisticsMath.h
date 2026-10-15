#pragma once

#include "CoreMinimal.h"

/**
 * Flugbahn der Pfeile (Architektur 7.13): Der Pfeil fällt sichtbar, je schwächer gespannt, desto stärker.
 * Reine Funktionen, damit Werte und Tests an einer Stelle stehen.
 */
namespace LABallistics
{
	constexpr float Gravity = 980.f;
	/** Weiter als das fliegt kein Pfeil (Abstand zum Abschuss); die Koboldburg liegt weit dahinter. */
	constexpr float MaxRange = 9000.f;

	/** Wie tief ein waagerecht abgeschossener Pfeil nach `Distance` gefallen ist. */
	inline float FlatDrop(float Distance, float Speed, float GravityScale)
	{
		const float Time = Distance / FMath::Max(Speed, 1.f);
		return 0.5f * Gravity * GravityScale * Time * Time;
	}
}
