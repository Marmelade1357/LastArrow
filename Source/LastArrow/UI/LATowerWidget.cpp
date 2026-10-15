#include "UI/LATowerWidget.h"
#include "UI/LAUiInput.h"
#include "Castle/LATreasureVault.h"
#include "Core/LAGameState.h"
#include "GameFramework/PlayerController.h"
#include "Player/LAPlayerCharacter.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Towers/LATower.h"
#include "Towers/LATowerSite.h"
#include "UI/LAHUD.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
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

	FSlateFontInfo Font(int32 Size, bool bBold = false) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }

	TSharedRef<SWidget> Text(const FString& Value, int32 Size = 14, FLinearColor Color = FLinearColor::White, bool bBold = false, bool bWrap = false)
	{
		return SNew(STextBlock).Text(FText::FromString(Value)).Font(Font(Size, bBold)).ColorAndOpacity(Color).AutoWrapText(bWrap);
	}

	TSharedRef<SWidget> Button(const FString& Label, TFunction<void()> OnClick, FLinearColor Color, int32 Size, bool bEnabled)
	{
		return SNew(SButton)
			.ButtonStyle(&FlatStyle())
			.IsEnabled(bEnabled)
			.ButtonColorAndOpacity(FLinearColor(Color.R * 0.62f, Color.G * 0.62f, Color.B * 0.62f, 1.f))   // dunkler als die helle Fläche des Stils, damit weiße Schrift gut lesbar ist
			.ContentPadding(FMargin(10.f, 7.f))
			.HAlign(HAlign_Center)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(Font(Size, true)).ColorAndOpacity(FLinearColor::White).AutoWrapText(true).Justification(ETextJustify::Center)
			];
	}

	/** Stufenanzeige: gefüllte und leere Punkte. */
	FString Dots(int32 Filled, int32 Total)
	{
		FString Out;
		for (int32 Index = 0; Index < Total; ++Index)
		{
			Out += Index < Filled ? TEXT("● ") : TEXT("○ ");
		}
		return Out;
	}

	const FLinearColor Good(0.2f, 0.6f, 0.3f);
	const FLinearColor Neutral(0.35f, 0.45f, 0.65f);
	const FLinearColor Bad(0.75f, 0.3f, 0.25f);
	const FLinearColor RapidColor(0.9f, 0.35f, 0.3f);
	const FLinearColor PowerColor(0.95f, 0.65f, 0.2f);
}

void ULATowerWidget::SetSite(ALATowerSite* InSite)
{
	Site = InSite;
	LastSignature = -1;
}

ALAPlayerCharacter* ULATowerWidget::GetPlayer() const
{
	return Cast<ALAPlayerCharacter>(GetOwningPlayerPawn());
}

TSharedRef<SWidget> ULATowerWidget::RebuildWidget()
{
	SAssignNew(Content, SBox);
	BuildContent();
	return Content.ToSharedRef();
}

void ULATowerWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Content.Reset();
}

void ULATowerWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (APlayerController* PC = GetOwningPlayer())
	{
		LAUiInput::Acquire(PC, this);
	}
}

void ULATowerWidget::NativeDestruct()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		LAUiInput::Release(PC, this);
	}
	Super::NativeDestruct();
}

void ULATowerWidget::Close()
{
	if (const APlayerController* PC = GetOwningPlayer())
	{
		if (ALAHUD* HUD = Cast<ALAHUD>(PC->GetHUD()))
		{
			HUD->CloseTower();
		}
	}
}

void ULATowerWidget::Send(uint8 Action)
{
	if (ALAPlayerCharacter* Player = GetPlayer())
	{
		Player->Server_TowerAction(Site.Get(), Action);
	}
}

int32 ULATowerWidget::MakeSignature() const
{
	const ALATowerSite* Current = Site.Get();
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	const int32 Gold = State && State->GetVault() ? State->GetVault()->GetGold() : 0;
	const ALATower* Tower = Current ? Current->GetTower() : nullptr;
	return Gold * 1000 + (Tower ? 500 + Tower->GetSignature() : 0) + (Current ? 1 : 0);
}

void ULATowerWidget::NativeTick(const FGeometry& MyGeometry, float DeltaTime)
{
	Super::NativeTick(MyGeometry, DeltaTime);
	if (!Site.IsValid())
	{
		Close();
		return;
	}
	const int32 Signature = MakeSignature();
	if (Signature != LastSignature)
	{
		LastSignature = Signature;
		BuildContent();
	}
}

void ULATowerWidget::BuildContent()
{
	if (!Content)
	{
		return;
	}
	const ALATowerSite* Current = Site.Get();
	const ALATower* Tower = Current ? Current->GetTower() : nullptr;
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	const int32 Gold = State && State->GetVault() ? State->GetVault()->GetGold() : 0;

	// Ein breiter Streifen oben (unter dem Titel): so liegt er über dem leeren Gelände vor der Burg und deckt weder die Turmplätze noch die Burg ab
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	auto Panel = [](TSharedRef<SWidget> Inner, float Width)
	{
		return SNew(SBox).WidthOverride(Width)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
			.BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.05f))
			.Padding(FMargin(10.f, 8.f))
			[ Inner ]
		];
	};

	if (!Tower)
	{
		// Ein leerer Platz: vier Karten nebeneinander
		for (const LATower::EKind Kind : { LATower::EKind::Bow, LATower::EKind::Cannon, LATower::EKind::Frost, LATower::EKind::Mint })
		{
			const int32 Cost = LATower::BuildCost(Kind);
			const uint8 Action = uint8(Kind == LATower::EKind::Cannon ? ELATowerAction::BuildCannon
				: (Kind == LATower::EKind::Frost ? ELATowerAction::BuildFrost : (Kind == LATower::EKind::Mint ? ELATowerAction::BuildMint : ELATowerAction::Build)));
			TSharedRef<SVerticalBox> Card = SNew(SVerticalBox);
			Card->AddSlot().AutoHeight()[ Text(FString(LATower::KindName(Kind)).ToUpper(), 18, FLinearColor(1.f, 0.85f, 0.3f), true) ];
			Card->AddSlot().FillHeight(1.f).Padding(0.f, 4.f)[ Text(LATower::KindText(Kind), 12, FLinearColor(0.8f, 0.8f, 0.9f), false, true) ];
			Card->AddSlot().AutoHeight()[ Button(FString::Printf(TEXT("Bauen   %d Gold"), Cost), [this, Action]() { Send(Action); }, Good, 15, Gold >= Cost) ];
			Row->AddSlot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[ Panel(Card, 236.f) ];
		}
	}
	else
	{
		const LATower::FStats Stats = Tower->GetStats();
		// Spalte 1: Name und Werte
		TSharedRef<SVerticalBox> Info = SNew(SVerticalBox);
		Info->AddSlot().AutoHeight()[ Text(FString(LATower::KindName(Tower->GetKind())).ToUpper(), 20, FLinearColor(1.f, 0.85f, 0.3f), true) ];
		const FString Headline = Stats.bShoots
			? FString::Printf(TEXT("Schaden %d x %d\nalle %.2f s\nReichweite %d m"), FMath::RoundToInt(Stats.Damage), Stats.Arrows, Stats.Interval, FMath::RoundToInt(Stats.Range / 100.f))
			: FString::Printf(TEXT("Zahlt alle %.1f s\n%d Gold (%.1f pro Sekunde)\nbisher %d Gold"), Stats.PayoutInterval, Stats.GoldPerPayout, LATower::GoldPerSecond(Stats), Tower->GetTotalPaid());
		Info->AddSlot().AutoHeight().Padding(0.f, 4.f)[ Text(Headline, 13, FLinearColor(0.85f, 0.85f, 0.95f)) ];
		FString Extras;
		if (Stats.BurnDps > 0.f) { Extras += FString::Printf(TEXT("Brennen %d/s\n"), FMath::RoundToInt(Stats.BurnDps)); }
		if (Stats.Pierce > 0) { Extras += FString::Printf(TEXT("Durchschlag %d\n"), Stats.Pierce); }
		if (Stats.ExplosionRadius > 0.f) { Extras += FString::Printf(TEXT("Explosion %d m, %d Schaden\n"), FMath::RoundToInt(Stats.ExplosionRadius / 100.f), FMath::RoundToInt(Stats.ExplosionDamage)); }
		if (Stats.SlowDuration > 0.f) { Extras += FString::Printf(TEXT("Bremst auf %d %% (%.1f s)\n"), FMath::RoundToInt(Stats.SlowFactor * 100.f), Stats.SlowDuration); }
		if (Stats.FreezeChance > 0.f) { Extras += FString::Printf(TEXT("Einfrieren %d %%\n"), FMath::RoundToInt(Stats.FreezeChance * 100.f)); }
		if (!Extras.IsEmpty())
		{
			Info->AddSlot().AutoHeight()[ Text(Extras.TrimEnd(), 12, FLinearColor(1.f, 0.7f, 0.4f)) ];
		}
		Row->AddSlot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[ Panel(Info, 180.f) ];

		// Spalten 2 und 3: die beiden Verbesserungswege
		for (const LATower::EPath Path : { LATower::EPath::Rapid, LATower::EPath::Power })
		{
			const int32 Tier = Tower->GetTier(Path);
			const bool bCanUpgrade = LATower::CanUpgrade(Tower->GetTier(LATower::EPath::Rapid), Tower->GetTier(LATower::EPath::Power), Path);
			const FLinearColor PathColor = Path == LATower::EPath::Rapid ? RapidColor : PowerColor;
			TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
			Column->AddSlot().AutoHeight()[ Text(FString::Printf(TEXT("%s   %s"), LATower::PathName(Tower->GetKind(), Path), *Dots(Tier, LATower::MaxTier)), 15, PathColor, true) ];
			for (int32 Done = 1; Done <= Tier; ++Done)
			{
				Column->AddSlot().AutoHeight().Padding(0.f, 2.f)[ Text(FString::Printf(TEXT("✓ %s"), LATower::UpgradeName(Tower->GetKind(), Path, Done)), 12, FLinearColor(0.6f, 0.9f, 0.6f), false, true) ];
			}
			Column->AddSlot().FillHeight(1.f);
			if (bCanUpgrade)
			{
				const int32 Cost = LATower::UpgradeCost(Tower->GetKind(), Path, Tier + 1);
				const uint8 Action = uint8(Path == LATower::EPath::Rapid ? ELATowerAction::UpgradeRapid : ELATowerAction::UpgradePower);
				Column->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
				[
					Button(FString::Printf(TEXT("%s\n%s\n%d Gold"), LATower::UpgradeName(Tower->GetKind(), Path, Tier + 1), LATower::UpgradeText(Tower->GetKind(), Path, Tier + 1), Cost), [this, Action]() { Send(Action); }, PathColor, 13, Gold >= Cost)
				];
			}
			else
			{
				Column->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)[ Text(Tier >= LATower::MaxTier ? TEXT("Voll ausgebaut") : TEXT("Der andere Weg ist schon so weit, dieser endet hier."), 12, FLinearColor(0.7f, 0.7f, 0.8f), false, true) ];
			}
			Row->AddSlot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[ Panel(Column, 220.f) ];
		}

		// Spalte 4: Ziel und Verkaufen
		TSharedRef<SVerticalBox> Actions = SNew(SVerticalBox);
		if (Stats.bShoots)
		{
			Actions->AddSlot().AutoHeight()[ Button(FString::Printf(TEXT("Ziel: %s"), LATower::TargetName(Tower->GetTargetMode())), [this]() { Send(uint8(ELATowerAction::CycleTarget)); }, Neutral, 14, true) ];
			if (Tower->GetKind() != LATower::EKind::Mint)
			{
				Actions->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)[ Button(Tower->PrefersAir() ? TEXT("Priorität: Luft zuerst") : TEXT("Priorität: Boden zuerst"), [this]() { Send(uint8(ELATowerAction::ToggleAir)); }, Neutral, 14, true) ];
			}
		}
		Actions->AddSlot().FillHeight(1.f);
		Actions->AddSlot().AutoHeight()[ Button(FString::Printf(TEXT("Verkaufen   +%d Gold"), Tower->GetSellValue()), [this]() { Send(uint8(ELATowerAction::Sell)); }, Bad, 14, true) ];
		Row->AddSlot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[ Panel(Actions, 140.f) ];
	}

	// Alle Türme gleichzeitig eine Stufe höher (ein Weg) und Schließen
	{
		int32 RapidCount = 0, RapidCost = 0, PowerCount = 0, PowerCost = 0;
		ALATowerSite::CountUpgradable(GetWorld(), LATower::EPath::Rapid, RapidCount, RapidCost);
		ALATowerSite::CountUpgradable(GetWorld(), LATower::EPath::Power, PowerCount, PowerCost);
		TSharedRef<SVerticalBox> All = SNew(SVerticalBox);
		All->AddSlot().AutoHeight()[ Text(TEXT("ALLE TÜRME +1"), 14, FLinearColor(1.f, 0.85f, 0.3f), true) ];
		All->AddSlot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)[ Button(FString::Printf(TEXT("Schnellfeuer\n%d Türme, %d Gold"), RapidCount, RapidCost), [this]() { Send(uint8(ELATowerAction::UpgradeAllRapid)); }, RapidColor, 12, RapidCount > 0 && Gold > 0) ];
		All->AddSlot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)[ Button(FString::Printf(TEXT("Durchschlag\n%d Türme, %d Gold"), PowerCount, PowerCost), [this]() { Send(uint8(ELATowerAction::UpgradeAllPower)); }, PowerColor, 12, PowerCount > 0 && Gold > 0) ];
		All->AddSlot().FillHeight(1.f);
		All->AddSlot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)[ Button(TEXT("Schließen (R/Esc)"), [this]() { Close(); }, FLinearColor(0.3f, 0.3f, 0.35f), 12, true) ];
		Row->AddSlot().AutoWidth()[ Panel(All, 160.f) ];
	}

	Content->SetContent(
		SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 96.f, 0.f, 0.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
			.BorderBackgroundColor(FLinearColor(0.03f, 0.03f, 0.06f, 0.93f))
			.Padding(FMargin(10.f))
			[
				SNew(SBox).HeightOverride(Tower ? 246.f : 150.f)[ Row ]
			]
		]);
}
