#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LAMusic.generated.h"

class UAudioComponent;
class USoundBase;

/** Welche Musik gerade passt (reine Wahl, für Tests). */
enum class ELAMusicTrack : uint8
{
	None,
	Menu,   // Hauptmenü
	Prep,   // Pause zwischen den Wellen, Händler, Belohnung
	Wave,   // Welle läuft
};

namespace LAMusicMath
{
	inline ELAMusicTrack Choose(bool bMenuOpen, bool bWaveRunning)
	{
		return bMenuOpen ? ELAMusicTrack::Menu : (bWaveRunning ? ELAMusicTrack::Wave : ELAMusicTrack::Prep);
	}
}

/**
 * Spielt die Musik (Architektur 8.17): je nach Lage Menü-, Vorbereitungs- oder Wellenstück als Schleife und blendet beim
 * Wechsel weich über. Lautstärke aus den Einstellungen. Fehlen die Sounddateien (vor LABuildBowFx), bleibt es still.
 */
UCLASS()
class LASTARROW_API ULAMusicSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickableWhenPaused() const override { return true; }   // Lautstärke muss auch im Pausenmenü sofort wirken
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(ULAMusicSubsystem, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

private:
	void Switch(ELAMusicTrack Wanted);
	USoundBase* Load(ELAMusicTrack Track);

	ELAMusicTrack Current = ELAMusicTrack::None;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Player;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Fading;
	UPROPERTY(Transient) TMap<uint8, TObjectPtr<USoundBase>> Cache;
};
