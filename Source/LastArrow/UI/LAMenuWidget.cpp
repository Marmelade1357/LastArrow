#include "UI/LAMenuWidget.h"
#include "UI/LAUiInput.h"
#include "UI/LASettingsPanel.h"
#include "Characters/LACharacterLibrary.h"
#include "Core/LAGameState.h"
#include "Debug/LAShowcase.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"
#include "Arrows/LAArrowDefinition.h"
#include "Enemies/LAKoboldRigMath.h"
#include "Meta/LAMetaSubsystem.h"
#include "Meta/LAMetaTypes.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Player/LAPlayerCharacter.h"
#include "Run/LARunSave.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const TCHAR* GTemplates[] = { TEXT("Standard"), TEXT("Tank"), TEXT("Speed"), TEXT("Berserker"), TEXT("Shield"), TEXT("Healer"),
		TEXT("Archer"), TEXT("Thief"), TEXT("Explosive"), TEXT("Elite"), TEXT("King") };

	const FLinearColor PanelColor(0.02f, 0.02f, 0.04f, 0.92f);
	const FLinearColor SectionColor(0.35f, 0.22f, 0.05f, 1.f);
	const FLinearColor ButtonColor(0.35f, 0.45f, 0.65f, 1.f);
	const FLinearColor ActiveColor(0.95f, 0.7f, 0.15f, 1.f);
	const FLinearColor GoodColor(0.3f, 0.75f, 0.35f, 1.f);
	const FLinearColor BadColor(0.8f, 0.3f, 0.25f, 1.f);

	/** Flacher, farbiger Knopf: der Standardstil wäre dunkelgrau und würde jede Farbe abdunkeln. */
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

	TSharedRef<SWidget> Text(const FString& Value, int32 Size = 13, FLinearColor Color = FLinearColor::White, bool bBold = false)
	{
		return SNew(STextBlock).Text(FText::FromString(Value)).Font(Font(Size, bBold)).ColorAndOpacity(Color);
	}

	TSharedRef<SWidget> Button(const FString& Label, TFunction<void()> OnClick, FLinearColor Color = ButtonColor, int32 Size = 13, bool bEnabled = true)
	{
		return SNew(SButton)
			.ButtonStyle(&FlatStyle())
			.IsEnabled(bEnabled)
			.ButtonColorAndOpacity(Color)
			.ContentPadding(FMargin(10.f, 4.f))
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(Font(Size, true)).ColorAndOpacity(FLinearColor::White)
			];
	}

	TSharedRef<SWidget> Section(const FString& Title)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
			.BorderBackgroundColor(SectionColor)
			.Padding(FMargin(8.f, 4.f))
			[
				Text(Title, 14, FLinearColor(1.f, 0.9f, 0.5f), true)
			];
	}

	TSharedRef<SWidget> LabelRow(const FString& Label, TSharedRef<SWidget> Widget)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(200.f)[ Text(Label, 12, FLinearColor(0.85f, 0.85f, 0.9f)) ]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				Widget
			];
	}

	template <typename T>
	TSharedRef<SWidget> Spin(T* Value, T Min, T Max, T Delta, TFunction<void()> OnChange, int32 Digits = 2)
	{
		return SNew(SSpinBox<T>)
			.Value_Lambda([Value]() { return *Value; })
			.MinValue(Min).MaxValue(Max).MinSliderValue(Min).MaxSliderValue(Max)
			.Delta(Delta)
			.MaxFractionalDigits(Digits)
			.Font(Font(12))
			.OnValueChanged_Lambda([Value, OnChange](T V) { *Value = V; OnChange(); })
			.OnValueCommitted_Lambda([Value, OnChange](T V, ETextCommit::Type) { *Value = V; OnChange(); });
	}

	TSharedRef<SWidget> Vec3(FVector* V, double Min, double Max, double Delta, TFunction<void()> OnChange)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<double>(&V->X, Min, Max, Delta, OnChange) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<double>(&V->Y, Min, Max, Delta, OnChange) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<double>(&V->Z, Min, Max, Delta, OnChange) ];
	}

	TSharedRef<SWidget> Rot3(FRotator* R, TFunction<void()> OnChange)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<double>(&R->Pitch, -180.0, 180.0, 1.0, OnChange, 1) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<double>(&R->Yaw, -180.0, 180.0, 1.0, OnChange, 1) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<double>(&R->Roll, -180.0, 180.0, 1.0, OnChange, 1) ];
	}

	TSharedRef<SWidget> Check(const FString& Label, TFunction<bool()> Get, TFunction<void(bool)> Set)
	{
		return SNew(SCheckBox)
			.IsChecked_Lambda([Get]() { return Get() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Set](ECheckBoxState State) { Set(State == ECheckBoxState::Checked); })
			[
				Text(Label, 12)
			];
	}
}

TSharedRef<SWidget> ULAMenuWidget::RebuildWidget()
{
	SAssignNew(Content, SBox);
	if (bInBuilder)
	{
		Content->SetContent(BuildBuilder());
	}
	else
	{
		Content->SetContent(BuildMenu());
	}
	return Content.ToSharedRef();
}

void ULAMenuWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Content.Reset();
	Scroll.Reset();
}

void ULAMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetInputCaptured(true);
#if !UE_BUILD_SHIPPING
	// Entwicklung: -LABuilder[=Id] öffnet den Builder gleich (für Bilder), -LABuilderPhase=<Phase>, -LABuilderYaw=<Grad> (dreht nicht weiter)
	if (FString(FCommandLine::Get()).Contains(TEXT("-LABuilder")))
	{
		OpenBuilder();
	}
	if (FString(FCommandLine::Get()).Contains(TEXT("-LASettings")))
	{
		int32 Tab = 0;
		FParse::Value(FCommandLine::Get(), TEXT("LASettings="), Tab);
		ShowSettings(Tab);
	}
	if (FString(FCommandLine::Get()).Contains(TEXT("-LAAreas")))
	{
		ShowAreas();
	}
	// -LAStartArrowTest=<Pfeilname, z. B. Bleed>: leeres Profil ohne Speichern, kauft den Pfeil und wählt ihn als Start-Pfeil (für Bilder und Tests)
	FString TestArrow;
	if (FParse::Value(FCommandLine::Get(), TEXT("LAStartArrowTest="), TestArrow) && GetGameInstance())
	{
		if (ULAMetaSubsystem* Meta = GetGameInstance()->GetSubsystem<ULAMetaSubsystem>())
		{
			Meta->ResetProfile(false);
			Meta->AwardRun(100, 0, true);
			if (const ULAMetaCatalog* Catalog = Meta->GetCatalog())
			{
				for (const ULAMetaUpgradeDefinition* Upgrade : Catalog->Upgrades)
				{
					if (Upgrade && Upgrade->UnlocksArrow && Upgrade->UnlocksArrow->GetName().Contains(TestArrow))
					{
						Meta->Purchase(Upgrade);
						Meta->SetStartArrow(Upgrade->UnlocksArrow);
					}
				}
			}
		}
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("LATutorial")))
	{
		ShowTutorial();
	}
	if (FString(FCommandLine::Get()).Contains(TEXT("-LAUnlocks")))
	{
		ShowUnlocks();
	}
	// -LAMenuStart=<Sekunden>: drückt nach der Zeit selbst "Spiel starten" (Bildschirmfotos und Tests ohne Mausklick)
	float AutoStart = 0.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("LAMenuStart="), AutoStart) && GetWorld())
	{
		FTimerHandle Handle;
		GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]() { StartGame(); }), FMath::Max(AutoStart, 0.1f), false);
	}
#endif
}

void ULAMenuWidget::NativeDestruct()
{
	CloseBuilder();
	SetInputCaptured(false);
	Super::NativeDestruct();
}

void ULAMenuWidget::SetInputCaptured(bool bCaptured)
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (bCaptured)
		{
			LAUiInput::Acquire(PC, this);
		}
		else
		{
			LAUiInput::Release(PC, this);
		}
	}
}

ULACharacterLibrary* ULAMenuWidget::GetLibrary() const
{
	UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<ULACharacterLibrary>() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------- Menü

void ULAMenuWidget::ShowMenu()
{
	bInBuilder = false;
	if (Content)
	{
		Content->SetContent(BuildMenu());
	}
}

void ULAMenuWidget::ShowTutorial()
{
	bInBuilder = false;
	if (Content)
	{
		Content->SetContent(BuildTutorial());
	}
}

TSharedRef<SWidget> ULAMenuWidget::BuildTutorial()
{
	const FLinearColor Head(1.f, 0.85f, 0.3f);
	const FLinearColor Body(0.88f, 0.9f, 0.96f);
	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	auto Add = [&](const TCHAR* Title, const TCHAR* Info)
	{
		List->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 2.f)[ Text(Title, 18, Head, true) ];
		List->AddSlot().AutoHeight()[ SNew(STextBlock).Text(FText::FromString(Info)).Font(Font(14, false)).ColorAndOpacity(Body).AutoWrapText(true) ];
	};
	Add(TEXT("Ziel"),
		TEXT("Du verteidigst deine Burg gegen Wellen von Kobolden. Ein Run ist endlos: nach jedem Boss wächst die Burg. Fällt dein Herz auf 0, ist der Run vorbei. Mit den Scherben, die du sammelst, schaltest du neue Pfeile frei."));
	Add(TEXT("Steuerung"),
		TEXT("WASD laufen, Maus umsehen, Leertaste springen, Shift sprinten.\n"
			"Linke Maustaste: Bogen spannen und schießen. Antippen schießt sofort, Halten spannt für mehr Schaden und Reichweite.\n"
			"Rechte Maustaste: zielen. Tasten 1 bis 4, Q, E und Mausrad wechseln die Pfeilart. G schaltet die Zielhilfe um, Tab (halten) zeigt die Wertetafel.\n"
			"Esc oder P öffnet die Pause. Alle Tasten lassen sich in den Einstellungen ändern."));
	Add(TEXT("Ablauf einer Welle"),
		TEXT("Vor jeder Welle kannst du dich vorbereiten. Mit F startest du die nächste Welle, sobald du bereit bist. Die Kobolde laufen auf die Tore zu und greifen sie an. Halte sie auf, bevor die Tore fallen."));
	Add(TEXT("Karte nach jeder Welle"),
		TEXT("Nach jeder geschafften Welle wählst du eine von mehreren Karten, zum Beispiel einen neuen Pfeil, ein Upgrade oder eine Herz-Heilung. Wähle mit Bedacht: Dadurch bleibt jeder Run anders. Pro Karte darfst du einmal kostenlos neu würfeln."));
	Add(TEXT("Die Tore"),
		TEXT("Du kannst durch deine eigenen Tore hindurchlaufen. Kobolde müssen sie aufbrechen. Beschädigte oder zerstörte Tore reparierst du im Turmkommando gegen Gold. Oben links siehst du den Zustand aller Tore; blinkt eines rot, wird es gerade angegriffen."));
	Add(TEXT("Händler und Türme"),
		TEXT("Mit R öffnest du von überall in der Burg das Turmkommando. Dort kaufst und verbesserst du Türme für die Turmplätze. Türme schießen von allein, auch auf Vögel; du stellst ein, ob sie Boden- oder Luftziele zuerst bekämpfen. Gold bekommst du für besiegte Kobolde.\n"
			"Der Waffenhändler steht hinten in der Burg. Mit H am Stand kaufst, verbesserst und verkaufst du Waffen. Der Standardbogen bleibt dir immer; zwei weitere Waffen trägst du dazu und wechselst mit den Tasten 1 bis 3, Q, E oder dem Mausrad."));
	Add(TEXT("Gegner"),
		TEXT("Standard: der einfache Kobold, kommt in großer Zahl.\n"
			"Speed: schnell, aber zerbrechlich.\n"
			"Tank und Shield: halten viel aus, Schilde fangen Pfeile ab.\n"
			"Berserker und Elite: gefährliche Nahkämpfer.\n"
			"Archer: schießt aus der Ferne.\n"
			"Healer: heilt andere Kobolde, schalte ihn zuerst aus.\n"
			"Thief: stiehlt Gold und rennt davon.\n"
			"Explosive: explodiert an Toren und Türmen.\n"
			"King: ein Boss mit viel Leben; danach wächst deine Burg und das Gebiet wechselt.\n"
			"Beschwörer: ruft Verstärkung, schalte ihn früh aus.\n"
			"Tunnelgräber: gräbt sich vor dem Tor ein und taucht dahinter wieder auf; sei im Burghof bereit.\n"
			"Träger-Vögel tragen Kobolde über die Mauer. Schießt du den Vogel ab, stürzt der Kobold ab."));
	Add(TEXT("Gebiete und Eigenschaften"),
		TEXT("Nach jedem Boss wächst die Burg und das Gebiet wechselt: Wald, Sumpf, Frostland, Aschland, dann wieder von vorn. Jedes Gebiet hat eigene Kobolde und einen eigenen Boss.\n"
			"Ab dem zweiten Kapitel tragen manche Kobolde Eigenschaften, ihr Name steht über dem Kopf: Flink (schneller), Gepanzert (Körpertreffer richten weniger an, Kopftreffer fast voll), Zäh (heilt sich), Explosiv (beschädigt beim Tod Tore und Mauern), Behütet (heilt Kobolde in der Nähe). Sie geben mehr Gold.\n"
			"Im Turmkommando kannst du Gold in die Burg stecken: Herz heilen, Herz ausbauen und Tore verstärken."));
	Add(TEXT("Tipps"),
		TEXT("Kopfschüsse machen mehr Schaden. Feuer-, Eis- und Sprengpfeile haben besondere Wirkungen. Steckst du irgendwo fest, halte im Pausenmenü „Festgesessen?“ 5 Sekunden gedrückt: Das Spiel setzt dich dann zum Startpunkt zurück."));
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.02f, 0.01f, 0.05f, 0.8f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
		[
			SNew(SBox).WidthOverride(820.f).MaxDesiredHeight(900.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[ Text(TEXT("SO WIRD GESPIELT"), 34, FLinearColor(1.f, 0.85f, 0.25f), true) ]
				+ SVerticalBox::Slot().FillHeight(1.f)[ SNew(SScrollBox) + SScrollBox::Slot().Padding(0.f, 0.f, 12.f, 0.f)[ List ] ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)[ Button(TEXT("Zurück"), [this]() { ShowMenu(); }, ButtonColor, 20) ]
			]
		];
}

void ULAMenuWidget::ShowUnlocks()
{
	bInBuilder = false;
	if (Content)
	{
		Content->SetContent(BuildUnlocks());
	}
}

void ULAMenuWidget::ShowSettings(int32 Tab)
{
	bInBuilder = false;
	if (Content)
	{
		Content->SetContent(LASettingsPanel::Build(GetGameInstance(), [this]() { ShowMenu(); }, Tab));
	}
}

TSharedRef<SWidget> ULAMenuWidget::BuildUnlocks()
{
	ULAMetaSubsystem* Meta = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULAMetaSubsystem>() : nullptr;
	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	TSharedRef<SHorizontalBox> Starts = SNew(SHorizontalBox);
	int32 Shards = 0;
	if (Meta)
	{
		Shards = Meta->GetShards();
		if (const ULAMetaCatalog* Catalog = Meta->GetCatalog())
		{
			for (const ULAMetaUpgradeDefinition* Upgrade : Catalog->Upgrades)
			{
				if (!Upgrade || !Upgrade->UnlocksArrow)
				{
					continue;
				}
				const bool bOwned = Meta->GetLevel(Upgrade) > 0;
				const int32 Cost = Meta->GetNextCost(Upgrade);
				const bool bCanBuy = Meta->CanBuy(Upgrade);
				// Beschreibung des Pfeils selbst (was er im Kampf macht), nicht nur "schaltet frei"
				FString Info = Upgrade->UnlocksArrow->Description.ToString();
				if (Upgrade->UnlocksArrow->QuiverCost > 1)
				{
					Info += FString::Printf(TEXT(" Verbraucht %d Pfeile pro Schuss."), Upgrade->UnlocksArrow->QuiverCost);
				}
				const bool bIsStart = Meta->GetStartArrow() == Upgrade->UnlocksArrow;
				ULAArrowDefinition* ArrowDef = Upgrade->UnlocksArrow;
				List->AddSlot().AutoHeight().Padding(0.f, 4.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[ Text(Upgrade->DisplayName.ToString(), 18, bOwned ? FLinearColor(0.5f, 1.f, 0.6f) : FLinearColor::White, true) ]
						+ SVerticalBox::Slot().AutoHeight()[ SNew(STextBlock).Text(FText::FromString(Info)).Font(Font(13, false)).ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.85f)).AutoWrapText(true) ]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						bOwned ? StaticCastSharedRef<SWidget>(SNew(SVerticalBox)
								+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)[ Text(TEXT("freigeschaltet"), 15, FLinearColor(0.5f, 1.f, 0.6f), true) ]
								+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)[ Button(bIsStart ? TEXT("Start-Pfeil: ja") : TEXT("Als Start-Pfeil wählen"), [this, Meta, ArrowDef]() { Meta->SetStartArrow(ArrowDef); ShowUnlocks(); }, bIsStart ? ActiveColor : ButtonColor, 14) ])
							: Button(FString::Printf(TEXT("Freischalten  %d Scherben"), Cost), [this, Upgrade, Meta]() { Meta->Purchase(Upgrade); ShowUnlocks(); }, GoodColor, 15, bCanBuy)
					]
				];
			}
		}
		const ULAArrowDefinition* Chosen = Meta->GetStartArrow();
		Starts->AddSlot().AutoWidth().Padding(4.f, 0.f)[ Button(TEXT("Nur Basis-Pfeil"), [this, Meta]() { Meta->SetStartArrow(nullptr); ShowUnlocks(); }, Chosen ? ButtonColor : ActiveColor, 15) ];
		for (ULAArrowDefinition* Arrow : Meta->GetUnlockedStartArrows())
		{
			Starts->AddSlot().AutoWidth().Padding(4.f, 0.f)[ Button(Arrow->DisplayName.ToString(), [this, Meta, Arrow]() { Meta->SetStartArrow(Arrow); ShowUnlocks(); }, Chosen == Arrow ? ActiveColor : ButtonColor, 15) ];
		}
	}
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.02f, 0.01f, 0.05f, 0.7f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
		[
			SNew(SBox).WidthOverride(760.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[ Text(TEXT("FREISCHALTUNGEN"), 34, FLinearColor(1.f, 0.85f, 0.25f), true) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)[ SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("Scherben: %d   |   Freigeschaltete Pfeile können in deinen Runs als Belohnungskarte erscheinen. Zusätzlich kannst du einen davon als Start-Pfeil wählen: Er liegt dann in jedem neuen Run gleich im zweiten Köcher-Platz (Taste 2). Es gibt keine dauerhaften Werte-Boni."), Shards))).Font(Font(14, false)).ColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.95f)).AutoWrapText(true) ]
				+ SVerticalBox::Slot().AutoHeight()[ List ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 4.f)[ Text(TEXT("START-PFEIL (zusätzlich zum Basis-Pfeil)"), 18, FLinearColor(1.f, 0.85f, 0.3f), true) ]
				+ SVerticalBox::Slot().AutoHeight()[ Starts ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 20.f, 0.f, 0.f)[ Button(TEXT("Zurück"), [this]() { ShowMenu(); }, ButtonColor, 20) ]
			]
		];
}

void ULAMenuWidget::ShowAreas()
{
	bInBuilder = false;
	if (Content)
	{
		Content->SetContent(BuildAreas());
	}
}

TSharedRef<SWidget> ULAMenuWidget::BuildAreas()
{
	const bool bHost = GetWorld() && GetWorld()->GetNetMode() != NM_Client;
	TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
	const FLinearColor Tints[] = { FLinearColor(0.3f, 0.75f, 0.35f, 1.f), FLinearColor(0.35f, 0.62f, 0.5f, 1.f) };
	for (int32 i = 0; i < LAArea::MenuCount; ++i)
	{
		const ELAArea Area = ELAArea(i);
		Cards->AddSlot().FillWidth(1.f).Padding(8.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
			.BorderBackgroundColor(FLinearColor(0.05f, 0.06f, 0.1f, 0.95f))
			.Padding(FMargin(16.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)[ Text(LAArea::Name(Area), 24, Tints[i], true) ]
				+ SVerticalBox::Slot().FillHeight(1.f).Padding(0.f, 0.f, 0.f, 12.f)
				[
					SNew(STextBlock).AutoWrapText(true).Text(FText::FromString(LAArea::Description(Area))).Font(Font(14)).ColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.95f))
				]
				+ SVerticalBox::Slot().AutoHeight()[ Button(TEXT("Hier spielen"), [this, Area]() { StartGame(Area); }, Tints[i], 20, bHost) ]
			]
		];
	}
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.02f, 0.01f, 0.05f, 0.7f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
		[
			SNew(SBox).WidthOverride(900.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)[ Text(TEXT("GEBIET WÄHLEN"), 34, FLinearColor(1.f, 0.85f, 0.25f), true) ]
				+ SVerticalBox::Slot().AutoHeight()[ SNew(SBox).HeightOverride(240.f)[ Cards ] ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)[ Button(TEXT("Zurück"), [this]() { ShowMenu(); }, ButtonColor, 20) ]
			]
		];
}

void ULAMenuWidget::StartGame(ELAArea Area)
{
	if (ALAPlayerCharacter* Player = Cast<ALAPlayerCharacter>(GetOwningPlayerPawn()))
	{
		Player->Server_StartGame(int32(Area));
	}
}

TSharedRef<SWidget> ULAMenuWidget::BuildMenu()
{
	const bool bHost = GetWorld() && GetWorld()->GetNetMode() != NM_Client;
	const ULARunSave* Saved = ULARunSave::LoadSaved();
	const bool bHasSave = Saved != nullptr;
	FString BestLine;
	if (const ULAMetaSubsystem* BestMeta = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULAMetaSubsystem>() : nullptr)
	{
		if (const ULAMetaSave* BestSave = BestMeta->GetSave())
		{
			if (BestSave->BestChapter > 0)
			{
				BestLine = FString::Printf(TEXT("Bestleistung: Kapitel %d, Welle %d   |   meiste Abschüsse: %d"), BestSave->BestChapter, BestSave->BestWaves, BestSave->BestKills);
			}
		}
	}
	const FString ResumeLabel = Saved ? FString::Printf(TEXT("Run fortsetzen (Kapitel %d, Welle %d)"), Saved->Chapter, Saved->Wave) : FString(TEXT("Run fortsetzen (kein Speicherstand)"));
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.02f, 0.01f, 0.05f, 0.55f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
		[
			SNew(SBox).WidthOverride(520.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 4.f)[ Text(TEXT("LAST ARROW"), 44, FLinearColor(1.f, 0.85f, 0.25f), true) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, BestLine.IsEmpty() ? 36.f : 6.f)[ Text(TEXT("Verteidige das Schloss gegen die Kobolde"), 16, FLinearColor(0.85f, 0.85f, 0.95f)) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 30.f)[ Text(*BestLine, 15, FLinearColor(1.f, 0.85f, 0.3f)) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("Spiel starten"), [this]() { ShowAreas(); }, GoodColor, 24, bHost) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(ResumeLabel, [this]()
				{
					if (ALAPlayerCharacter* Player = Cast<ALAPlayerCharacter>(GetOwningPlayerPawn()))
					{
						Player->Server_ResumeRun();
					}
				}, FLinearColor(0.25f, 0.6f, 0.75f), 24, bHost && bHasSave) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("Freischaltungen und Start-Pfeil"), [this]() { ShowUnlocks(); }, FLinearColor(0.75f, 0.55f, 0.15f), 24) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("So wird gespielt"), [this]() { ShowTutorial(); }, FLinearColor(0.3f, 0.55f, 0.35f), 24) ]
				// Der Character Builder ist ein Entwicklungswerkzeug: im Editor sichtbar, im fertigen Spiel nicht
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ SNew(SBox).Visibility(GIsEditor ? EVisibility::Visible : EVisibility::Collapsed)[ Button(bHost ? TEXT("Character Builder") : TEXT("Character Builder (nur Host)"), [this]() { OpenBuilder(); }, ButtonColor, 24, bHost) ] ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("Einstellungen"), [this]() { ShowSettings(); }, ButtonColor, 24) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("Beenden"), [this]()
				{
					if (APlayerController* PC = GetOwningPlayer())
					{
						PC->ConsoleCommand(TEXT("quit"));
					}
				}, BadColor, 24) ]
			]
		];
}

// ---------------------------------------------------------------------------------------------------------------- Builder

void ULAMenuWidget::OpenBuilder()
{
	ULACharacterLibrary* Library = GetLibrary();
	UWorld* World = GetWorld();
	if (!Library || !World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	Library->Reload();

	if (!Stage.IsValid())
	{
		ALAShowcase* NewStage = World->SpawnActorDeferred<ALAShowcase>(ALAShowcase::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (NewStage)
		{
			NewStage->bBuilder = true;
			NewStage->FinishSpawning(FTransform::Identity);
		}
		Stage = NewStage;
	}

	FString Wanted;
	FParse::Value(FCommandLine::Get(), TEXT("LABuilder="), Wanted, false);
	if (const FLAKoboldRecipe* Found = Wanted.IsEmpty() ? nullptr : Library->Find(Wanted))
	{
		Edit = *Found;
		bHasEdit = true;
	}
	else if (Library->GetAll().Num() > 0)
	{
		Edit = Library->GetAll()[0];
		bHasEdit = true;
	}
	else
	{
		Edit = Library->MakeNew();
		bHasEdit = true;
		SaveCurrent();   // reserviert die Id und taucht gleich in der Liste auf
	}
	bInBuilder = true;
	StatusText.Reset();
	RebuildBuilder();
	PushPreview();

#if !UE_BUILD_SHIPPING
	if (Stage.IsValid())
	{
		FString PhaseName;
		if (FParse::Value(FCommandLine::Get(), TEXT("LABuilderPhase="), PhaseName, false))
		{
			static const TCHAR* Keys[] = { TEXT("Idle"), TEXT("Walk"), TEXT("Run"), TEXT("Attack"), TEXT("Loot"), TEXT("HitBody"), TEXT("HitHead"), TEXT("Frost"), TEXT("Fire"), TEXT("Death") };
			for (int32 i = 0; i < int32(ALAShowcase::EPhase::Count); ++i)
			{
				if (PhaseName.Equals(Keys[i], ESearchCase::IgnoreCase))
				{
					Stage->SetPhase(ALAShowcase::EPhase(i));
				}
			}
		}
		float ScrollTo = 0.f;
		if (FParse::Value(FCommandLine::Get(), TEXT("LABuilderScroll="), ScrollTo) && GetWorld())
		{
			FTimerHandle Handle;
			GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, ScrollTo]()
			{
				if (Scroll.IsValid())
				{
					Scroll->SetScrollOffset(ScrollTo);
				}
			}), 2.f, false);
		}
		float Yaw = 0.f;
		if (FParse::Value(FCommandLine::Get(), TEXT("LABuilderYaw="), Yaw))
		{
			Stage->OrbitAngle = Yaw;
			Stage->bAutoRotate = false;
		}
		// Nahaufnahmen: -LABuilderZoom=<Abstand, 1 = Standard> -LABuilderHeight=<cm> -LABuilderShift=<Anteil>
		FParse::Value(FCommandLine::Get(), TEXT("LABuilderZoom="), Stage->CameraZoom);
		FParse::Value(FCommandLine::Get(), TEXT("LABuilderHeight="), Stage->CameraHeight);
		FParse::Value(FCommandLine::Get(), TEXT("LABuilderShift="), Stage->StageShift);
	}
#endif
}

void ULAMenuWidget::CloseBuilder()
{
	if (bInBuilder && bHasEdit && bDirty)
	{
		SaveCurrent();
	}
	if (Stage.IsValid())
	{
		Stage->Destroy();
		Stage.Reset();
	}
}

void ULAMenuWidget::RebuildBuilder()
{
	if (!Content)
	{
		return;
	}
	const float Offset = Scroll.IsValid() ? Scroll->GetScrollOffset() : 0.f;
	Content->SetContent(BuildBuilder());
	if (Scroll.IsValid())
	{
		Scroll->SetScrollOffset(Offset);
	}
}

void ULAMenuWidget::PushPreview()
{
	if (Stage.IsValid() && bHasEdit)
	{
		Stage->SetBuilderRecipe(Edit);
	}
}

void ULAMenuWidget::Changed()
{
	bDirty = true;
	StatusText = TEXT("Ungespeichert");
	PushPreview();
}

bool ULAMenuWidget::SaveCurrent()
{
	ULACharacterLibrary* Library = GetLibrary();
	if (!Library || !bHasEdit)
	{
		return false;
	}
	const bool bOk = Library->Save(Edit);
	bDirty = !bOk;
	StatusText = bOk ? TEXT("Gespeichert") : TEXT("Speichern fehlgeschlagen");
	return bOk;
}

void ULAMenuWidget::SelectRecipe(const FString& Id)
{
	ULACharacterLibrary* Library = GetLibrary();
	if (!Library)
	{
		return;
	}
	if (bDirty)
	{
		SaveCurrent();
	}
	if (const FLAKoboldRecipe* Found = Library->Find(Id))
	{
		Edit = *Found;
		bHasEdit = true;
		bDirty = false;
		bConfirmDelete = false;
		StatusText.Reset();
		RebuildBuilder();
		PushPreview();
	}
}

void ULAMenuWidget::NewRecipe()
{
	ULACharacterLibrary* Library = GetLibrary();
	if (!Library)
	{
		return;
	}
	if (bDirty)
	{
		SaveCurrent();
	}
	Edit = Library->MakeNew(Edit.Template.IsEmpty() ? TEXT("Standard") : Edit.Template);
	bHasEdit = true;
	SaveCurrent();   // reserviert die Id, damit die nächste neue Vorlage eine andere bekommt
	bConfirmDelete = false;
	RebuildBuilder();
	PushPreview();
}

void ULAMenuWidget::DuplicateRecipe()
{
	ULACharacterLibrary* Library = GetLibrary();
	if (!Library || !bHasEdit)
	{
		return;
	}
	if (bDirty)
	{
		SaveCurrent();
	}
	FLAKoboldRecipe Copy = Edit;
	const FLAKoboldRecipe Fresh = Library->MakeNew();
	Copy.Id = Fresh.Id;
	Copy.DisplayName = Edit.DisplayName + TEXT(" (Kopie)");
	Edit = Copy;
	SaveCurrent();
	bConfirmDelete = false;
	RebuildBuilder();
	PushPreview();
}

void ULAMenuWidget::DeleteRecipe()
{
	ULACharacterLibrary* Library = GetLibrary();
	if (!Library || !bHasEdit)
	{
		return;
	}
	if (!bConfirmDelete)
	{
		bConfirmDelete = true;
		RebuildBuilder();
		return;
	}
	Library->Delete(Edit.Id);
	bConfirmDelete = false;
	bDirty = false;
	if (Library->GetAll().Num() > 0)
	{
		Edit = Library->GetAll()[0];
	}
	else
	{
		Edit = Library->MakeNew();
		SaveCurrent();
	}
	StatusText = TEXT("Gelöscht");
	RebuildBuilder();
	PushPreview();
}

TSharedRef<SWidget> ULAMenuWidget::BuildPropsSection()
{
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	auto OnChange = [this]() { Changed(); };
	const int32 BoneCount = LAKoboldRig::BoneCount;

	// Teil hinzufügen
	TSharedRef<SWrapBox> AddRow = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4.0, 4.0));
	for (int32 i = 0; i < int32(ELAKoboldProp::Count); ++i)
	{
		const ELAKoboldProp Prop = ELAKoboldProp(i);
		AddRow->AddSlot()[ Button(FString(TEXT("+ ")) + LAKoboldProps::DisplayName(Prop), [this, Prop]()
		{
			LAKoboldProps::DefaultPlacements(Prop, Edit.Props);
			Changed();
			RebuildBuilder();
		}, ButtonColor, 11) ];
	}
	Box->AddSlot().AutoHeight().Padding(0.f, 4.f)[ AddRow ];

	for (int32 Index = 0; Index < Edit.Props.Num(); ++Index)
	{
		FLAPropPlacement* P = &Edit.Props[Index];
		TSharedRef<SVerticalBox> Part = SNew(SVerticalBox);
		Part->AddSlot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ Text(FString::Printf(TEXT("%d. %s"), Index + 1, LAKoboldProps::DisplayName(P->Prop)), 13, FLinearColor(1.f, 0.9f, 0.5f), true) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ Button(TEXT("Standard"), [this, Index]()
			{
				const ELAKoboldProp Prop = Edit.Props[Index].Prop;
				const FLinearColor Tint = Edit.Props[Index].Tint;
				TArray<FLAPropPlacement> Fresh;
				LAKoboldProps::DefaultPlacements(Prop, Fresh);
				if (Fresh.Num() > 0)
				{
					Edit.Props[Index] = Fresh[0];
					Edit.Props[Index].Tint = Tint;
				}
				Changed();
				RebuildBuilder();
			}, ButtonColor, 11) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[ Button(TEXT("Entfernen"), [this, Index]()
			{
				Edit.Props.RemoveAt(Index);
				Changed();
				RebuildBuilder();
			}, BadColor, 11) ]
		];
		// Knochen wählen
		Part->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			LabelRow(TEXT("Knochen"), SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[ Button(TEXT("<"), [this, Index, BoneCount]()
				{
					FLAPropPlacement& Q = Edit.Props[Index];
					int32 Current = 0;
					for (int32 b = 0; b < BoneCount; ++b) { if (Q.Bone == FName(LAKoboldRig::BoneName(LAKoboldRig::EBone(b)))) { Current = b; } }
					Q.Bone = FName(LAKoboldRig::BoneName(LAKoboldRig::EBone((Current + BoneCount - 1) % BoneCount)));
					Changed();
				}, ButtonColor, 11) ]
				+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(Font(12, true)).ColorAndOpacity(FLinearColor::White)
					.Text_Lambda([this, Index]() { return Edit.Props.IsValidIndex(Index) ? FText::FromName(Edit.Props[Index].Bone) : FText::GetEmpty(); })
				]
				+ SHorizontalBox::Slot().AutoWidth()[ Button(TEXT(">"), [this, Index, BoneCount]()
				{
					FLAPropPlacement& Q = Edit.Props[Index];
					int32 Current = 0;
					for (int32 b = 0; b < BoneCount; ++b) { if (Q.Bone == FName(LAKoboldRig::BoneName(LAKoboldRig::EBone(b)))) { Current = b; } }
					Q.Bone = FName(LAKoboldRig::BoneName(LAKoboldRig::EBone((Current + 1) % BoneCount)));
					Changed();
				}, ButtonColor, 11) ])
		];
		Part->AddSlot().AutoHeight().Padding(0.f, 2.f)[ LabelRow(TEXT("Position X Y Z"), Vec3(&P->Location, -80.0, 80.0, 0.25, OnChange)) ];
		Part->AddSlot().AutoHeight().Padding(0.f, 2.f)[ LabelRow(TEXT("Drehung N G R"), Rot3(&P->Rotation, OnChange)) ];
		Part->AddSlot().AutoHeight().Padding(0.f, 2.f)[ LabelRow(TEXT("Größe X Y Z"), Vec3(&P->Scale, -4.0, 4.0, 0.02, OnChange)) ];
		Part->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			LabelRow(TEXT("Farbe (Holz/Stoff)"), SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
				[
					Check(TEXT("eigene"), [P]() { return P->Tint.A > 0.f; }, [this, P](bool bOn)
					{
						P->Tint.A = bOn ? 1.f : 0.f;
						if (bOn && P->Tint.R + P->Tint.G + P->Tint.B < 0.01f)
						{
							P->Tint = FLinearColor(0.35f, 0.2f, 0.08f, 1.f);
						}
						Changed();
					})
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<float>(&P->Tint.R, 0.f, 1.f, 0.01f, OnChange) ]
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<float>(&P->Tint.G, 0.f, 1.f, 0.01f, OnChange) ]
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<float>(&P->Tint.B, 0.f, 1.f, 0.01f, OnChange) ])
		];
		Box->AddSlot().AutoHeight().Padding(0.f, 6.f)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(FLinearColor(0.1f, 0.1f, 0.14f, 1.f)).Padding(FMargin(8.f, 6.f))[ Part ]
		];
	}
	return Box;
}

TSharedRef<SWidget> ULAMenuWidget::BuildBuilder()
{
	ULACharacterLibrary* Library = GetLibrary();
	auto OnChange = [this]() { Changed(); };

	// Rezeptliste
	TSharedRef<SWrapBox> Recipes = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4.0, 4.0));
	if (Library)
	{
		for (const FLAKoboldRecipe& R : Library->GetAll())
		{
			const FString Id = R.Id;
			const bool bSelected = bHasEdit && R.Id == Edit.Id;
			Recipes->AddSlot()[ Button(bSelected ? Edit.DisplayName : R.DisplayName, [this, Id]() { SelectRecipe(Id); }, bSelected ? ActiveColor : ButtonColor, 12) ];
		}
	}

	TSharedRef<SVerticalBox> Sections = SNew(SVerticalBox);
	auto AddSection = [&Sections](const FString& Title)
	{
		Sections->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 4.f)[ Section(Title) ];
	};
	auto AddRow = [&Sections](const FString& Label, TSharedRef<SWidget> Widget)
	{
		Sections->AddSlot().AutoHeight().Padding(0.f, 2.f)[ LabelRow(Label, Widget) ];
	};

	if (bHasEdit)
	{
		AddSection(TEXT("Allgemein"));
		AddRow(TEXT("Name"), SNew(SEditableTextBox)
			.Font(Font(13))
			.Text_Lambda([this]() { return FText::FromString(Edit.DisplayName); })
			.OnTextChanged_Lambda([this](const FText& NewText) { Edit.DisplayName = NewText.ToString(); bDirty = true; StatusText = TEXT("Ungespeichert"); })
			.OnTextCommitted_Lambda([this](const FText& NewText, ETextCommit::Type) { Edit.DisplayName = NewText.ToString(); Changed(); RebuildBuilder(); }));
		AddRow(TEXT("Vorlage (Verhalten)"), SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ Button(TEXT("<"), [this]()
			{
				int32 Current = 0;
				for (int32 i = 0; i < UE_ARRAY_COUNT(GTemplates); ++i) { if (Edit.Template == GTemplates[i]) { Current = i; } }
				Edit.Template = GTemplates[(Current + UE_ARRAY_COUNT(GTemplates) - 1) % UE_ARRAY_COUNT(GTemplates)];
				Changed();
			}, ButtonColor, 11) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(Font(13, true)).ColorAndOpacity(FLinearColor::White).Text_Lambda([this]() { return FText::FromString(Edit.Template); })
			]
			+ SHorizontalBox::Slot().AutoWidth()[ Button(TEXT(">"), [this]()
			{
				int32 Current = 0;
				for (int32 i = 0; i < UE_ARRAY_COUNT(GTemplates); ++i) { if (Edit.Template == GTemplates[i]) { Current = i; } }
				Edit.Template = GTemplates[(Current + 1) % UE_ARRAY_COUNT(GTemplates)];
				Changed();
			}, ButtonColor, 11) ]);
		Sections->AddSlot().AutoHeight().Padding(0.f, 2.f)[ Button(TEXT("Werte, Aussehen und Zubehör der Vorlage laden"), [this]()
		{
			const FLAKoboldRecipe Fresh = ULACharacterLibrary::RecipeFromTemplate(Edit.Template);
			FLAKoboldRecipe Next = Fresh;
			Next.Id = Edit.Id;
			Next.DisplayName = Edit.DisplayName;
			Next.bUseInRuns = Edit.bUseInRuns;
			Next.FromStep = Edit.FromStep;
			Next.PerWave = Edit.PerWave;
			Edit = Next;
			Changed();
			RebuildBuilder();
		}, ButtonColor, 12) ];

		AddSection(TEXT("Werte"));
		AddRow(TEXT("Größe"), Spin<float>(&Edit.BodyScale, 0.3f, 3.f, 0.02f, OnChange));
		AddRow(TEXT("Leben"), Spin<float>(&Edit.MaxHealth, 1.f, 50000.f, 5.f, OnChange, 0));
		AddRow(TEXT("Lauftempo"), Spin<float>(&Edit.WalkSpeed, 50.f, 1500.f, 5.f, OnChange, 0));
		AddRow(TEXT("Ansturm ab Abstand"), Spin<float>(&Edit.RushDistance, 0.f, 3000.f, 10.f, OnChange, 0));
		AddRow(TEXT("Schaden an Bauwerken"), Spin<float>(&Edit.StructureDamage, 0.f, 500.f, 1.f, OnChange, 1));
		AddRow(TEXT("Angriffsabstand (s)"), Spin<float>(&Edit.AttackInterval, 0.1f, 5.f, 0.05f, OnChange));
		AddRow(TEXT("Schaden am Herz"), Spin<float>(&Edit.HeartDamage, 0.f, 300.f, 1.f, OnChange, 0));
		AddRow(TEXT("Beute beim Plündern"), Spin<int32>(&Edit.StealAmount, 0, 500, 1, OnChange, 0));
		AddRow(TEXT("Gold beim Tod"), Spin<int32>(&Edit.KillGold, 0, 100, 1, OnChange, 0));

		AddSection(TEXT("Fähigkeiten"));
		AddRow(TEXT("Schild (Schadensanteil)"), Spin<float>(&Edit.ShieldFrontFactor, 0.f, 1.f, 0.05f, OnChange));
		AddRow(TEXT("Heilung je Takt"), Spin<float>(&Edit.HealAmount, 0.f, 500.f, 1.f, OnChange, 0));
		AddRow(TEXT("Heilradius"), Spin<float>(&Edit.HealRadius, 0.f, 2000.f, 10.f, OnChange, 0));
		AddRow(TEXT("Schießabstand (Bogen)"), Spin<float>(&Edit.StandOff, 0.f, 2000.f, 10.f, OnChange, 0));
		AddRow(TEXT("Todesexplosion Radius"), Spin<float>(&Edit.DeathExplosionRadius, 0.f, 1000.f, 5.f, OnChange, 0));
		AddRow(TEXT("Todesexplosion Schaden"), Spin<float>(&Edit.DeathExplosionStructureDamage, 0.f, 1000.f, 5.f, OnChange, 0));
		AddRow(TEXT("Lunte am Tor (s, 0 = aus)"), Spin<float>(&Edit.FuseTime, 0.f, 5.f, 0.1f, OnChange));
		AddRow(TEXT("Torschaden der Zündung"), Spin<float>(&Edit.FuseBlastDamage, 0.f, 2000.f, 10.f, OnChange, 0));

		AddSection(TEXT("Aussehen"));
		AddRow(TEXT("Körperfarbe R G B"), SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)[ SNew(SBox).WidthOverride(34.f).HeightOverride(22.f)[ SNew(SColorBlock).Color_Lambda([this]() { return FLinearColor(Edit.BodyTint.R, Edit.BodyTint.G, Edit.BodyTint.B, 1.f); }) ] ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<float>(&Edit.BodyTint.R, 0.f, 1.f, 0.01f, OnChange) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<float>(&Edit.BodyTint.G, 0.f, 1.f, 0.01f, OnChange) ]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(1.f, 0.f)[ Spin<float>(&Edit.BodyTint.B, 0.f, 1.f, 0.01f, OnChange) ]);

		AddSection(TEXT("Zubehör und Platzierung"));
		Sections->AddSlot().AutoHeight()[ BuildPropsSection() ];

		AddSection(TEXT("Animation (1 = unverändert)"));
		AddRow(TEXT("Schrittweite"), Spin<float>(&Edit.StrideScale, 0.f, 2.5f, 0.05f, OnChange));
		AddRow(TEXT("Armschwung"), Spin<float>(&Edit.ArmSwingScale, 0.f, 2.5f, 0.05f, OnChange));
		AddRow(TEXT("Hüpfen beim Gehen"), Spin<float>(&Edit.BobScale, 0.f, 2.5f, 0.05f, OnChange));

		AddSection(TEXT("Einsatz im Spiel"));
		Sections->AddSlot().AutoHeight().Padding(0.f, 2.f)[ Check(TEXT("In den Wellen einsetzen"), [this]() { return Edit.bUseInRuns; }, [this](bool bOn) { Edit.bUseInRuns = bOn; Changed(); }) ];
		AddRow(TEXT("Ab Schritt"), Spin<int32>(&Edit.FromStep, 0, 30, 1, OnChange, 0));
		AddRow(TEXT("Anzahl je Welle"), Spin<int32>(&Edit.PerWave, 0, 30, 1, OnChange, 0));
	}

	TSharedRef<SWidget> Left = SNew(SBox).WidthOverride(560.f)
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(PanelColor).Padding(FMargin(12.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[ Text(TEXT("CHARACTER BUILDER"), 22, FLinearColor(1.f, 0.85f, 0.25f), true) ]
			+ SVerticalBox::Slot().AutoHeight()[ Recipes ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)[ Button(TEXT("+ Neu"), [this]() { NewRecipe(); }, GoodColor, 12) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 4.f, 0.f)[ Button(TEXT("Duplizieren"), [this]() { DuplicateRecipe(); }, ButtonColor, 12) ]
				+ SHorizontalBox::Slot().AutoWidth()[ Button(bConfirmDelete ? TEXT("Wirklich löschen?") : TEXT("Löschen"), [this]() { DeleteRecipe(); }, BadColor, 12) ]
			]
			+ SVerticalBox::Slot().FillHeight(1.f)
			[
				SAssignNew(Scroll, SScrollBox)
				+ SScrollBox::Slot()[ Sections ]
			]
		]
	];

	TSharedRef<SWrapBox> PhaseBar = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4.0, 4.0));
	for (int32 i = 0; i < int32(ALAShowcase::EPhase::Count); ++i)
	{
		const ALAShowcase::EPhase Phase = ALAShowcase::EPhase(i);
		PhaseBar->AddSlot()
		[
			SNew(SButton)
			.ButtonStyle(&FlatStyle())
			.ButtonColorAndOpacity_Lambda([this, Phase]() { return Stage.IsValid() && Stage->GetPhase() == Phase ? ActiveColor : ButtonColor; })
			.ContentPadding(FMargin(10.f, 4.f))
			.OnClicked_Lambda([this, Phase]() { if (Stage.IsValid()) { Stage->SetPhase(Phase); } return FReply::Handled(); })
			[
				SNew(STextBlock).Text(FText::FromString(ALAShowcase::PhaseName(Phase))).Font(Font(12, true)).ColorAndOpacity(FLinearColor::White)
			]
		];
	}

	// Kamera-Regler: wirken direkt auf die Bühne (Zeiger bleiben gültig, solange die Bühne lebt; sonst ohne Wirkung)
	static float DummyZoom = 1.f;
	static float DummyHeight = 0.f;
	float* ZoomPtr = Stage.IsValid() ? &Stage->CameraZoom : &DummyZoom;
	float* HeightPtr = Stage.IsValid() ? &Stage->CameraHeight : &DummyHeight;
	TSharedRef<SWidget> CameraBar = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 14.f, 0.f)
		[
			Check(TEXT("Kamera dreht sich"), [this]() { return Stage.IsValid() && Stage->bAutoRotate; }, [this](bool bOn) { if (Stage.IsValid()) { Stage->bAutoRotate = bOn; } })
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)[ Text(TEXT("Winkel"), 12) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 14.f, 0.f)
		[
			SNew(SBox).WidthOverride(80.f)[ Spin<float>(Stage.IsValid() ? &Stage->OrbitAngle : &DummyHeight, -3600.f, 3600.f, 2.f, []() {}, 0) ]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)[ Text(TEXT("Abstand"), 12) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 14.f, 0.f)[ SNew(SBox).WidthOverride(80.f)[ Spin<float>(ZoomPtr, 0.2f, 3.f, 0.02f, []() {}) ] ]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)[ Text(TEXT("Höhe"), 12) ]
		+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(80.f)[ Spin<float>(HeightPtr, -100.f, 200.f, 2.f, []() {}, 0) ] ];

	// Der unsichtbare Vollbild-Rahmen fängt Mausklicks ab, damit sie nicht als Schüsse im Spiel landen
	return SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.f))
		.Padding(0.f)
		.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
		[
	SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Left)[ Left ]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(16.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 12.f, 0.f)
			[
				SNew(STextBlock).Font(Font(14, true)).ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.4f)).Text_Lambda([this]() { return FText::FromString(StatusText); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)[ Button(TEXT("Speichern"), [this]() { SaveCurrent(); }, GoodColor, 16) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)[ Button(TEXT("Zurück zum Menü"), [this]() { CloseBuilder(); ShowMenu(); }, ButtonColor, 16) ]
		]
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Bottom).Padding(FMargin(584.f, 0.f, 16.f, 16.f))
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(PanelColor).Padding(FMargin(10.f, 8.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[ PhaseBar ]
				+ SVerticalBox::Slot().AutoHeight()[ CameraBar ]
			]
		]
		];
}
