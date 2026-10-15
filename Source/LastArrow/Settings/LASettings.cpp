#include "Settings/LASettings.h"
#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "Settings/LAKeys.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	const TCHAR* Section = TEXT("LastArrow.Settings");
	const FLASettings GDefaultSettings;
}

void ULASettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Load();
	Commit(false);
}

const FLASettings& ULASettingsSubsystem::Get(const UObject* WorldContext)
{
	const ULASettingsSubsystem* Self = Find(WorldContext);
	return Self ? Self->Current : GDefaultSettings;
}

ULASettingsSubsystem* ULASettingsSubsystem::Find(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<ULASettingsSubsystem>() : nullptr;
}

void ULASettingsSubsystem::Commit(bool bSave)
{
	Current.Sanitize();
	FApp::SetVolumeMultiplier(Current.MasterVolume);   // Welt- und Effektklänge; die Musik läuft als UI-Klang und rechnet die Gesamtlautstärke selbst ein (LAMusic)
	OnCommitted.Broadcast();
	if (bSave)
	{
		Save();
	}
}

void ULASettingsSubsystem::ResetToDefaults()
{
	Current = FLASettings();
	++KeyRevision;
	Commit(true);
}

void ULASettingsSubsystem::SetKey(FName Action, const FKey& Key)
{
	if (Key.IsValid())
	{
		Current.KeyOverrides.Add(Action, Key);
	}
	else
	{
		Current.KeyOverrides.Remove(Action);
	}
	++KeyRevision;
	Commit(true);
}

void ULASettingsSubsystem::Load()
{
	if (!GConfig)
	{
		return;
	}
	const FString& Ini = GGameUserSettingsIni;
	GConfig->GetFloat(Section, TEXT("MasterVolume"), Current.MasterVolume, Ini);
	GConfig->GetFloat(Section, TEXT("SfxVolume"), Current.SfxVolume, Ini);
	GConfig->GetFloat(Section, TEXT("MusicVolume"), Current.MusicVolume, Ini);
	GConfig->GetFloat(Section, TEXT("Fov"), Current.Fov, Ini);
	GConfig->GetFloat(Section, TEXT("MouseSensitivity"), Current.MouseSensitivity, Ini);
	GConfig->GetFloat(Section, TEXT("AimSensitivity"), Current.AimSensitivity, Ini);
	GConfig->GetBool(Section, TEXT("InvertY"), Current.bInvertY, Ini);
	GConfig->GetBool(Section, TEXT("AimToggle"), Current.bAimToggle, Ini);
	GConfig->GetBool(Section, TEXT("SprintToggle"), Current.bSprintToggle, Ini);
	GConfig->GetBool(Section, TEXT("Crosshair"), Current.bCrosshair, Ini);
	GConfig->GetBool(Section, TEXT("DamageNumbers"), Current.bDamageNumbers, Ini);
	GConfig->GetBool(Section, TEXT("MotionBlur"), Current.bMotionBlur, Ini);
	for (const LAKeys::FAction& Action : LAKeys::All())
	{
		FString Value;
		if (GConfig->GetString(Section, *(FString(TEXT("Key_")) + Action.Id.ToString()), Value, Ini) && !Value.IsEmpty())
		{
			Current.KeyOverrides.Add(Action.Id, FKey(*Value));
		}
	}
	Current.Sanitize();
}

void ULASettingsSubsystem::Save() const
{
	if (!GConfig)
	{
		return;
	}
	const FString& Ini = GGameUserSettingsIni;
	GConfig->SetFloat(Section, TEXT("MasterVolume"), Current.MasterVolume, Ini);
	GConfig->SetFloat(Section, TEXT("SfxVolume"), Current.SfxVolume, Ini);
	GConfig->SetFloat(Section, TEXT("MusicVolume"), Current.MusicVolume, Ini);
	GConfig->SetFloat(Section, TEXT("Fov"), Current.Fov, Ini);
	GConfig->SetFloat(Section, TEXT("MouseSensitivity"), Current.MouseSensitivity, Ini);
	GConfig->SetFloat(Section, TEXT("AimSensitivity"), Current.AimSensitivity, Ini);
	GConfig->SetBool(Section, TEXT("InvertY"), Current.bInvertY, Ini);
	GConfig->SetBool(Section, TEXT("AimToggle"), Current.bAimToggle, Ini);
	GConfig->SetBool(Section, TEXT("SprintToggle"), Current.bSprintToggle, Ini);
	GConfig->SetBool(Section, TEXT("Crosshair"), Current.bCrosshair, Ini);
	GConfig->SetBool(Section, TEXT("DamageNumbers"), Current.bDamageNumbers, Ini);
	GConfig->SetBool(Section, TEXT("MotionBlur"), Current.bMotionBlur, Ini);
	for (const LAKeys::FAction& Action : LAKeys::All())
	{
		const FKey* Key = Current.KeyOverrides.Find(Action.Id);
		GConfig->SetString(Section, *(FString(TEXT("Key_")) + Action.Id.ToString()), Key ? *Key->ToString() : TEXT(""), Ini);
	}
	GConfig->Flush(false, Ini);
}
