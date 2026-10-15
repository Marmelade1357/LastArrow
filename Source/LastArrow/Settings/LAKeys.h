#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/**
 * Aktionen mit umlegbarer Taste (Architektur 8.16). Die vier Aktionen Springen, Schießen, Zielen und Sprinten liegen im
 * Eingabe-Kontext der Spielfigur (bEnhanced), die übrigen sind feste Tasten. Bewegung (WASD) und Esc bleiben fest.
 */
namespace LAKeys
{
	struct FAction
	{
		FName Id;
		const TCHAR* Label;
		FKey Default;        // Standardtaste (bei bEnhanced nur Anzeige-Ersatz, maßgeblich ist der Eingabe-Kontext)
		bool bEnhanced;
	};

	inline const TArray<FAction>& All()
	{
		static const TArray<FAction> Actions = {
			{ TEXT("Jump"), TEXT("Springen"), EKeys::SpaceBar, true },
			{ TEXT("Fire"), TEXT("Bogen spannen und schießen"), EKeys::LeftMouseButton, true },
			{ TEXT("Aim"), TEXT("Zielen"), EKeys::RightMouseButton, true },
			{ TEXT("Sprint"), TEXT("Sprinten"), EKeys::LeftShift, true },
			{ TEXT("Kind1"), TEXT("Pfeilart 1"), EKeys::One, false },
			{ TEXT("Kind2"), TEXT("Pfeilart 2"), EKeys::Two, false },
			{ TEXT("Kind3"), TEXT("Pfeilart 3"), EKeys::Three, false },
			{ TEXT("Kind4"), TEXT("Pfeilart 4"), EKeys::Four, false },
			{ TEXT("NextKind"), TEXT("Nächste Pfeilart"), EKeys::E, false },
			{ TEXT("PrevKind"), TEXT("Vorherige Pfeilart"), EKeys::Q, false },
			{ TEXT("AimAssist"), TEXT("Zielhilfe umschalten"), EKeys::G, false },
			{ TEXT("Stats"), TEXT("Wertetafel (halten)"), EKeys::Tab, false },
			{ TEXT("Shop"), TEXT("Händler öffnen"), EKeys::R, false },
			{ TEXT("Tower"), TEXT("Turmplatz bedienen"), EKeys::T, false },
			{ TEXT("Weapons"), TEXT("Waffenhändler (am Stand)"), EKeys::H, false },
			{ TEXT("SkipPrep"), TEXT("Nächste Welle starten"), EKeys::F, false },
			{ TEXT("Pause"), TEXT("Pause (zusätzlich zu Esc)"), EKeys::P, false },
		};
		return Actions;
	}

	inline const FAction* Find(FName Id)
	{
		return All().FindByPredicate([Id](const FAction& Action) { return Action.Id == Id; });
	}
}
