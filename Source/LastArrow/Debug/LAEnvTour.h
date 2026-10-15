#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAEnvTour.generated.h"

/**
 * Umgebungs-Rundflug (nur Entwicklung, Startparameter -LAEnvTour="x,y,z,yaw,pitch;x,y,z,yaw,pitch;..."): hält die Kamera der
 * Reihe nach an festen Standpunkten (alle -LAEnvTourTime Sekunden, Standard 4), ohne dass der Spieler fällt oder stört.
 * Dient dazu, Karte und Gebäude per Bildschirmfoto zu prüfen.
 */
UCLASS()
class LASTARROW_API ALAEnvTour : public AActor
{
	GENERATED_BODY()

public:
	ALAEnvTour();
	virtual void Tick(float DeltaSeconds) override;
	static bool IsActive() { return bActive || bStudio; }
	/** Das Bildstudio (LAStudio) ruft die Kamera selbst; Spielfeldgrenze und Blickfeldregelung der Figur ruhen dann wie beim Rundflug. */
	static void SetStudioActive(bool bOn) { bStudio = bOn; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	struct FView { FVector Location; FRotator Rotation; };
	/** Trailer (-LATrailer, mit -benchmark -fps=30): Kameraflug in Schnitten, pro Bild ein Bildschirmfoto nach Saved/Trailer. */
	struct FShot
	{
		float Duration = 4.f;
		FVector PosA = FVector::ZeroVector, PosB = FVector::ZeroVector, LookA = FVector::ZeroVector, LookB = FVector::ZeroVector;
		float FovA = 65.f, FovB = 65.f;
		bool bOrbit = false;
		FVector Center = FVector::ZeroVector;
		float Radius = 500.f, Height = 300.f, AngleA = 0.f, AngleB = 90.f;
	};
	TArray<FShot> Shots;
	bool bTrailer = false;
	float TrailerStart = 12.f;
	float TrailerTime = 0.f;
	int32 TrailerFrame = 0;
	void BuildTrailerShots();
	void TickTrailer(float DeltaSeconds);
	TArray<FView> Views;
	float Time = 0.f;
	float Hold = 4.f;
	static bool bActive;
	static bool bStudio;
};
