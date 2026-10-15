#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LASettings.generated.h"

/** Persönliche Einstellungen des Spielers (Architektur 8.16): Ton, Blick, Steuerung, Anzeige. Grafik liegt in UGameUserSettings. */
struct FLASettings
{
	float MasterVolume = 1.f;
	float SfxVolume = 1.f;
	float MusicVolume = 0.7f;
	float Fov = 90.f;                 // Grundblickfeld; Zielen und Spannen werden im gleichen Verhältnis mitgeführt
	float MouseSensitivity = 1.f;
	float AimSensitivity = 1.f;       // Faktor auf die Zielempfindlichkeit der Figur
	bool bInvertY = false;
	bool bAimToggle = false;          // Zielen per Tastendruck an/aus statt halten
	bool bSprintToggle = false;
	bool bCrosshair = true;
	bool bDamageNumbers = true;
	bool bMotionBlur = true;
	/** Eigene Tasten je Aktion (LAKeys); fehlt ein Eintrag, gilt die Standardtaste. */
	TMap<FName, FKey> KeyOverrides;

	static constexpr float MinFov = 70.f;
	static constexpr float MaxFov = 110.f;
	static constexpr float MinSensitivity = 0.1f;
	static constexpr float MaxSensitivity = 3.f;

	/** Unsinnige Werte (kaputte Datei, Eingabe) auf den erlaubten Bereich ziehen. */
	void Sanitize()
	{
		MasterVolume = FMath::Clamp(MasterVolume, 0.f, 1.f);
		SfxVolume = FMath::Clamp(SfxVolume, 0.f, 1.f);
		MusicVolume = FMath::Clamp(MusicVolume, 0.f, 1.f);
		for (auto It = KeyOverrides.CreateIterator(); It; ++It)
		{
			if (!It.Value().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		Fov = FMath::Clamp(Fov, MinFov, MaxFov);
		MouseSensitivity = FMath::Clamp(MouseSensitivity, MinSensitivity, MaxSensitivity);
		AimSensitivity = FMath::Clamp(AimSensitivity, MinSensitivity, MaxSensitivity);
	}
};

namespace LASettingsMath
{
	/** Blickfeld einer Stufe (Zielen, Standard) passend zum gewählten Grundblickfeld; der Entwurf der Figur bleibt das Verhältnis. */
	inline float ScaleFov(float DesignFov, float DesignBase, float ChosenBase)
	{
		return DesignBase > 1.f ? DesignFov * (ChosenBase / DesignBase) : DesignFov;
	}
}

/**
 * Hält die Einstellungen des Spielers in der GameInstance, lädt und speichert sie (GameUserSettings.ini, Abschnitt
 * "LastArrow.Settings") und wendet Lautstärke an. Ohne Instanz (Tests) liefert Get() die Standardwerte.
 */
UCLASS()
class LASTARROW_API ULASettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Aktuelle Einstellungen (Standardwerte, wenn es keine Instanz gibt). */
	static const FLASettings& Get(const UObject* WorldContext);
	static ULASettingsSubsystem* Find(const UObject* WorldContext);

	FLASettings& Edit() { return Current; }
	/** Nach Änderungen: bereinigen und wirken lassen; bSave schreibt zusätzlich in die Datei. */
	void Commit(bool bSave);
	/** Wird nach jedem Commit gesendet: Kamera, Musik usw. übernehmen die Werte sofort (auch im Pausen- und Hauptmenü). */
	FSimpleMulticastDelegate OnCommitted;
	void ResetToDefaults();
	/** Taste einer Aktion festlegen (leere Taste = Standard); erhöht KeyRevision, damit die Spielfigur neu bindet. */
	void SetKey(FName Action, const FKey& Key);
	int32 GetKeyRevision() const { return KeyRevision; }

	void Load();
	void Save() const;

private:
	FLASettings Current;
	int32 KeyRevision = 0;
};
