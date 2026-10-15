#pragma once

#include "CoreMinimal.h"

class AAIController;
class ALADuckBase;

/** Gemeinsame Hilfen der Enten-Tasks: Ziel auf der Lane wählen, MoveTo starten, Ankunft über den Abstand prüfen. */
namespace LADuckMovement
{
	enum class EResult : uint8
	{
		Moving,
		Reached,
		Failed
	};

	/** Wartezeit, bevor ein gescheitertes MoveTo neu versucht wird. */
	constexpr float RetryDelay = 0.5f;

	/** Ab diesem Abstand gilt ein Lane-Punkt als erreicht. */
	constexpr float PointReachRadius = 150.f;

	/** Nächstes Ziel vorwärts: Lane-Punkt oder Angriffspunkt vor einem stehenden Tor. false = Lane-Ende erreicht. */
	LASTARROW_API bool PickForwardTarget(const ALADuckBase& Duck, FVector& OutLocation, float& OutDistance, bool& bOutIsGate);

	/** Nächstes Ziel rückwärts Richtung Spawn. false = Spawn erreicht. */
	LASTARROW_API bool PickBackwardTarget(const ALADuckBase& Duck, FVector& OutLocation, float& OutDistance);

	/** Startet MoveTo (mit Pfadsuche, Ziel aufs NavMesh projiziert, Teilpfade erlaubt). false = sofort gescheitert. */
	LASTARROW_API bool Start(AAIController& Controller, const FVector& Target);

	/** Reached, sobald die Ente höchstens ReachRadius (2D) entfernt ist; Failed, wenn sie vorher stehen bleibt. */
	LASTARROW_API EResult Poll(const AAIController& Controller, const FVector& Target, float ReachRadius);
}
