#include "UI/LAPauseWidget.h"
#include "UI/LAUiInput.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Player/LAPlayerCharacter.h"
#include "UI/LAHUD.h"
#include "UI/LASettingsPanel.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor ButtonColor(0.35f, 0.45f, 0.65f, 1.f);
	const FLinearColor GoodColor(0.3f, 0.75f, 0.35f, 1.f);
	const FLinearColor BadColor(0.8f, 0.3f, 0.25f, 1.f);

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

	TSharedRef<SWidget> Text(const FString& Value, int32 Size, FLinearColor Color, bool bBold)
	{
		return SNew(STextBlock).Text(FText::FromString(Value)).Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size)).ColorAndOpacity(Color);
	}

	TSharedRef<SWidget> Button(const FString& Label, TFunction<void()> OnClick, FLinearColor Color, int32 Size = 24)
	{
		return SNew(SButton)
			.ButtonStyle(&FlatStyle())
			.ButtonColorAndOpacity(Color)
			.ContentPadding(FMargin(10.f, 5.f))
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(FCoreStyle::GetDefaultFontStyle("Bold", Size)).ColorAndOpacity(FLinearColor::White)
			];
	}

	TSharedRef<SWidget> Frame(TSharedRef<SWidget> Inner)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
			.BorderBackgroundColor(FLinearColor(0.02f, 0.01f, 0.05f, 0.7f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
			[
				SNew(SBox).WidthOverride(480.f)[ Inner ]
			];
	}
}

TSharedRef<SWidget> ULAPauseWidget::RebuildWidget()
{
	SAssignNew(Content, SBox);
	Content->SetContent(BuildMain());
	return Content.ToSharedRef();
}

void ULAPauseWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Content.Reset();
}

void ULAPauseWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (APlayerController* PC = GetOwningPlayer())
	{
		LAUiInput::Acquire(PC, this);
	}
}

void ULAPauseWidget::NativeDestruct()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		LAUiInput::Release(PC, this);
	}
	Super::NativeDestruct();
}

void ULAPauseWidget::NativeTick(const FGeometry& MyGeometry, float DeltaTime)
{
	Super::NativeTick(MyGeometry, DeltaTime);
	if (UnstuckHoldStart >= 0.0 && FPlatformTime::Seconds() - UnstuckHoldStart >= UnstuckHoldSeconds)
	{
		UnstuckHoldStart = -1.0;
		if (ALAPlayerCharacter* Player = Cast<ALAPlayerCharacter>(GetOwningPlayerPawn()))
		{
			Player->Server_Unstuck();
			SaveStatus = TEXT("Zurück an den Startpunkt gesetzt.");
		}
		Resume();
	}
}

void ULAPauseWidget::ShowMain()
{
	if (Content)
	{
		Content->SetContent(BuildMain());
	}
}

void ULAPauseWidget::ShowSettings(int32 Tab)
{
	if (Content)
	{
		Content->SetContent(LASettingsPanel::Build(GetGameInstance(), [this]() { ShowMain(); }, Tab));
	}
}

TSharedRef<SWidget> ULAPauseWidget::BuildMain()
{
	return Frame(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 4.f)[ Text(TEXT("PAUSE"), 44, FLinearColor(1.f, 0.85f, 0.25f), true) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 30.f)[ Text(TEXT("Esc oder P führt zurück ins Spiel"), 14, FLinearColor(0.85f, 0.85f, 0.95f), false) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("Weiterspielen"), [this]() { Resume(); }, GoodColor) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("Run speichern"), [this]() { SaveRun(); }, FLinearColor(0.25f, 0.6f, 0.75f)) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ SNew(STextBlock).Visibility_Lambda([this]() { return SaveStatus.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; }).Text_Lambda([this]() { return FText::FromString(SaveStatus); }).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(FLinearColor(0.7f, 0.95f, 0.7f)) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)
		[
			SNew(SButton)
			.ButtonStyle(&FlatStyle())
			.ButtonColorAndOpacity(FLinearColor(0.55f, 0.4f, 0.2f))
			.ContentPadding(FMargin(10.f, 5.f))
			.OnPressed_Lambda([this]() { UnstuckHoldStart = FPlatformTime::Seconds(); })
			.OnReleased_Lambda([this]() { UnstuckHoldStart = -1.0; })
			[
				SNew(STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 24))
				.ColorAndOpacity(FLinearColor::White)
				.Text_Lambda([this]()
				{
					if (UnstuckHoldStart < 0.0)
					{
						return FText::FromString(TEXT("Festgesessen? (5 s halten)"));
					}
					const double Left = FMath::Max(0.0, UnstuckHoldSeconds - (FPlatformTime::Seconds() - UnstuckHoldStart));
					return FText::FromString(FString::Printf(TEXT("Weiter halten ... %.1f s"), Left));
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("Einstellungen"), [this]() { ShowSettings(0); }, ButtonColor) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("Zum Hauptmenü"), [this]() { if (Content) { Content->SetContent(BuildConfirm()); } }, FLinearColor(0.75f, 0.55f, 0.15f)) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("Spiel beenden"), [this]()
		{
			if (APlayerController* PC = GetOwningPlayer())
			{
				PC->ConsoleCommand(TEXT("quit"));
			}
		}, BadColor) ]);
}

TSharedRef<SWidget> ULAPauseWidget::BuildConfirm()
{
	return Frame(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 10.f)[ Text(TEXT("Run abbrechen?"), 36, FLinearColor(1.f, 0.85f, 0.25f), true) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 26.f)[ Text(TEXT("Der laufende Run geht verloren. Freischaltungen und Einstellungen bleiben."), 14, FLinearColor(0.85f, 0.85f, 0.95f), false) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("Ja, zum Hauptmenü"), [this]() { ReturnToMenu(); }, BadColor) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)[ Button(TEXT("Nein, zurück"), [this]() { ShowMain(); }, ButtonColor) ]);
}

void ULAPauseWidget::SaveRun()
{
	ALAPlayerCharacter* Player = Cast<ALAPlayerCharacter>(GetOwningPlayerPawn());
	if (!Player)
	{
		SaveStatus = TEXT("Speichern geht gerade nicht.");
		return;
	}
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Client)
	{
		SaveStatus = TEXT("Nur der Host kann den Run speichern.");
		return;
	}
	SaveStatus = TEXT("Speichere ...");
	Player->OnRunSaved.AddWeakLambda(this, [this](bool bOk, const FString& Summary)
	{
		SaveStatus = bOk ? FString::Printf(TEXT("Gespeichert: %s"), *Summary) : FString(TEXT("Speichern fehlgeschlagen."));
	});
	Player->Server_SaveRun();
}

void ULAPauseWidget::Resume()
{
	if (const APlayerController* PC = GetOwningPlayer())
	{
		if (ALAHUD* HUD = Cast<ALAHUD>(PC->GetHUD()))
		{
			HUD->ClosePause();
		}
	}
}

void ULAPauseWidget::ReturnToMenu()
{
	UWorld* World = GetWorld();
	APlayerController* PC = GetOwningPlayer();
	if (!World || !PC)
	{
		return;
	}
	UGameplayStatics::SetGamePaused(World, false);
	if (World->GetNetMode() == NM_Client)
	{
		PC->ConsoleCommand(TEXT("disconnect"));
		return;
	}
	// Dieselbe Karte neu laden: der Run-Director zeigt beim Start das Hauptmenü
	const FString MapName = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	UGameplayStatics::OpenLevel(World, FName(*MapName));
}
