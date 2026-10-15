#include "UI/LASettingsPanel.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Player/LAPlayerCharacter.h"
#include "Settings/LAKeys.h"
#include "Settings/LASettings.h"
#include "Widgets/SCompoundWidget.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor ButtonColor(0.35f, 0.45f, 0.65f, 1.f);
	const FLinearColor ActiveColor(0.95f, 0.7f, 0.15f, 1.f);
	const FLinearColor GoodColor(0.3f, 0.75f, 0.35f, 1.f);
	const FLinearColor BadColor(0.8f, 0.3f, 0.25f, 1.f);
	const FLinearColor SectionColor(0.35f, 0.22f, 0.05f, 1.f);
	const TCHAR* QualityNames[] = { TEXT("Niedrig"), TEXT("Mittel"), TEXT("Hoch"), TEXT("Episch") };

	const FButtonStyle& FlatStyle()
	{
		static const FButtonStyle Style = FButtonStyle()
			.SetNormal(FSlateColorBrush(FLinearColor(0.8f, 0.8f, 0.8f)))
			.SetHovered(FSlateColorBrush(FLinearColor(1.f, 1.f, 1.f)))
			.SetPressed(FSlateColorBrush(FLinearColor(0.55f, 0.55f, 0.55f)))
			.SetDisabled(FSlateColorBrush(FLinearColor(0.25f, 0.25f, 0.25f)))
			.SetNormalPadding(FMargin(0.f))
			.SetPressedPadding(FMargin(0.f, 1.f, 0.f, -1.f));
		return Style;
	}

	FSlateFontInfo Font(int32 Size, bool bBold = false)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}

	TSharedRef<SWidget> Text(const FString& Value, int32 Size = 14, FLinearColor Color = FLinearColor::White, bool bBold = false)
	{
		return SNew(STextBlock).Text(FText::FromString(Value)).Font(Font(Size, bBold)).ColorAndOpacity(Color);
	}

	TSharedRef<SWidget> Button(const FString& Label, TFunction<void()> OnClick, FLinearColor Color = ButtonColor, int32 Size = 14, bool bEnabled = true)
	{
		return SNew(SButton)
			.ButtonStyle(&FlatStyle())
			.IsEnabled(bEnabled)
			.ButtonColorAndOpacity(Color)
			.ContentPadding(FMargin(12.f, 5.f))
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(Font(Size, true)).ColorAndOpacity(FLinearColor::White)
			];
	}

	/** Feld, das nach einem Klick auf die nächste Taste (oder Maustaste) wartet; Esc bricht ab. */
	class SKeyCatcher : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SKeyCatcher) {}
			SLATE_ARGUMENT(FKey, Key)
			SLATE_ARGUMENT(TFunction<void(FKey)>, OnKey)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Key = InArgs._Key;
			OnKey = InArgs._OnKey;
			ChildSlot
			[
				SNew(SBox).WidthOverride(200.f)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
					.BorderBackgroundColor_Lambda([this]() { return bCapturing ? ActiveColor : FLinearColor(0.15f, 0.17f, 0.24f, 1.f); })
					.Padding(FMargin(10.f, 5.f))
					.HAlign(HAlign_Center)
					[
						SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(bCapturing ? FString(TEXT("Taste drücken …")) : Key.GetDisplayName().ToString()); })
						.Font(Font(13, true)).ColorAndOpacity(FLinearColor::White)
					]
				]
			];
		}

		virtual bool SupportsKeyboardFocus() const override { return true; }

		virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event) override
		{
			if (!bCapturing)
			{
				bCapturing = true;
				FSlateApplication::Get().SetKeyboardFocus(SharedThis(this));
				return FReply::Handled();
			}
			Finish(Event.GetEffectingButton());
			return FReply::Handled();
		}

		virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent& Event) override
		{
			if (!bCapturing)
			{
				return FReply::Unhandled();
			}
			if (Event.GetKey() == EKeys::Escape)
			{
				bCapturing = false;
			}
			else
			{
				Finish(Event.GetKey());
			}
			return FReply::Handled();
		}

		virtual void OnFocusLost(const FFocusEvent&) override { bCapturing = false; }

	private:
		void Finish(const FKey& Pressed)
		{
			bCapturing = false;
			if (OnKey)
			{
				OnKey(Pressed);
			}
		}

		FKey Key;
		TFunction<void(FKey)> OnKey;
		bool bCapturing = false;
	};

	/** Zustand der Seite; die Zeilen lesen und schreiben direkt in die Einstellungen, ein Neuaufbau zeigt den Zustand neu. */
	struct FPanel : TSharedFromThis<FPanel>
	{
		TWeakObjectPtr<ULASettingsSubsystem> Settings;
		TFunction<void()> Back;
		TSharedPtr<SBox> Body;
		TSharedPtr<SBox> Tabs;
		int32 Tab = 0;
		TWeakObjectPtr<ALAPlayerCharacter> Pawn;

		FLASettings& S() const { return Settings->Edit(); }
		void Live() const { if (Settings.IsValid()) { Settings->Commit(false); } }
		void Persist() const
		{
			if (Settings.IsValid()) { Settings->Commit(true); }
			if (UGameUserSettings* GS = UGameUserSettings::GetGameUserSettings()) { GS->SaveSettings(); }
		}

		void Refresh()
		{
			if (Body) { Body->SetContent(BuildTab()); }
			if (Tabs) { Tabs->SetContent(BuildTabBar()); }
		}

		TSharedRef<SWidget> Header(const FString& Title) const
		{
			return SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
				.BorderBackgroundColor(SectionColor)
				.Padding(FMargin(8.f, 4.f))
				[ Text(Title, 15, FLinearColor(1.f, 0.9f, 0.5f), true) ];
		}

		TSharedRef<SWidget> Row(const FString& Label, TSharedRef<SWidget> Widget) const
		{
			return SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(260.f)[ Text(Label, 14, FLinearColor(0.88f, 0.88f, 0.94f)) ] ]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ Widget ];
		}

		/**
		 * Regler wie ein gewöhnlicher Lautstärkeregler: Man klickt irgendwo auf die Leiste, der Griff springt dorthin, und man kann ihn ziehen.
		 * Rechts steht der Wert (bei bPercent als Prozent). Beim Loslassen wird gespeichert.
		 */
		TSharedRef<SWidget> Slider(float* Value, float Min, float Max, float Delta, int32 Digits = 2, bool bPercent = false)
		{
			TSharedRef<FPanel> Self = AsShared();
			const float Range = FMath::Max(Max - Min, UE_KINDA_SMALL_NUMBER);
			// Schlichter Regler: dünne helle Linie, kleiner eckiger Griff; die Prozentzahl steht links davor
			static const FSliderStyle Style = []()
			{
				auto Flat = [](const FLinearColor& Color, float Size)
				{
					FSlateColorBrush Brush(Color);
					Brush.ImageSize = FVector2f(Size, Size);
					return Brush;
				};
				return FSliderStyle()
					.SetBarThickness(2.f)
					.SetNormalBarImage(Flat(FLinearColor(0.92f, 0.92f, 0.92f), 2.f))
					.SetHoveredBarImage(Flat(FLinearColor::White, 2.f))
					.SetDisabledBarImage(Flat(FLinearColor(0.4f, 0.4f, 0.4f), 2.f))
					.SetNormalThumbImage(Flat(FLinearColor(0.78f, 0.78f, 0.78f), 14.f))
					.SetHoveredThumbImage(Flat(FLinearColor::White, 14.f))
					.SetDisabledThumbImage(Flat(FLinearColor(0.4f, 0.4f, 0.4f), 14.f));
			}();
			return SNew(SBox).WidthOverride(440.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 18.f, 0.f)
				[
					SNew(SBox).WidthOverride(64.f)
					[
						SNew(STextBlock)
						.Font(Font(16))
						.ColorAndOpacity(FLinearColor(0.95f, 0.95f, 0.95f))
						.Text_Lambda([Value, Digits, bPercent]()
						{
							if (bPercent)
							{
								return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(*Value * 100.f)));
							}
							return FText::FromString(FString::SanitizeFloat(*Value, Digits));
						})
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SSlider)
					.Value_Lambda([Value, Min, Range]() { return FMath::Clamp((*Value - Min) / Range, 0.f, 1.f); })
					.OnValueChanged_Lambda([Self, Value, Min, Range, Delta](float Normalized)
					{
						float V = Min + Normalized * Range;
						if (Delta > 0.f)
						{
							V = Min + FMath::RoundToFloat((V - Min) / Delta) * Delta;
						}
						*Value = V;
						Self->Live();
					})
					.OnMouseCaptureEnd_Lambda([Self]() { Self->Persist(); })
					.Style(&Style)
					.IndentHandle(false)
				]
			];
		}

		TSharedRef<SWidget> Toggle(bool* Value, const FString& Label)
		{
			TSharedRef<FPanel> Self = AsShared();
			return SNew(SCheckBox)
				.IsChecked_Lambda([Value]() { return *Value ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([Self, Value](ECheckBoxState State) { *Value = State == ECheckBoxState::Checked; Self->Persist(); })
				[ Text(Label, 14) ];
		}

		/** Reihe von Knöpfen, der aktive leuchtet. */
		TSharedRef<SWidget> Choice(const TArray<FString>& Labels, int32 Active, TFunction<void(int32)> Set)
		{
			TSharedRef<FPanel> Self = AsShared();
			TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox);
			for (int32 i = 0; i < Labels.Num(); ++i)
			{
				Box->AddSlot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)
				[
					Button(Labels[i], [Self, Set, i]() { Set(i); Self->Persist(); Self->Refresh(); }, i == Active ? ActiveColor : ButtonColor, 13)
				];
			}
			return Box;
		}

		TSharedRef<SWidget> QualityRow(const FString& Label, TFunction<int32()> Get, TFunction<void(int32)> Set)
		{
			TArray<FString> Names;
			for (const TCHAR* Name : QualityNames) { Names.Add(Name); }
			return Row(Label, Choice(Names, Get(), [Set](int32 Level)
			{
				Set(Level);
				if (UGameUserSettings* GS = UGameUserSettings::GetGameUserSettings()) { GS->ApplyNonResolutionSettings(); }
			}));
		}

		// ------------------------------------------------------------------------------------------------ Reiter

		TSharedRef<SWidget> BuildAudio()
		{
			TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
			Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[ Header(TEXT("LAUTSTÄRKE")) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Gesamt"), Slider(&S().MasterVolume, 0.f, 1.f, 0.01f, 2, true)) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Effekte (Bogen, Treffer, Kobolde)"), Slider(&S().SfxVolume, 0.f, 1.f, 0.01f, 2, true)) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Musik"), Slider(&S().MusicVolume, 0.f, 1.f, 0.01f, 2, true)) ];
			return Box;
		}

		TSharedRef<SWidget> BuildGraphics()
		{
			TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
			UGameUserSettings* GS = UGameUserSettings::GetGameUserSettings();
			if (!GS)
			{
				Box->AddSlot().AutoHeight()[ Text(TEXT("Keine Grafikeinstellungen verfügbar."), 14) ];
				return Box;
			}
			TSharedRef<FPanel> Self = AsShared();

			Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[ Header(TEXT("BILDSCHIRM")) ];
			if (GIsEditor)
			{
				Box->AddSlot().AutoHeight().Padding(8.f, 4.f)[ Text(TEXT("Fenstermodus und Auflösung lassen sich nur im eigenständigen Spiel ändern (nicht im Editor)."), 12, FLinearColor(0.9f, 0.7f, 0.4f)) ];
			}
			else
			{
				const EWindowMode::Type Mode = GS->GetFullscreenMode();
				const int32 ModeIndex = Mode == EWindowMode::Fullscreen ? 0 : (Mode == EWindowMode::WindowedFullscreen ? 1 : 2);
				Box->AddSlot().AutoHeight().Padding(8.f, 6.f)
				[
					Row(TEXT("Fenstermodus"), Choice({ TEXT("Vollbild"), TEXT("Rahmenlos"), TEXT("Fenster") }, ModeIndex, [](int32 Index)
					{
						if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
						{
							Settings->SetFullscreenMode(Index == 0 ? EWindowMode::Fullscreen : (Index == 1 ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed));
							Settings->ApplySettings(false);
						}
					}))
				];

				TArray<FIntPoint> Resolutions;
				UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
				if (Resolutions.Num() == 0)
				{
					Resolutions = { FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080), FIntPoint(2560, 1440), FIntPoint(3840, 2160) };
				}
				const FIntPoint Now = GS->GetScreenResolution();
				int32 Index = Resolutions.IndexOfByPredicate([Now](const FIntPoint& R) { return R == Now; });
				const int32 Count = Resolutions.Num();
				Box->AddSlot().AutoHeight().Padding(8.f, 6.f)
				[
					Row(TEXT("Auflösung"), SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()[ Button(TEXT("<"), [Self, Resolutions, Index, Count]()
						{
							const int32 Next = (FMath::Max(Index, 0) + Count - 1) % Count;
							if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
							{
								Settings->SetScreenResolution(Resolutions[Next]);
								Settings->ApplySettings(false);
							}
							Self->Refresh();
						}) ]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f)[ SNew(SBox).WidthOverride(140.f)[ Text(FString::Printf(TEXT("%d x %d"), Now.X, Now.Y), 15, FLinearColor::White, true) ] ]
						+ SHorizontalBox::Slot().AutoWidth()[ Button(TEXT(">"), [Self, Resolutions, Index, Count]()
						{
							const int32 Next = (FMath::Max(Index, -1) + 1) % Count;
							if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
							{
								Settings->SetScreenResolution(Resolutions[Next]);
								Settings->ApplySettings(false);
							}
							Self->Refresh();
						}) ])
				];
			}

			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)
			[
				Row(TEXT("Vertikale Synchronisation"), SNew(SCheckBox)
					.IsChecked_Lambda([]() { const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings(); return Settings && Settings->IsVSyncEnabled() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
					.OnCheckStateChanged_Lambda([Self](ECheckBoxState State)
					{
						if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
						{
							Settings->SetVSyncEnabled(State == ECheckBoxState::Checked);
							Settings->ApplySettings(false);
						}
						Self->Persist();
					})
					[ Text(TEXT("an"), 14) ])
			];

			static const float Limits[] = { 0.f, 30.f, 60.f, 90.f, 120.f, 144.f, 240.f };
			int32 LimitIndex = 0;
			for (int32 i = 0; i < UE_ARRAY_COUNT(Limits); ++i)
			{
				if (FMath::IsNearlyEqual(Limits[i], GS->GetFrameRateLimit(), 0.5f)) { LimitIndex = i; }
			}
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)
			[
				Row(TEXT("Bildrate begrenzen"), Choice({ TEXT("Aus"), TEXT("30"), TEXT("60"), TEXT("90"), TEXT("120"), TEXT("144"), TEXT("240") }, LimitIndex, [](int32 Index)
				{
					if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
					{
						Settings->SetFrameRateLimit(Limits[Index]);
						Settings->ApplyNonResolutionSettings();
					}
				}))
			];

			Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 6.f)[ Header(TEXT("QUALITÄT")) ];
			TArray<FString> Names;
			for (const TCHAR* Name : QualityNames) { Names.Add(Name); }
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)
			[
				Row(TEXT("Gesamt (stellt alles unten ein)"), Choice(Names, GS->GetOverallScalabilityLevel(), [](int32 Level)
				{
					if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
					{
						Settings->SetOverallScalabilityLevel(Level);
						Settings->ApplyNonResolutionSettings();
					}
				}))
			];

			struct FQuality { const TCHAR* Label; int32 (UGameUserSettings::*Get)() const; void (UGameUserSettings::*Set)(int32); };
			static const FQuality Qualities[] = {
				{ TEXT("Sichtweite"), &UGameUserSettings::GetViewDistanceQuality, &UGameUserSettings::SetViewDistanceQuality },
				{ TEXT("Schatten"), &UGameUserSettings::GetShadowQuality, &UGameUserSettings::SetShadowQuality },
				{ TEXT("Kantenglättung"), &UGameUserSettings::GetAntiAliasingQuality, &UGameUserSettings::SetAntiAliasingQuality },
				{ TEXT("Texturen"), &UGameUserSettings::GetTextureQuality, &UGameUserSettings::SetTextureQuality },
				{ TEXT("Effekte"), &UGameUserSettings::GetVisualEffectQuality, &UGameUserSettings::SetVisualEffectQuality },
				{ TEXT("Nachbearbeitung"), &UGameUserSettings::GetPostProcessingQuality, &UGameUserSettings::SetPostProcessingQuality },
				{ TEXT("Globale Beleuchtung"), &UGameUserSettings::GetGlobalIlluminationQuality, &UGameUserSettings::SetGlobalIlluminationQuality },
				{ TEXT("Spiegelungen"), &UGameUserSettings::GetReflectionQuality, &UGameUserSettings::SetReflectionQuality },
				{ TEXT("Vegetation"), &UGameUserSettings::GetFoliageQuality, &UGameUserSettings::SetFoliageQuality },
			};
			for (const FQuality& Quality : Qualities)
			{
				const int32 Current = (GS->*Quality.Get)();
				auto Set = Quality.Set;
				Box->AddSlot().AutoHeight().Padding(8.f, 3.f)
				[
					QualityRow(Quality.Label, [Current]() { return Current; }, [Set](int32 Level)
					{
						if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings()) { (Settings->*Set)(Level); }
					})
				];
			}
			return Box;
		}

		TSharedRef<SWidget> BuildControls()
		{
			TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
			Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[ Header(TEXT("SICHT")) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Blickfeld (Grad)"), Slider(&S().Fov, FLASettings::MinFov, FLASettings::MaxFov, 1.f, 0)) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Bewegungsunschärfe"), Toggle(&S().bMotionBlur, TEXT("an"))) ];
			Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 6.f)[ Header(TEXT("MAUS")) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Empfindlichkeit"), Slider(&S().MouseSensitivity, FLASettings::MinSensitivity, FLASettings::MaxSensitivity, 0.05f)) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Empfindlichkeit beim Zielen"), Slider(&S().AimSensitivity, FLASettings::MinSensitivity, FLASettings::MaxSensitivity, 0.05f)) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Hoch und runter umkehren"), Toggle(&S().bInvertY, TEXT("umgekehrt"))) ];
			Box->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 6.f)[ Header(TEXT("TASTEN")) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Zielen"), Toggle(&S().bAimToggle, TEXT("per Tastendruck an und aus (statt halten)"))) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Sprinten"), Toggle(&S().bSprintToggle, TEXT("per Tastendruck an und aus (statt halten)"))) ];
			return Box;
		}

		TSharedRef<SWidget> BuildDisplay()
		{
			TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
			Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[ Header(TEXT("ANZEIGE")) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Fadenkreuz"), Toggle(&S().bCrosshair, TEXT("anzeigen"))) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Row(TEXT("Schadenszahlen"), Toggle(&S().bDamageNumbers, TEXT("anzeigen"))) ];
			Box->AddSlot().AutoHeight().Padding(8.f, 14.f, 8.f, 0.f)[ Text(TEXT("Die Zielhilfe (Flugbahn, Vorhalt) schaltest du im Spiel mit G durch."), 12, FLinearColor(0.7f, 0.7f, 0.8f)) ];
			return Box;
		}

		TSharedRef<SWidget> BuildKeys()
		{
			TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
			TSharedRef<FPanel> Self = AsShared();
			Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[ Header(TEXT("TASTENBELEGUNG")) ];
			const ALAPlayerCharacter* Player = Pawn.Get();
			if (!Player)
			{
				Box->AddSlot().AutoHeight().Padding(8.f, 6.f)[ Text(TEXT("Die Tasten lassen sich im Spiel (Pausenmenü) ändern."), 14, FLinearColor(0.9f, 0.7f, 0.4f)) ];
				return Box;
			}
			Box->AddSlot().AutoHeight().Padding(8.f, 2.f, 8.f, 8.f)[ SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(TEXT("Klick auf eine Taste, dann die neue Taste oder Maustaste drücken. Esc bricht ab. Bewegung (WASD) und Esc sind fest."))).Font(Font(12)).ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.8f)) ];
			for (const LAKeys::FAction& Action : LAKeys::All())
			{
				const FName Id = Action.Id;
				const bool bCustom = S().KeyOverrides.Contains(Id);
				Box->AddSlot().AutoHeight().Padding(8.f, 3.f)
				[
					Row(Action.Label, SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SKeyCatcher).Key(Player->GetBoundKey(Id)).OnKey([Self, Id](FKey Pressed)
							{
								const ALAPlayerCharacter* Current = Self->Pawn.Get();
								if (!Current || !Self->Settings.IsValid())
								{
									return;
								}
								const FKey Old = Current->GetBoundKey(Id);
								// Belegt schon eine andere Aktion die Taste? Dann tauschen die beiden
								for (const LAKeys::FAction& Other : LAKeys::All())
								{
									if (Other.Id != Id && Current->GetBoundKey(Other.Id) == Pressed)
									{
										Self->Settings->SetKey(Other.Id, Old);
									}
								}
								Self->Settings->SetKey(Id, Pressed);
								Self->Refresh();
							})
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f)
						[
							Button(TEXT("Standard"), [Self, Id]() { if (Self->Settings.IsValid()) { Self->Settings->SetKey(Id, FKey()); } Self->Refresh(); }, ButtonColor, 12, bCustom)
						])
				];
			}
			return Box;
		}

		TSharedRef<SWidget> BuildTab()
		{
			switch (Tab)
			{
			case 0: return BuildAudio();
			case 1: return BuildGraphics();
			case 2: return BuildControls();
			case 3: return BuildDisplay();
			default: return BuildKeys();
			}
		}

		TSharedRef<SWidget> BuildTabBar()
		{
			TSharedRef<FPanel> Self = AsShared();
			static const TCHAR* Names[] = { TEXT("Ton"), TEXT("Grafik"), TEXT("Sicht und Steuerung"), TEXT("Anzeige"), TEXT("Tasten") };
			TSharedRef<SHorizontalBox> Bar = SNew(SHorizontalBox);
			for (int32 i = 0; i < 5; ++i)
			{
				Bar->AddSlot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)
				[
					Button(Names[i], [Self, i]() { Self->Tab = i; Self->Refresh(); }, i == Tab ? ActiveColor : ButtonColor, 16)
				];
			}
			return Bar;
		}
	};
}

TSharedRef<SWidget> LASettingsPanel::Build(UGameInstance* GameInstance, TFunction<void()> OnBack, int32 StartTab)
{
	TSharedRef<FPanel> Panel = MakeShared<FPanel>();
	Panel->Settings = GameInstance ? GameInstance->GetSubsystem<ULASettingsSubsystem>() : nullptr;
	Panel->Back = OnBack;
	Panel->Tab = FMath::Clamp(StartTab, 0, 4);
	if (const APlayerController* PC = GameInstance ? GameInstance->GetFirstLocalPlayerController() : nullptr)
	{
		Panel->Pawn = Cast<ALAPlayerCharacter>(PC->GetPawn());
	}
	Panel->Body = SNew(SBox);
	Panel->Tabs = SNew(SBox);
	if (Panel->Settings.IsValid())
	{
		Panel->Refresh();
	}
	else
	{
		Panel->Body->SetContent(Text(TEXT("Einstellungen sind hier nicht verfügbar."), 16));
	}

	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.02f, 0.01f, 0.05f, 0.82f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
		[
			SNew(SBox).WidthOverride(840.f).MaxDesiredHeight(900.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)[ Text(TEXT("EINSTELLUNGEN"), 34, FLinearColor(1.f, 0.85f, 0.25f), true) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)[ Panel->Tabs.ToSharedRef() ]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SScrollBox)
					+ SScrollBox::Slot()[ Panel->Body.ToSharedRef() ]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[ Button(TEXT("Zurück"), [Panel]() { Panel->Persist(); if (Panel->Back) { Panel->Back(); } }, ButtonColor, 20) ]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						Button(TEXT("Alles auf Standard"), [Panel]()
						{
							if (Panel->Settings.IsValid()) { Panel->Settings->ResetToDefaults(); }
							Panel->Refresh();
						}, BadColor, 16)
					]
				]
			]
		];
}
