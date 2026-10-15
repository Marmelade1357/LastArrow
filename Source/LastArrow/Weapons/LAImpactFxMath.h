#pragma once

#include "CoreMinimal.h"

/** Reine Formen der Einschlag-Effekte (Funken, Feuer, Eis, Explosion), ohne Spielwelt testbar. */
namespace LAFx
{
	enum class EKind : uint8
	{
		Spark,       // normaler Treffer: kurzer weißer Blitz mit Funken
		Fire,        // Feuerpfeil: orange Flamme mit Glut
		Ice,         // Eispfeil: blaue Splitter
		Explosion,   // Sprengpfeil: große Kugel mit Trümmern
		Dust,        // Pfeil schlägt in Boden oder Mauer: Staub
		Count
	};

	struct FStyle
	{
		float Lifetime = 0.3f;
		float Radius = 40.f;           // größte Ausdehnung des Blitzes
		int32 Particles = 6;
		float ParticleSpeed = 300.f;
		float ParticleSize = 5.f;      // Radius
		float Gravity = 600.f;
		FLinearColor Color = FLinearColor::White;
	};

	inline FStyle StyleOf(EKind Kind, const FLinearColor& Tint)
	{
		FStyle Style;
		Style.Color = Tint;
		switch (Kind)
		{
		case EKind::Spark:
			Style.Lifetime = 0.28f; Style.Radius = 34.f; Style.Particles = 7; Style.ParticleSpeed = 380.f; Style.ParticleSize = 3.5f;
			break;
		case EKind::Fire:
			Style.Lifetime = 0.55f; Style.Radius = 70.f; Style.Particles = 9; Style.ParticleSpeed = 220.f; Style.ParticleSize = 7.f; Style.Gravity = -200.f;
			break;
		case EKind::Ice:
			Style.Lifetime = 0.5f; Style.Radius = 60.f; Style.Particles = 10; Style.ParticleSpeed = 330.f; Style.ParticleSize = 5.f;
			break;
		case EKind::Explosion:
			Style.Lifetime = 0.7f; Style.Radius = 330.f; Style.Particles = 16; Style.ParticleSpeed = 650.f; Style.ParticleSize = 14.f; Style.Gravity = 900.f;
			break;
		case EKind::Dust:
			Style.Lifetime = 0.45f; Style.Radius = 40.f; Style.Particles = 5; Style.ParticleSpeed = 160.f; Style.ParticleSize = 8.f; Style.Gravity = -60.f;
			Style.Color = FLinearColor(0.55f, 0.45f, 0.32f);
			break;
		default:
			break;
		}
		return Style;
	}

	/** Größe des Blitzes über das Alter 0..1: schießt schnell auf, bleibt kurz, schrumpft zum Ende. */
	inline float FlashScale(float Age01)
	{
		const float T = FMath::Clamp(Age01, 0.f, 1.f);
		const float Grow = 1.f - FMath::Square(1.f - FMath::Min(T / 0.3f, 1.f));
		const float Shrink = 1.f - FMath::Max(0.f, (T - 0.6f) / 0.4f) * 0.4f;
		return Grow * Shrink;
	}

	/** Deckkraft: voll am Anfang, danach linear weg. */
	inline float Fade(float Age01)
	{
		return FMath::Clamp(1.f - FMath::Max(0.f, Age01 - 0.15f) / 0.85f, 0.f, 1.f);
	}
}
