#include "UI/LAShopWidget.h"
#include "UI/LAUiInput.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LALoadoutComponent.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "Arrows/LAWeaponCatalog.h"
#include "Castle/LATreasureVault.h"
#include "Core/LAGameState.h"
#include "GameFramework/PlayerController.h"
#include "Player/LAPlayerCharacter.h"
#include "Run/LARunMath.h"
#include "UI/LAHUD.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FLinearColor RarityColor(ELARarity Rarity)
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

	const TCHAR* RarityName(ELARarity Rarity)
	{
		switch (Rarity)
		{
		case ELARarity::Uncommon: return TEXT("UNGEWÖHNLICH");
		case ELARarity::Rare: return TEXT("SELTEN");
		case ELARarity::Epic: return TEXT("EPISCH");
		case ELARarity::Legendary: return TEXT("LEGENDÄR");
		default: return TEXT("GEWÖHNLICH");
		}
	}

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

	TSharedRef<SWidget> Text(const FString& Value, int32 Size = 14, FLinearColor Color = FLinearColor::White, bool bBold = false, bool bWrap = false)
	{
		return SNew(STextBlock).Text(FText::FromString(Value)).Font(Font(Size, bBold)).ColorAndOpacity(Color).AutoWrapText(bWrap);
	}

	TSharedRef<SWidget> Button(const FString& Label, TFunction<void()> OnClick, FLinearColor Color, int32 Size = 14, bool bEnabled = true)
	{
		return SNew(SButton)
			.ButtonStyle(&FlatStyle())
			.IsEnabled(bEnabled)
			.ButtonColorAndOpacity(Color)
			.ContentPadding(FMargin(10.f, 5.f))
			.HAlign(HAlign_Center)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(Font(Size, true)).ColorAndOpacity(FLinearColor::White)
			];
	}

	const FLinearColor Good(0.2f, 0.6f, 0.3f);
	const FLinearColor Neutral(0.35f, 0.45f, 0.65f);
	const FLinearColor Bad(0.75f, 0.3f, 0.25f);
}

ALAPlayerCharacter* ULAShopWidget::GetPlayer() const
{
	return Cast<ALAPlayerCharacter>(GetOwningPlayerPawn());
}

const ALAGameState* ULAShopWidget::GetState() const
{
	return GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
}

TSharedRef<SWidget> ULAShopWidget::RebuildWidget()
{
	SAssignNew(Content, SBox);
	BuildContent();
	return Content.ToSharedRef();
}

void ULAShopWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Content.Reset();
}

void ULAShopWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (APlayerController* PC = GetOwningPlayer())
	{
		LAUiInput::Acquire(PC, this);
	}
}

void ULAShopWidget::NativeDestruct()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		LAUiInput::Release(PC, this);
	}
	Super::NativeDestruct();
}

void ULAShopWidget::Close()
{
	if (const APlayerController* PC = GetOwningPlayer())
	{
		if (ALAHUD* HUD = Cast<ALAHUD>(PC->GetHUD()))
		{
			HUD->CloseShop();
		}
	}
}

FString ULAShopWidget::MakeSignature() const
{
	FString Sig;
	const ALAGameState* State = GetState();
	if (!State)
	{
		return Sig;
	}
	Sig += FString::Printf(TEXT("g%d|"), State->GetVault() ? State->GetVault()->GetGold() : 0);
	if (const ALAPlayerCharacter* Player = GetPlayer())
	{
		if (const ULALoadoutComponent* Loadout = Player->GetLoadout())
		{
			for (int32 SlotIndex = 0; SlotIndex < ULALoadoutComponent::MaxSlots; ++SlotIndex)
			{
				const ULAArrowDefinition* Arrow = Loadout->GetSlot(SlotIndex);
				Sig += FString::Printf(TEXT("a%u:%d,"), Arrow ? GetTypeHash(Arrow->GetFName()) : 0u, Loadout->GetLevel(SlotIndex));
			}
		}
	}
	Sig += FString::Printf(TEXT("p%d"), PendingReplace);
	return Sig;
}

void ULAShopWidget::NativeTick(const FGeometry& MyGeometry, float DeltaTime)
{
	Super::NativeTick(MyGeometry, DeltaTime);
	RefreshCooldown -= DeltaTime;
	if (RefreshCooldown > 0.f)
	{
		return;
	}
	RefreshCooldown = 0.15f;
	if (IsTyping())
	{
		return;   // beim Tippen nicht neu aufbauen, sonst verschwinden Text und Fokus
	}
	const FString Sig = MakeSignature();
	if (Sig != LastSignature)
	{
		BuildContent();
	}
}

namespace
{
	/** Kurze Kennzahlen einer Waffe für das Fenster. */
	FString WeaponFacts(const ULAArrowDefinition* Weapon)
	{
		FString Facts = FString::Printf(TEXT("Schaden x%.1f"), Weapon->DirectDamageFactor);
		Facts += FString::Printf(TEXT("   |   Nachladen x%.1f"), Weapon->FireIntervalFactor);
		Facts += FString::Printf(TEXT("   |   Spannen x%.1f"), Weapon->ChargeTimeFactor);
		const int32 Projectiles = 1 + Weapon->ExtraProjectiles;
		if (Projectiles > 1)
		{
			Facts += FString::Printf(TEXT("   |   %d Pfeile pro Schuss"), Projectiles);
		}
		if (Weapon->PierceCount > 0)
		{
			Facts += FString::Printf(TEXT("   |   Durchschlag %d"), Weapon->PierceCount);
		}
		if (Weapon->QuiverCost > 1)
		{
			Facts += FString::Printf(TEXT("   |   %d Pfeile aus dem Köcher"), Weapon->QuiverCost);
		}
		return Facts;
	}
}

bool ULAShopWidget::IsTyping() const
{
	return CodeBox.IsValid() && CodeBox->HasKeyboardFocus();
}

void ULAShopWidget::BuildContent()
{
	if (!Content)
	{
		return;
	}
	LastSignature = MakeSignature();
	const ALAGameState* State = GetState();
	ALAPlayerCharacter* Player = GetPlayer();
	const ULALoadoutComponent* Loadout = Player ? Player->GetLoadout() : nullptr;
	const ULAWeaponCatalog* Catalog = ULAWeaponCatalog::Get();
	if (!State || !Player || !Loadout)
	{
		Content->SetContent(SNullWidget::NullWidget);
		return;
	}
	const ALATreasureVault* Vault = State->GetVault();
	const int32 Gold = Vault ? Vault->GetGold() : 0;
	const int32 Reserve = State->GetShopReserve();

	// Deine Waffen: Plätze mit Ausbau und Verkauf
	TSharedRef<SVerticalBox> Owned = SNew(SVerticalBox);
	Owned->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)[ Text(TEXT("DEINE WAFFEN"), 20, FLinearColor(1.f, 0.85f, 0.3f), true) ];
	for (int32 SlotIndex = 0; SlotIndex < ULALoadoutComponent::MaxSlots; ++SlotIndex)
	{
		const ULAArrowDefinition* Weapon = Loadout->GetSlot(SlotIndex);
		TSharedRef<SVerticalBox> Row = SNew(SVerticalBox);
		if (!Weapon)
		{
			Row->AddSlot().AutoHeight()[ Text(FString::Printf(TEXT("%d  |  frei"), SlotIndex + 1), 16, FLinearColor(0.55f, 0.55f, 0.65f), true) ];
		}
		else
		{
			const int32 Level = Loadout->GetLevel(SlotIndex);
			const bool bMax = Level >= Weapon->MaxWeaponLevel;
			const int32 UpgradeCost = Weapon->GetUpgradeCost(Level);
			const bool bCanUpgrade = !bMax && LARun::CanAfford(Gold, UpgradeCost, Reserve);
			const int32 SellPrice = State->GetWeaponSellPrice(Weapon, Level);
			Row->AddSlot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ Text(FString::Printf(TEXT("%d  |  %s"), SlotIndex + 1, *Weapon->DisplayName.ToString()), 18, RarityColor(Weapon->Rarity), true) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Text(FString::Printf(TEXT("Stufe %d / %d"), Level, Weapon->MaxWeaponLevel), 15, bMax ? FLinearColor(0.5f, 1.f, 0.6f) : FLinearColor::White, true) ]
			];
			Row->AddSlot().AutoHeight().Padding(0.f, 2.f)[ Text(WeaponFacts(Weapon), 12, FLinearColor(0.7f, 0.85f, 0.7f), false, true) ];
			if (!Weapon->LevelText.IsEmpty())
			{
				Row->AddSlot().AutoHeight()[ Text(FString::Printf(TEXT("Jede Stufe: %s"), *Weapon->LevelText.ToString()), 12, FLinearColor(0.75f, 0.75f, 0.85f), false, true) ];
			}
			Row->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)[ Button(bMax ? FString(TEXT("Voll ausgebaut")) : FString::Printf(TEXT("Ausbauen  %d Gold"), UpgradeCost), [this, SlotIndex]()
				{
					if (ALAPlayerCharacter* P = GetPlayer())
					{
						P->Server_WeaponUpgrade(SlotIndex);
					}
				}, Good, 14, bCanUpgrade) ]
				+ SHorizontalBox::Slot().AutoWidth()[ SlotIndex == 0 ? Text(TEXT("Standardbogen: bleibt immer"), 13, FLinearColor(0.6f, 0.6f, 0.7f)) : Button(FString::Printf(TEXT("Verkaufen  +%d Gold"), SellPrice), [this, SlotIndex]()
				{
					if (ALAPlayerCharacter* P = GetPlayer())
					{
						P->Server_WeaponSell(SlotIndex);
					}
				}, Bad, 14) ]
			];
		}
		Owned->AddSlot().AutoHeight().Padding(0.f, 6.f)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(FLinearColor(0.07f, 0.06f, 0.1f, 1.f)).Padding(12.f)[ Row ]
		];
	}

	// Sortiment
	TSharedRef<SHorizontalBox> Cards = SNew(SHorizontalBox);
	if (Catalog)
	{
		for (int32 i = 0; i < Catalog->Weapons.Num(); ++i)
		{
			const ULAArrowDefinition* Weapon = Catalog->Weapons[i];
			if (!Weapon)
			{
				continue;
			}
			const FLinearColor Rarity = RarityColor(Weapon->Rarity);
			const bool bOwned = Loadout->FindSlot(Weapon) != INDEX_NONE;
			const bool bAffordable = LARun::CanAfford(Gold, Weapon->ShopCost, Reserve);
			const bool bNeedsReplace = !Loadout->HasFreeSlot();
			FString Label = bOwned ? FString(TEXT("Schon im Besitz")) : (bAffordable ? FString::Printf(TEXT("KAUFEN  %d Gold"), Weapon->ShopCost) : FString::Printf(TEXT("%d Gold (zu teuer)"), Weapon->ShopCost));
			Cards->AddSlot().AutoWidth().Padding(8.f, 0.f)
			[
				SNew(SBox).WidthOverride(270.f).MinDesiredHeight(360.f)
				[
					SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(Rarity).Padding(3.f)
					[
						SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(FLinearColor(0.07f, 0.06f, 0.1f, 1.f)).Padding(14.f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()[ Text(RarityName(Weapon->Rarity), 12, Rarity, true) ]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)[ Text(Weapon->DisplayName.ToString(), 22, FLinearColor::White, true, true) ]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)[ Text(Weapon->Description.ToString(), 15, FLinearColor(0.9f, 0.9f, 0.95f), false, true) ]
							+ SVerticalBox::Slot().AutoHeight()[ Text(WeaponFacts(Weapon), 12, FLinearColor(0.7f, 0.85f, 0.7f), false, true) ]
							+ SVerticalBox::Slot().FillHeight(1.f)[ SNullWidget::NullWidget ]
							+ SVerticalBox::Slot().AutoHeight()[ Button(Label, [this, i, bNeedsReplace]()
							{
								if (bNeedsReplace)
								{
									PendingReplace = i;   // erst die Waffe wählen, die weichen soll
									BuildContent();
								}
								else if (ALAPlayerCharacter* P = GetPlayer())
								{
									P->Server_WeaponBuy(i, INDEX_NONE);
								}
							}, Good, 15, !bOwned && bAffordable) ]
						]
					]
				]
			];
		}
	}
	else
	{
		Cards->AddSlot().AutoWidth()[ Text(TEXT("Der Händler hat gerade nichts im Angebot."), 16, FLinearColor(0.7f, 0.7f, 0.8f)) ];
	}

	// Waffe ersetzen (alle Plätze voll): Platz 1 bleibt der Standardbogen
	TSharedRef<SWidget> ReplacePanel = SNullWidget::NullWidget;
	if (PendingReplace >= 0 && Catalog && Catalog->Weapons.IsValidIndex(PendingReplace))
	{
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (int32 SlotIndex = 1; SlotIndex < ULALoadoutComponent::MaxSlots; ++SlotIndex)
		{
			const ULAArrowDefinition* Weapon = Loadout->GetSlot(SlotIndex);
			const int32 Index = PendingReplace;
			Row->AddSlot().AutoWidth().Padding(6.f, 0.f)
			[
				Button(FString::Printf(TEXT("Platz %d: %s ersetzen"), SlotIndex + 1, Weapon ? *Weapon->DisplayName.ToString() : TEXT("frei")), [this, Index, SlotIndex]()
				{
					if (ALAPlayerCharacter* P = GetPlayer())
					{
						P->Server_WeaponBuy(Index, SlotIndex);
					}
					PendingReplace = -1;
					BuildContent();
				}, Weapon ? Weapon->Color * 0.7f : FLinearColor(0.3f, 0.3f, 0.3f), 14)
			];
		}
		ReplacePanel = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 4.f)[ Text(TEXT("Alle Plätze sind belegt. Welche Waffe gibst du ab? Ihr Wert wird verrechnet."), 16, FLinearColor(1.f, 0.85f, 0.3f), true) ]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[ Row ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f)[ Button(TEXT("Abbrechen"), [this]() { PendingReplace = -1; BuildContent(); }, Bad, 14) ]
			];
	}

	TSharedRef<SWidget> Panel = SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.03f, 0.03f, 0.05f, 0.96f))
		.Padding(FMargin(22.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[ Text(TEXT("WAFFENHÄNDLER"), 30, FLinearColor(1.f, 0.85f, 0.3f), true) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Text(FString::Printf(TEXT("Gold: %d"), Gold), 20, FLinearColor::White, true) ]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)[ Text(TEXT("Der Standardbogen auf Platz 1 bleibt dir immer. Wechseln: Tasten 1 bis 3, Q, E oder Mausrad."), 14, FLinearColor(0.75f, 0.75f, 0.85f)) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(560.f)[ Owned ] ]
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(20.f, 0.f, 0.f, 0.f)[ SNew(SScrollBox).Orientation(Orient_Horizontal) + SScrollBox::Slot()[ Cards ] ]
			]
			+ SVerticalBox::Slot().AutoHeight()[ ReplacePanel ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Button(TEXT("Schließen (H)"), [this]() { Close(); }, Bad, 16) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(40.f, 0.f, 10.f, 0.f)[ Text(TEXT("Geheimcode:"), 16, FLinearColor(0.85f, 0.85f, 0.95f), true) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(280.f)
					[
						SAssignNew(CodeBox, SEditableTextBox)
						.Text(FText::FromString(CodeText))
						.HintText(FText::FromString(TEXT("Code + Enter")))
						.Font(Font(16))
						.OnTextChanged_Lambda([this](const FText& NewText) { CodeText = NewText.ToString(); })
						.OnTextCommitted_Lambda([this](const FText& NewText, ETextCommit::Type Type)
						{
							if (Type == ETextCommit::OnEnter)
							{
								if (ALAPlayerCharacter* P = GetPlayer())
								{
									P->Server_RedeemCode(NewText.ToString());
								}
								CodeText.Reset();
								CodeBox->SetText(FText::GetEmpty());
							}
						})
					]
				]
			]
		];

	Content->SetContent(
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.35f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
		[
			SNew(SBox).MaxDesiredWidth(1700.f)[ SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[ SNew(SBox).MinDesiredWidth(1400.f)[ Panel ] ] ]
		]);
}
