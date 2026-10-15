#pragma once

#include "CoreMinimal.h"

/** Reine Entscheidungslogik der Bewegung (Architektur 7.1), ohne Spielwelt testbar. */
namespace LAMove
{
	/** Tempo je Zustand. Spannen schlägt Sprinten. */
	inline float ComputeMaxSpeed(float Walk, float SprintMultiplier, float SlowMultiplier, bool bSprint, bool bSlowed)
	{
		if (bSlowed)
		{
			return Walk * SlowMultiplier;
		}
		return bSprint ? Walk * SprintMultiplier : Walk;
	}

	/** Begrenzt nur das Horizontaltempo; die Fallgeschwindigkeit bleibt unberührt. */
	inline FVector ClampHorizontalSpeed(const FVector& Velocity, float MaxSpeed)
	{
		const float Speed2D = Velocity.Size2D();
		if (Speed2D <= MaxSpeed || Speed2D <= UE_SMALL_NUMBER)
		{
			return Velocity;
		}
		const float Scale = MaxSpeed / Speed2D;
		return FVector(Velocity.X * Scale, Velocity.Y * Scale, Velocity.Z);
	}

	/** Liegt die vergangene Zeit im Fenster (inklusive Rand)? Für Kantensprung und Sprung-Puffer. */
	inline bool IsWithinWindow(float Elapsed, float Window)
	{
		return Elapsed >= 0.f && Elapsed <= Window;
	}

	/**
	 * Soll der Spieler in diesem Frame automatisch (wieder) abspringen?
	 * Nur am Boden und nur, wenn nicht schon ein Sprung angefordert ist. Auto-Hop: Taste gehalten.
	 * Puffer: Die Taste wurde höchstens BufferTime Sekunden vor jetzt gedrückt.
	 */
	inline bool ShouldAutoJump(bool bOnGround, bool bPressedJump, bool bAutoHop, bool bJumpHeld,
		double Now, double PressedAt, float BufferTime)
	{
		if (!bOnGround || bPressedJump)
		{
			return false;
		}
		const bool bHop = bAutoHop && bJumpHeld;
		const bool bBuffered = IsWithinWindow(static_cast<float>(Now - PressedAt), BufferTime);
		return bHop || bBuffered;
	}
}
