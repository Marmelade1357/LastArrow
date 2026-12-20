#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Run/LARunTypes.h"
#include "LAWeather.generated.h"

class AExponentialHeightFog;
class ADirectionalLight;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** Ziele für Sonne, Nebel und Regen je Wetter, reine Zahlen (für Tests). */
namespace LAWeatherMath
{
	struct FLook
	{
		float LightScale = 1.f;      // Sonnenstärke gegenüber dem Normalzustand
		float FogScale = 1.f;        // Nebeldichte gegenüber dem Normalzustand
		float Rain = 0.f;            // 0..1 Regenvorhang
		float SunPitchBlend = 0.f;   // 0 Normalstand, 1 tiefe Abendsonne
		float WarmBlend = 0.f;       // 0 normal, 1 oranges Abendlicht
		float GrayBlend = 0.f;       // 0 normal, 1 graues, kühles Licht
		float GreenBlend = 0.f;      // 0 normal, 1 fahles Sumpflicht
	};

	inline FLook LookOf(ELAWeather Weather)
	{
		FLook Look;
		switch (Weather)
		{
		case ELAWeather::Fog: Look.LightScale = 0.8f; Look.FogScale = 24.f; Look.GrayBlend = 0.6f; break;
		case ELAWeather::Rain: Look.LightScale = 0.5f; Look.FogScale = 2.5f; Look.Rain = 0.f; Look.GrayBlend = 1.f; break;   // kein Regenvorhang mehr (passte nicht zum Spiel); die Welle bleibt dunkel und grau
		case ELAWeather::Dusk: Look.LightScale = 0.9f; Look.FogScale = 1.5f; Look.SunPitchBlend = 1.f; Look.WarmBlend = 1.f; break;
		default: break;
		}
		return Look;
	}

	/** Grundstimmung des Gebiets: der Sumpf liegt dauerhaft im Nebel, die Sonne ist fahl und grünlich. */
	inline FLook ApplyArea(FLook Look, ELAArea Area)
	{
		if (Area == ELAArea::Swamp)
		{
			Look.FogScale = FMath::Max(Look.FogScale, 6.f);
			Look.LightScale *= 0.82f;
			Look.GreenBlend = 1.f;
		}
		else if (Area == ELAArea::Frost)
		{
			Look.FogScale = FMath::Max(Look.FogScale, 2.5f);
			Look.GrayBlend = FMath::Max(Look.GrayBlend, 0.75f);   // kühles, blasses Licht
		}
		else if (Area == ELAArea::Ember)
		{
			Look.FogScale = FMath::Max(Look.FogScale, 5.f);       // Aschedunst
			Look.LightScale *= 0.85f;
			Look.WarmBlend = FMath::Max(Look.WarmBlend, 0.8f);    // rotes Glutlicht
		}
		return Look;
	}
}

/**
 * Wetter und Tageszeit der laufenden Welle (Architektur 8.13): Nebel, Regen oder Abendsonne. Liest `ALAGameState::GetWeather`
 * und blendet Sonne, Himmelsnebel und einen Regenvorhang um den Spieler weich über. Nur Optik; Regen und Nebel gehören zu den
 * Wellen-Modifikatoren (kleiner Goldbonus).
 */
UCLASS()
class LASTARROW_API ALAWeather : public AActor
{
	GENERATED_BODY()

public:
	ALAWeather();
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient) TObjectPtr<ADirectionalLight> Sun;
	UPROPERTY(Transient) TObjectPtr<AExponentialHeightFog> Fog;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> RainCurtain;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> RainMaterial;

	LAWeatherMath::FLook Current;
	float BaseIntensity = 10.f;
	FLinearColor BaseColor = FLinearColor::White;
	FRotator BaseRotation = FRotator::ZeroRotator;
	float BaseFogDensity = 0.002f;
	FLinearColor BaseFogColor = FLinearColor(0.45f, 0.6f, 0.8f);
	bool bFoundSun = false;
	bool bFoundFog = false;
	int32 ForcedWeather = -1;   // -LAWeather=<0..3> (Entwicklung)
};
