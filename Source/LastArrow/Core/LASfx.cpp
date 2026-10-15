#include "Core/LASfx.h"
#include "Settings/LASettings.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

bool ULASfxSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

ULASfxSubsystem* ULASfxSubsystem::Find(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<ULASfxSubsystem>() : nullptr;
}

USoundBase* ULASfxSubsystem::Get(ELASfx Sfx)
{
	const uint8 Key = uint8(Sfx);
	if (const TObjectPtr<USoundBase>* Found = Cache.Find(Key))
	{
		return Found->Get();
	}
	if (Missing.Contains(Key))
	{
		return nullptr;
	}
	USoundBase* Sound = LoadObject<USoundBase>(nullptr, *LASfxNames::Path(Sfx), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Sound)
	{
		Missing.Add(Key);   // fehlt das Asset, nicht jedes Mal neu suchen
		return nullptr;
	}
	Cache.Add(Key, Sound);
	return Sound;
}

void ULASfxSubsystem::Play2D(const UObject* WorldContext, ELASfx Sfx, float Volume, float Pitch)
{
	Play2DHandle(WorldContext, Sfx, Volume, Pitch);
}

UAudioComponent* ULASfxSubsystem::Play2DHandle(const UObject* WorldContext, ELASfx Sfx, float Volume, float Pitch)
{
	ULASfxSubsystem* Self = Find(WorldContext);
	USoundBase* Sound = Self ? Self->Get(Sfx) : nullptr;
	if (!Sound)
	{
		return nullptr;
	}
	return UGameplayStatics::SpawnSound2D(WorldContext, Sound, Volume * ULASettingsSubsystem::Get(WorldContext).SfxVolume, Pitch);
}

void ULASfxSubsystem::PlayAt(const UObject* WorldContext, ELASfx Sfx, const FVector& Location, float Volume, float Pitch)
{
	ULASfxSubsystem* Self = Find(WorldContext);
	USoundBase* Sound = Self ? Self->Get(Sfx) : nullptr;
	if (!Sound)
	{
		return;
	}
	if (!Self->Attenuation)
	{
		Self->Attenuation = NewObject<USoundAttenuation>(Self, NAME_None, RF_Transient);
		Self->Attenuation->Attenuation.bAttenuate = true;
		Self->Attenuation->Attenuation.bSpatialize = true;
		Self->Attenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		Self->Attenuation->Attenuation.AttenuationShapeExtents = FVector(600.0, 0.0, 0.0);   // volle Lautstärke bis 6 m
		Self->Attenuation->Attenuation.FalloffDistance = 5500.f;                              // danach über 55 m ausblenden
		Self->Attenuation->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::Linear;
	}
	UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, Volume * ULASettingsSubsystem::Get(WorldContext).SfxVolume, Pitch, 0.f, Self->Attenuation);
}
