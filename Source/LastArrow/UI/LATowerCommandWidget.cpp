#include "UI/LATowerCommandWidget.h"
#include "Run/LARunMath.h"
#include "UI/LAUiInput.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Castle/LATreasureVault.h"
#include "Core/LAGameState.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Towers/LATower.h"
#include "Towers/LATowerSite.h"
#include "UI/LAHUD.h"
#include "Castle/LADefenseStructure.h"
#include "Combat/LAHealthComponent.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LALoadoutComponent.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "Player/LAPlayerCharacter.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCanvas.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FButtonStyle& MarkerStyle()
	{
		static const FButtonStyle Style = FButtonStyle()
			.SetNormal(FSlateColorBrush(FLinearColor(0.85f, 0.85f, 0.85f)))
			.SetHovered(FSlateColorBrush(FLinearColor(1.f, 1.f, 1.f)))
			.SetPressed(FSlateColorBrush(FLinearColor(0.6f, 0.6f, 0.6f)))
			.SetNormalPadding(FMargin(0.f))
			.SetPressedPadding(FMargin(0.f, 1.f, 0.f, -1.f));
		return Style;
	}

	FLinearColor RarityTint(ELARarity Rarity)
	{
		switch (Rarity)
		{
		case ELARarity::Uncommon: return FLinearColor(0.35f, 0.85f, 0.4f);
		case ELARarity::Rare: return FLinearColor(0.35f, 0.6f, 1.f);
		case ELARarity::Epic: return FLinearColor(0.75f, 0.4f, 1.f);
		case ELARarity::Legendary: return FLinearColor(1.f, 0.6f, 0.15f);
		default: return FLinearColor(0.85f, 0.85f, 0.85f);
		}
	}

	FSlateFontInfo Font(int32 Size, bool bBold = false) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }

	const TCHAR* ShortName(LATower::EKind Kind)
	{
		switch (Kind)
		{
		case LATower::EKind::Cannon: return TEXT("Kanone");
		case LATower::EKind::Frost: return TEXT("Frost");
		case LATower::EKind::Mint: return TEXT("Münze");
		default: return TEXT("Bogen");
		}
	}

	FLinearColor KindColor(LATower::EKind Kind)
	{
		switch (Kind)
		{
		case LATower::EKind::Cannon: return FLinearColor(0.45f, 0.45f, 0.5f);
		case LATower::EKind::Frost: return FLinearColor(0.25f, 0.55f, 0.85f);
		case LATower::EKind::Mint: return FLinearColor(0.85f, 0.65f, 0.15f);
		default: return FLinearColor(0.55f, 0.35f, 0.18f);
		}
	}
}

void ULATowerCommandWidget::SetSelected(ALATowerSite* Site)
{
	Selected = Site;
	LastSignature = -1;
}

TSharedRef<SWidget> ULATowerCommandWidget::RebuildWidget()
{
	SAssignNew(Content, SBox);
	BuildContent();
	return Content.ToSharedRef();
}

void ULATowerCommandWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Content.Reset();
}

void ULATowerCommandWidget::NativeConstruct()
{
	Super::NativeConstruct();
	LAUiInput::Acquire(GetOwningPlayer(), this);
}

void ULATowerCommandWidget::NativeDestruct()
{
	LAUiInput::Release(GetOwningPlayer(), this);
	Super::NativeDestruct();
}

int32 ULATowerCommandWidget::MakeSignature() const
{
	int32 Hash = 17;
	for (TActorIterator<ALATowerSite> It(GetWorld()); It; ++It)
	{
		const ALATower* Tower = It->GetTower();
		Hash = Hash * 31 + (Tower ? 1 + int32(Tower->GetKind()) * 64 + Tower->GetTier(LATower::EPath::Rapid) * 8 + Tower->GetTier(LATower::EPath::Power) : 0);
		Hash = Hash * 31 + (*It == Selected.Get() ? 7 : 3);
	}
	if (const ALAPlayerCharacter* Player = Cast<ALAPlayerCharacter>(GetOwningPlayerPawn()))
	{
		if (const ULALoadoutComponent* Loadout = Player->GetLoadout())
		{
			for (int32 i = 0; i < Loadout->GetSlotCount(); ++i)
			{
				Hash = Hash * 31 + (Loadout->GetSlot(i) ? 1 + int32(GetTypeHash(Loadout->GetSlot(i)->GetFName()) & 0xff) : 0);
			}
			for (const FLAOwnedUpgrade& Owned : Loadout->GetUpgrades())
			{
				Hash = Hash * 31 + (Owned.Definition ? int32(GetTypeHash(Owned.Definition->GetFName()) & 0xff) * 4 + Owned.Stacks : 0);
			}
		}
	}
	for (TActorIterator<ALADefenseStructure> Gate(GetWorld()); Gate; ++Gate)
	{
		Hash = Hash * 31 + Gate->GetRepairCost();
	}
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	if (State)
	{
		Hash = Hash * 31 + State->GetHeartLevel() * 64 + State->GetGateLevel();
		Hash = Hash * 31 + (State->GetVault() ? FMath::RoundToInt(State->GetVault()->GetHeart()) : 0);
	}
	return Hash * 7 + (State && State->GetVault() ? State->GetVault()->GetGold() : 0);
}

void ULATowerCommandWidget::NativeTick(const FGeometry& MyGeometry, float DeltaTime)
{
	Super::NativeTick(MyGeometry, DeltaTime);
	const int32 Signature = MakeSignature();
	if (Signature != LastSignature)
	{
		LastSignature = Signature;
		BuildContent();
	}
}

FVector2D ULATowerCommandWidget::ProjectSite(TWeakObjectPtr<ALATowerSite> Site) const
{
	FVector2D Result(-1000.0, -1000.0);
	APlayerController* PC = GetOwningPlayer();
	if (Site.IsValid() && PC)
	{
		FVector2D Pixels;
		if (PC->ProjectWorldLocationToScreen(Site->GetActorLocation() + FVector(0.0, 0.0, 60.0), Pixels, true))
		{
			Result = Pixels / FMath::Max(UWidgetLayoutLibrary::GetViewportScale(PC), 0.01f);
		}
	}
	return Result - FVector2D(26.0, 26.0);   // Mitte der Schaltfläche (80 x 52) auf den Platz legen
}

void ULATowerCommandWidget::Choose(TWeakObjectPtr<ALATowerSite> Site)
{
	if (!Site.IsValid())
	{
		return;
	}
	if (const APlayerController* PC = GetOwningPlayer())
	{
		if (ALAHUD* HUD = Cast<ALAHUD>(PC->GetHUD()))
		{
			HUD->SelectTowerSite(Site.Get());
			return;
		}
	}
	SetSelected(Site.Get());
}

void ULATowerCommandWidget::BuildContent()
{
	if (!Content)
	{
		return;
	}
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	const int32 Gold = State && State->GetVault() ? State->GetVault()->GetGold() : 0;

	TSharedRef<SCanvas> Canvas = SNew(SCanvas);
	for (TActorIterator<ALATowerSite> It(GetWorld()); It; ++It)
	{
		const TWeakObjectPtr<ALATowerSite> Weak(*It);
		const ALATower* Tower = It->GetTower();
		const bool bSelected = *It == Selected.Get();
		FString Label;
		FLinearColor Color;
		if (Tower)
		{
			Label = FString::Printf(TEXT("%c\n%d-%d"), ShortName(Tower->GetKind())[0], Tower->GetTier(LATower::EPath::Rapid), Tower->GetTier(LATower::EPath::Power));
			Color = KindColor(Tower->GetKind());
		}
		else
		{
			Label = TEXT("+");
			Color = Gold >= LATower::BuildCost(LATower::EKind::Bow) ? FLinearColor(0.2f, 0.55f, 0.3f) : FLinearColor(0.35f, 0.35f, 0.38f);
		}
		Canvas->AddSlot()
			.Position(TAttribute<FVector2D>::CreateLambda([this, Weak]() { return ProjectSite(Weak); }))
			.Size(FVector2D(52.f, 52.f))
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
				.BorderBackgroundColor(bSelected ? FLinearColor(1.f, 0.95f, 0.4f) : FLinearColor(0.f, 0.f, 0.f, 0.8f))
				.Padding(FMargin(3.f))
				[
					SNew(SButton)
					.ButtonStyle(&MarkerStyle())
					.ButtonColorAndOpacity(FLinearColor(Color.R * 0.75f, Color.G * 0.75f, Color.B * 0.75f, 1.f))
					.ContentPadding(FMargin(4.f))
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					.OnClicked_Lambda([this, Weak]() { Choose(Weak); return FReply::Handled(); })
					[
						SNew(STextBlock).Text(FText::FromString(Label)).Font(Font(14, true)).ColorAndOpacity(FLinearColor::White).Justification(ETextJustify::Center)
					]
				]
			];
	}

	// Tore rechts unten: reparieren oder wieder aufbauen
	TSharedRef<SVerticalBox> Gates = SNew(SVerticalBox);
	Gates->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)[ SNew(STextBlock).Text(FText::FromString(TEXT("TORE"))).Font(Font(16, true)).ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.3f)) ];
	{
		TArray<ALADefenseStructure*> GateList;
		for (TActorIterator<ALADefenseStructure> It(GetWorld()); It; ++It)
		{
			GateList.Add(*It);
		}
		GateList.Sort([](const ALADefenseStructure& A, const ALADefenseStructure& B) { return A.GetActorLocation().Y < B.GetActorLocation().Y; });
		for (int32 Index = 0; Index < GateList.Num(); ++Index)
		{
			ALADefenseStructure* Gate = GateList[Index];
			const int32 Cost = Gate->GetRepairCost();
			const bool bDown = Gate->IsDestroyed();
			const int32 Percent = FMath::RoundToInt(Gate->GetHealth()->GetHealthPercent() * 100.f);
			FString Status = bDown ? TEXT("zerstört") : (Cost > 0 ? FString::Printf(TEXT("%d %%"), Percent) : FString(TEXT("heil")));
			const TWeakObjectPtr<ALADefenseStructure> Weak(Gate);
			const bool bAffordable = Gold >= Cost;
			Gates->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("Tor %d: %s"), Index + 1, *Status))).Font(Font(13, true)).ColorAndOpacity(bDown ? FLinearColor(0.95f, 0.4f, 0.35f) : FLinearColor::White) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
				[
					SNew(SButton)
					.ButtonStyle(&MarkerStyle())
					.ButtonColorAndOpacity(Cost > 0 && bAffordable ? FLinearColor(0.3f, 0.6f, 0.35f) : FLinearColor(0.3f, 0.3f, 0.32f))
					.ContentPadding(FMargin(8.f, 3.f))
					.IsEnabled(Cost > 0 && bAffordable)
					.OnClicked_Lambda([this, Weak]()
					{
						if (ALAPlayerCharacter* P = Cast<ALAPlayerCharacter>(GetOwningPlayerPawn()))
						{
							P->Server_RepairGate(Weak.Get());
						}
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Text(FText::FromString(Cost <= 0 ? FString(TEXT("-")) : FString::Printf(TEXT("%s  %d Gold"), bDown ? TEXT("Aufbauen") : TEXT("Reparieren"), Cost))).Font(Font(12, true)).ColorAndOpacity(FLinearColor::White)
					]
				]
			];
		}
	}

	// Goldsenken für spätere Kapitel: Herz heilen, Herz ausbauen, Tore verstärken (Preise wachsen mit jeder Stufe)
	{
		const ALAGameState* SinkState = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
		const ALATreasureVault* SinkVault = SinkState ? SinkState->GetVault() : nullptr;
		if (SinkState && SinkVault)
		{
			Gates->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 4.f)[ SNew(STextBlock).Text(FText::FromString(TEXT("BURG AUSBAUEN"))).Font(Font(16, true)).ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.3f)) ];
			struct FSink { uint8 Kind; FString Label; int32 Cost; bool bAvailable; };
			const int32 HeartLevel = SinkState->GetHeartLevel();
			const int32 GateLevel = SinkState->GetGateLevel();
			const bool bHurt = SinkVault->GetHeart() < SinkVault->GetMaxHeart() - 0.5f;
			const FSink Sinks[] = {
				{ 0, FString::Printf(TEXT("Herz heilen (+%.0f)  %.0f/%.0f"), LARun::HeartHealAmount, SinkVault->GetHeart(), SinkVault->GetMaxHeart()), LARun::HeartHealCost, bHurt },
				{ 1, FString::Printf(TEXT("Herz ausbauen  Stufe %d  (+%.0f max)"), HeartLevel, LARun::HeartUpgradeAmount), LARun::HeartUpgradeCost(HeartLevel), HeartLevel < LARun::MaxHeartLevel },
				{ 2, FString::Printf(TEXT("Tore verstärken  Stufe %d  (+%d %% Leben)"), GateLevel, FMath::RoundToInt(LARun::GateUpgradeStep * 100.f)), LARun::GateUpgradeCost(GateLevel), GateLevel < LARun::MaxGateLevel },
			};
			for (const FSink& Sink : Sinks)
			{
				const bool bOk = Sink.bAvailable && Gold >= Sink.Cost;
				const uint8 Kind = Sink.Kind;
				Gates->AddSlot().AutoHeight().Padding(0.f, 2.f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ SNew(STextBlock).Text(FText::FromString(Sink.Label)).Font(Font(13, true)).ColorAndOpacity(FLinearColor::White) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
					[
						SNew(SButton)
						.ButtonStyle(&MarkerStyle())
						.ButtonColorAndOpacity(bOk ? FLinearColor(0.3f, 0.6f, 0.35f) : FLinearColor(0.3f, 0.3f, 0.32f))
						.ContentPadding(FMargin(8.f, 3.f))
						.IsEnabled(bOk)
						.OnClicked_Lambda([this, Kind]()
						{
							if (ALAPlayerCharacter* P = Cast<ALAPlayerCharacter>(GetOwningPlayerPawn()))
							{
								P->Server_CastleUpgrade(Kind);
							}
							return FReply::Handled();
						})
						[
							SNew(STextBlock).Text(FText::FromString(Sink.bAvailable ? FString::Printf(TEXT("%d Gold"), Sink.Cost) : FString(TEXT("-")))).Font(Font(12, true)).ColorAndOpacity(FLinearColor::White)
						]
					]
				];
			}
		}
	}

	Content->SetContent(
		SNew(SOverlay)
		// Hintergrund fängt Klicks ab, damit im Hintergrund kein Schuss ausgelöst wird
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
			.Visibility(EVisibility::Visible)
			.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
			.OnMouseButtonUp_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
		]
		+ SOverlay::Slot()[ Canvas ]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(18.f)
		[
			SNew(SBox).WidthOverride(400.f).MaxDesiredHeight(260.f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
				.BorderBackgroundColor(FLinearColor(0.03f, 0.03f, 0.06f, 0.88f))
				.Padding(FMargin(12.f, 8.f))
				[
					SNew(SScrollBox) + SScrollBox::Slot()[ Gates ]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 18.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
			.BorderBackgroundColor(FLinearColor(0.03f, 0.03f, 0.06f, 0.88f))
			.Padding(FMargin(16.f, 8.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("TURMKOMMANDO   |   Gold: %d"), Gold))).Font(Font(20, true)).ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.3f))
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 0.f)
				[
					SNew(STextBlock).Text(FText::FromString(TEXT("Platz anklicken zum Bauen und Verbessern   |   R, T oder Esc schließt"))).Font(Font(13)).ColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.95f))
				]
			]
		]);
}
