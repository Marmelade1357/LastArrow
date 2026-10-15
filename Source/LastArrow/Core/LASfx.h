#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LASfx.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/** Alle Soundeffekte des Spiels (Dateien SW_LA_<Name> unter /Game/LastArrow/Audio, erzeugt von LABuildBowFx). */
enum class ELASfx : uint8
{
	Draw,          // Bogen knarzt beim Spannen
	Nock,          // Pfeil wird aufgelegt
	StageTick,     // Rast-Klick einer Spannungsstufe
	StageFull,     // voll gespannt: heller Ton
	ReleaseLight,  // Schnellschuss
	ReleaseFull,   // voller Zug
	Whoosh,        // Pfeil zischt los
	HitFlesh,      // Treffer am Kobold
	HitHead,       // Kopftreffer (heller Ton)
	HitKill,       // Abschuss
	HitWood,       // Tor, Holz
	StickGround,   // Pfeil steckt im Boden oder in der Mauer
	KoboldHurt,    // Kobold quiekt
	KoboldDie,     // Kobold stirbt
	Empty,         // Köcher leer
	FireIgnite,    // Feuerpfeil trifft
	IceHit,        // Eispfeil trifft
	Explode,       // Sprengpfeil
	Switch,        // Pfeilart gewechselt
	GunShot,       // Gewehrschuss
	MagOut,        // Magazin fällt heraus
	MagIn,         // neues Magazin rastet ein
	Bolt,          // Verschluss wird durchgeladen
	Shell,         // Hülse klirrt auf den Boden
	Count
};

namespace LASfxNames
{
	inline const TCHAR* Name(ELASfx Sfx)
	{
		switch (Sfx)
		{
		case ELASfx::Draw: return TEXT("Draw");
		case ELASfx::Nock: return TEXT("Nock");
		case ELASfx::StageTick: return TEXT("StageTick");
		case ELASfx::StageFull: return TEXT("StageFull");
		case ELASfx::ReleaseLight: return TEXT("ReleaseLight");
		case ELASfx::ReleaseFull: return TEXT("ReleaseFull");
		case ELASfx::Whoosh: return TEXT("Whoosh");
		case ELASfx::HitFlesh: return TEXT("HitFlesh");
		case ELASfx::HitHead: return TEXT("HitHead");
		case ELASfx::HitKill: return TEXT("HitKill");
		case ELASfx::HitWood: return TEXT("HitWood");
		case ELASfx::StickGround: return TEXT("StickGround");
		case ELASfx::KoboldHurt: return TEXT("KoboldHurt");
		case ELASfx::KoboldDie: return TEXT("KoboldDie");
		case ELASfx::Empty: return TEXT("Empty");
		case ELASfx::FireIgnite: return TEXT("FireIgnite");
		case ELASfx::IceHit: return TEXT("IceHit");
		case ELASfx::Explode: return TEXT("Explode");
		case ELASfx::Switch: return TEXT("Switch");
		case ELASfx::GunShot: return TEXT("GunShot");
		case ELASfx::MagOut: return TEXT("MagOut");
		case ELASfx::MagIn: return TEXT("MagIn");
		case ELASfx::Bolt: return TEXT("Bolt");
		case ELASfx::Shell: return TEXT("Shell");
		default: return TEXT("");
		}
	}

	/** Asset-Pfad eines Sounds. */
	inline FString Path(ELASfx Sfx)
	{
		return FString::Printf(TEXT("/Game/LastArrow/Audio/SW_LA_%s.SW_LA_%s"), Name(Sfx), Name(Sfx));
	}
}

/**
 * Spielt Soundeffekte ab. Sounds werden beim ersten Gebrauch geladen und gemerkt; fehlt ein Asset (vor LABuildBowFx),
 * bleibt es stumm. Positionssounds bekommen eine eigene Dämpfung.
 */
UCLASS()
class LASTARROW_API ULASfxSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Ohne Weltposition (der eigene Bogen, Anzeigen). */
	static void Play2D(const UObject* WorldContext, ELASfx Sfx, float Volume = 1.f, float Pitch = 1.f);
	/** An einer Stelle in der Welt (Treffer, Pfeilflug, Kobolde). */
	static void PlayAt(const UObject* WorldContext, ELASfx Sfx, const FVector& Location, float Volume = 1.f, float Pitch = 1.f);
	/** Wie Play2D, aber mit Handle zum späteren Abbrechen (Spann-Knarren). */
	static UAudioComponent* Play2DHandle(const UObject* WorldContext, ELASfx Sfx, float Volume = 1.f, float Pitch = 1.f);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	USoundBase* Get(ELASfx Sfx);
	static ULASfxSubsystem* Find(const UObject* WorldContext);

	UPROPERTY(Transient) TMap<uint8, TObjectPtr<USoundBase>> Cache;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Attenuation;
	TSet<uint8> Missing;
};
