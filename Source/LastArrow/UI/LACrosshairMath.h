#pragma once

#include "CoreMinimal.h"

/** Aussehen des Fadenkreuzes in Pixeln. */
struct FLACrosshairSettings
{
	float IdleGap = 14.f;
	float FullChargeGap = 4.f;
	float AimGapScale = 0.75f;
	float TickLength = 9.f;
	float Thickness = 2.f;
	float DotSize = 2.f;
	/** Ab dieser Spannung färbt sich das Fadenkreuz (Volltreffer-Spannung). */
	float FullChargeThreshold = 0.98f;
	FLinearColor NormalColor = FLinearColor(1.f, 1.f, 1.f, 0.9f);
	FLinearColor FullChargeColor = FLinearColor(1.f, 0.78f, 0.2f, 1.f);
};

struct FLACrosshair
{
	float Gap = 0.f;
	FLinearColor Color = FLinearColor::White;
};

namespace LACrosshair
{
	/** Beim Spannen zieht sich das Fadenkreuz zusammen und wird bei voller Spannung gold. */
	inline FLACrosshair Compute(const FLACrosshairSettings& Settings, float Charge, bool bCharging, bool bAiming)
	{
		const float Tension = bCharging ? FMath::Clamp(Charge, 0.f, 1.f) : 0.f;
		FLACrosshair Result;
		Result.Gap = FMath::Lerp(Settings.IdleGap, Settings.FullChargeGap, Tension);
		if (bAiming)
		{
			Result.Gap *= Settings.AimGapScale;
		}
		Result.Color = Tension >= Settings.FullChargeThreshold ? Settings.FullChargeColor : Settings.NormalColor;
		return Result;
	}
}
