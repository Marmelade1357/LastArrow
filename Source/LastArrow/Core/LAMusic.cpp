#include "Core/LAMusic.h"
#include "Components/AudioComponent.h"
#include "Core/LAGameState.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Run/LARunTypes.h"
#include "Settings/LASettings.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float FadeTime = 2.f;
	constexpr float BaseLevel = 0.55f;   // Musik bleibt hinter den Effekten

	const TCHAR* NameOf(ELAMusicTrack Track)
	{
		switch (Track)
		{
		case ELAMusicTrack::Menu: return TEXT("Menu");
		case ELAMusicTrack::Prep: return TEXT("Prep");
		case ELAMusicTrack::Wave: return TEXT("Wave");
		default: return TEXT("");
		}
	}
}

bool ULAMusicSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void ULAMusicSubsystem::Deinitialize()
{
	for (UAudioComponent* Component : { Player.Get(), Fading.Get() })
	{
		if (Component)
		{
			Component->Stop();
		}
	}
	Super::Deinitialize();
}

USoundBase* ULAMusicSubsystem::Load(ELAMusicTrack Track)
{
	const uint8 Key = uint8(Track);
	if (const TObjectPtr<USoundBase>* Found = Cache.Find(Key))
	{
		return Found->Get();
	}
	const FString Path = FString::Printf(TEXT("/Game/LastArrow/Audio/SW_LA_Music_%s.SW_LA_Music_%s"), NameOf(Track), NameOf(Track));
	USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_Quiet | LOAD_NoWarn);
	Cache.Add(Key, Sound);   // auch ein Fehlen merken
	return Sound;
}

void ULAMusicSubsystem::Switch(ELAMusicTrack Wanted)
{
	Current = Wanted;
	if (Fading)
	{
		Fading->Stop();
		Fading = nullptr;
	}
	if (Player)
	{
		Player->FadeOut(FadeTime, 0.f);
		Fading = Player;
		Player = nullptr;
	}
	if (USoundBase* Sound = Load(Wanted))
	{
		Player = UGameplayStatics::SpawnSound2D(GetWorld(), Sound, 0.f, 1.f, 0.f, nullptr, false, false);
		if (Player)
		{
			Player->bIsUISound = true;   // läuft auch im Pausenmenü weiter
			Player->FadeIn(FadeTime, BaseLevel * ULASettingsSubsystem::Get(this).MusicVolume * ULASettingsSubsystem::Get(this).MasterVolume);
		}
	}
}

void ULAMusicSubsystem::Tick(float DeltaTime)
{
	const UWorld* World = GetWorld();
	const ALAGameState* State = World ? World->GetGameState<ALAGameState>() : nullptr;
	if (!State)
	{
		return;
	}
	const ELAMusicTrack Wanted = LAMusicMath::Choose(State->IsMenuOpen(), State->GetRunPhase() == ELARunPhase::Wave);
	if (Wanted != Current)
	{
		Switch(Wanted);
	}
	if (Player && Player->IsPlaying())
	{
		// Lautstärkeregler wirkt sofort (nach der Einblendung)
		Player->SetVolumeMultiplier(BaseLevel * ULASettingsSubsystem::Get(this).MusicVolume * ULASettingsSubsystem::Get(this).MasterVolume);
	}
}
