#include "UI/LARunScreenWidget.h"
#include "UI/LAUiInput.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LALoadoutComponent.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "Blueprint/WidgetTree.h"
#include "Castle/LATreasureVault.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "UI/LAIcons.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/LAGameState.h"
#include "Meta/LAMetaSubsystem.h"
#include "Meta/LAMetaTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Player/LAPlayerCharacter.h"
#include "Run/LARunMath.h"
#include "Styling/CoreStyle.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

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

	FSlateFontInfo Font(int32 Size, bool bBold = true)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}
}

void ULARunScreenClickProxy::OnClicked()
{
	if (ULARunScreenWidget* Widget = Owner.Get())
	{
		Widget->HandleClick(*this);
	}
}

TSharedRef<SWidget> ULARunScreenWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return Super::RebuildWidget();
}

void ULARunScreenWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	Dimmer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dimmer"));
	Dimmer->SetBrushColor(FLinearColor(0.02f, 0.01f, 0.04f, 0.78f));
	Dimmer->SetPadding(FMargin(40.f, 70.f, 40.f, 40.f));
	UCanvasPanelSlot* DimSlot = Root->AddChildToCanvas(Dimmer);
	DimSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	DimSlot->SetOffsets(FMargin(0.f));

	UVerticalBox* Main = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Main"));
	Dimmer->SetContent(Main);
	Dimmer->SetHorizontalAlignment(HAlign_Center);
	Dimmer->SetVerticalAlignment(VAlign_Center);

	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
	TitleText->SetFont(Font(40));
	TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.3f)));
	TitleText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* TitleSlot = Main->AddChildToVerticalBox(TitleText);
	TitleSlot->SetHorizontalAlignment(HAlign_Center);
	TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	InfoText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Info"));
	InfoText->SetFont(Font(18, false));
	InfoText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.9f)));
	InfoText->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* InfoSlot = Main->AddChildToVerticalBox(InfoText);
	InfoSlot->SetHorizontalAlignment(HAlign_Center);
	InfoSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 22.f));

	CardRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Cards"));
	UVerticalBoxSlot* RowSlot = Main->AddChildToVerticalBox(CardRow);
	RowSlot->SetHorizontalAlignment(HAlign_Center);

	ReplacePanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Replace"));
	UVerticalBoxSlot* ReplaceSlot = Main->AddChildToVerticalBox(ReplacePanel);
	ReplaceSlot->SetHorizontalAlignment(HAlign_Center);
	ReplaceSlot->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));

	FooterPanel = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Footer"));
	UVerticalBoxSlot* FooterSlot = Main->AddChildToVerticalBox(FooterPanel);
	FooterSlot->SetHorizontalAlignment(HAlign_Center);
	FooterSlot->SetPadding(FMargin(0.f, 22.f, 0.f, 0.f));

	SetVisibility(ESlateVisibility::Collapsed);
}

void ULARunScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr)
	{
		State->OnRunStateChanged.AddUniqueDynamic(this, &ULARunScreenWidget::Refresh);
		if (ALATreasureVault* Vault = State->GetVault())
		{
			Vault->OnGoldChanged.AddUniqueDynamic(this, &ULARunScreenWidget::HandleGoldChanged);
		}
	}
	Refresh();
}

void ULARunScreenWidget::HandleGoldChanged(int32, int32)
{
	Refresh();
}

void ULARunScreenWidget::NativeDestruct()
{
	SetInteractive(false);
	if (ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr)
	{
		State->OnRunStateChanged.RemoveDynamic(this, &ULARunScreenWidget::Refresh);
	}
	Super::NativeDestruct();
}

void ULARunScreenWidget::SetInteractive(bool bNewInteractive)
{
	if (bInteractive == bNewInteractive)
	{
		return;
	}
	bInteractive = bNewInteractive;
	if (APlayerController* PC = GetOwningPlayer())
	{
		if (bInteractive)
		{
			LAUiInput::Acquire(PC, this);
		}
		else
		{
			LAUiInput::Release(PC, this);
		}
	}
}

ULARunScreenClickProxy* ULARunScreenWidget::MakeProxy(int32 Index, bool bSlot, bool bContinue, bool bRestart, bool bCancel, bool bMeta, bool bReroll)
{
	ULARunScreenClickProxy* Proxy = NewObject<ULARunScreenClickProxy>(this);
	Proxy->Owner = this;
	Proxy->Index = Index;
	Proxy->bIsSlot = bSlot;
	Proxy->bIsContinue = bContinue;
	Proxy->bIsRestart = bRestart;
	Proxy->bIsCancel = bCancel;
	Proxy->bIsMeta = bMeta;
	Proxy->bIsReroll = bReroll;
	Proxies.Add(Proxy);
	return Proxy;
}

UTextBlock* ULARunScreenWidget::AddText(UVerticalBox* Parent, const FString& Text, int32 Size, const FLinearColor& Color, bool bWrap, float WrapWidth)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	Block->SetFont(Font(Size, Size >= 20));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetJustification(ETextJustify::Center);
	if (bWrap)
	{
		Block->SetAutoWrapText(true);
		Block->SetWrapTextAt(WrapWidth);
	}
	UVerticalBoxSlot* TextSlot = Parent->AddChildToVerticalBox(Block);
	TextSlot->SetHorizontalAlignment(HAlign_Center);
	TextSlot->SetPadding(FMargin(0.f, 3.f));
	return Block;
}

UButton* ULARunScreenWidget::AddButton(UVerticalBox* Parent, const FString& Label, const FLinearColor& Color, ULARunScreenClickProxy* Proxy, bool bEnabled)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetBackgroundColor(bEnabled ? Color : FLinearColor(0.25f, 0.25f, 0.25f, 1.f));
	Button->SetIsEnabled(bEnabled);
	if (Proxy)
	{
		Button->OnClicked.AddDynamic(Proxy, &ULARunScreenClickProxy::OnClicked);
	}
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(FText::FromString(Label));
	Text->SetFont(Font(20));
	Text->SetColorAndOpacity(FSlateColor(bEnabled ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f)));
	Text->SetJustification(ETextJustify::Center);
	Button->SetContent(Text);
	if (UPanelSlot* PanelSlot = Parent->AddChild(Button))
	{
		if (UVerticalBoxSlot* VSlot = Cast<UVerticalBoxSlot>(PanelSlot))
		{
			VSlot->SetHorizontalAlignment(HAlign_Fill);
			VSlot->SetPadding(FMargin(0.f, 6.f));
		}
	}
	return Button;
}

UButton* ULARunScreenWidget::AddRerollButton(UVerticalBox* Parent, ULARunScreenClickProxy* Proxy, bool bEnabled)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetBackgroundColor(bEnabled ? FLinearColor(0.3f, 0.4f, 0.6f) : FLinearColor(0.2f, 0.2f, 0.2f, 1.f));
	Button->SetIsEnabled(bEnabled);
	if (Proxy)
	{
		Button->OnClicked.AddDynamic(Proxy, &ULARunScreenClickProxy::OnClicked);
	}
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Icon->SetBrushFromTexture(LAIcons::Reroll());
	Icon->SetDesiredSizeOverride(FVector2D(26.0, 26.0));
	Icon->SetColorAndOpacity(bEnabled ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f));
	UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(Icon);
	IconSlot->SetVerticalAlignment(VAlign_Center);
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(FText::FromString(bEnabled ? TEXT("Neu würfeln (1x)") : TEXT("schon gewürfelt")));
	Text->SetFont(Font(15, false));
	Text->SetColorAndOpacity(FSlateColor(bEnabled ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f)));
	UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(Text);
	TextSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	TextSlot->SetVerticalAlignment(VAlign_Center);
	Button->SetContent(Row);
	if (UPanelSlot* PanelSlot = Parent->AddChild(Button))
	{
		if (UVerticalBoxSlot* VSlot = Cast<UVerticalBoxSlot>(PanelSlot))
		{
			VSlot->SetHorizontalAlignment(HAlign_Center);
			VSlot->SetPadding(FMargin(0.f, 2.f));
		}
	}
	return Button;
}

void ULARunScreenWidget::Refresh()
{
	ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	if (!State || !CardRow)
	{
		return;
	}
	const ELARunPhase Phase = State->GetRunPhase();
	const bool bOffers = Phase == ELARunPhase::Reward || Phase == ELARunPhase::Shop;
	const bool bEnd = Phase == ELARunPhase::AreaComplete || Phase == ELARunPhase::Failed;
	if (!bOffers && !bEnd)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		SetInteractive(false);
		PendingOffer = INDEX_NONE;
		ShownPhase = Phase;
		return;
	}
	if (ShownPhase != Phase)
	{
		PendingOffer = INDEX_NONE;
	}
	ShownPhase = Phase;
	SetVisibility(ESlateVisibility::Visible);
	SetInteractive(true);

	CardRow->ClearChildren();
	ReplacePanel->ClearChildren();
	FooterPanel->ClearChildren();
	if (bEnd)
	{
		ShowEndPanel(*State);
	}
	else
	{
		RebuildCards(*State);
		if (PendingOffer != INDEX_NONE)
		{
			ShowReplacePanel(PendingOffer);
		}
	}
}

void ULARunScreenWidget::RebuildCards(const ALAGameState& State)
{
	const bool bShop = State.GetRunPhase() == ELARunPhase::Shop;
	const ALATreasureVault* Vault = State.GetVault();
	const int32 VaultGold = Vault ? Vault->GetGold() : 0;
	const int32 Reserve = State.GetShopReserve();

	TitleText->SetText(FText::FromString(bShop ? TEXT("SHOP") : TEXT("BELOHNUNG: WÄHLE EINE KARTE")));
	TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.3f)));
	InfoText->SetText(FText::FromString(bShop
		? FString::Printf(TEXT("Gold: %d   |   Herz des Schlosses: %.0f / %.0f"), VaultGold, Vault ? Vault->GetHeart() : 0.f, Vault ? Vault->GetMaxHeart() : 0.f)
		: FString(TEXT("Eine Karte gehört dir, die anderen verfallen."))));

	const ALAPlayerCharacter* Player = Cast<ALAPlayerCharacter>(GetOwningPlayerPawn());
	const ULALoadoutComponent* Loadout = Player ? Player->GetLoadout() : nullptr;

	const TArray<FLAOffer>& Offers = State.GetOffers();
	for (int32 i = 0; i < Offers.Num(); ++i)
	{
		const FLAOffer& Offer = Offers[i];
		const FLinearColor Rarity = RarityColor(Offer.Rarity);

		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Frame->SetBrushColor(Rarity);
		Frame->SetPadding(FMargin(3.f));
		UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Card->SetBrushColor(FLinearColor(0.07f, 0.06f, 0.1f, 1.f));
		Card->SetPadding(FMargin(16.f));
		Frame->SetContent(Card);
		USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Size->SetWidthOverride(280.f);
		Size->SetMinDesiredHeight(340.f);
		Size->SetContent(Frame);

		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Card->SetContent(Box);

		FString Name;
		FString Kind;
		FString Description;
		FString Extra;
		int32 StacksLeft = 99;
		if (const ULAArrowDefinition* Arrow = Cast<ULAArrowDefinition>(Offer.Item))
		{
			Name = Arrow->DisplayName.ToString();
			Kind = TEXT("PFEIL");
			Description = Arrow->Description.ToString();
			Extra = FString::Printf(TEXT("Kostet %d Pfeil%s pro Schuss"), Arrow->QuiverCost, Arrow->QuiverCost == 1 ? TEXT("") : TEXT("e"));
		}
		else if (const ULAUpgradeDefinition* Upgrade = Cast<ULAUpgradeDefinition>(Offer.Item))
		{
			Name = Upgrade->DisplayName.ToString();
			Kind = Upgrade->Scope == ELAUpgradeScope::Arrow ? TEXT("UPGRADE (PFEIL)") : (Upgrade->Scope == ELAUpgradeScope::Global ? TEXT("UPGRADE (ALLGEMEIN)") : TEXT("UPGRADE (BOGEN)"));
			Description = Upgrade->Description.ToString();
			const int32 Owned = Loadout ? Loadout->GetStacks(Upgrade) : 0;
			if (Upgrade->HealHeart > 0.f)
			{
				Kind = TEXT("SOFORT-EFFEKT");
				Extra = Upgrade->HealHeart >= 9000.f ? FString(TEXT("Heilt das Herz vollständig")) : FString::Printf(TEXT("Heilt das Herz um %.0f"), Upgrade->HealHeart);
			}
			else
			{
				Extra = FString::Printf(TEXT("Stufe %d von %d"), FMath::Min(Owned + 1, Upgrade->MaxStacks), Upgrade->MaxStacks);
				StacksLeft = Upgrade->MaxStacks - Owned;
			}
		}

		AddText(Box, RarityName(Offer.Rarity), 14, Rarity);
		AddText(Box, Name, 26, FLinearColor::White, true, 240.f);
		AddText(Box, Kind, 14, FLinearColor(0.7f, 0.7f, 0.8f));
		UVerticalBox* TextBox = Box;
		AddText(TextBox, Description, 18, FLinearColor(0.9f, 0.9f, 0.95f), true, 240.f);
		AddText(TextBox, Extra, 15, FLinearColor(0.7f, 0.8f, 0.7f));

		UVerticalBoxSlot* Spacer = Box->AddChildToVerticalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass()));
		Spacer->SetSize(ESlateSizeRule::Fill);

		const bool bAffordable = !bShop || LARun::CanAfford(VaultGold, Offer.Cost, Reserve);
		const bool bEnabled = !Offer.bSold && bAffordable && StacksLeft > 0;
		FString Label = Offer.bSold ? TEXT("VERKAUFT") : (bShop ? FString::Printf(TEXT("KAUFEN  %d Gold"), Offer.Cost) : FString(TEXT("WÄHLEN")));
		if (!Offer.bSold && !bAffordable)
		{
			Label = FString::Printf(TEXT("%d Gold (zu teuer)"), Offer.Cost);
		}
		AddButton(Box, Label, FLinearColor(0.15f, 0.55f, 0.25f), MakeProxy(i), bEnabled);
		if (!bShop)
		{
			AddRerollButton(Box, MakeProxy(i, false, false, false, false, false, true), !Offer.bSold && !Offer.bRerolled);   // pro Karte einmal neu würfeln
		}

		UHorizontalBoxSlot* CardSlot = CardRow->AddChildToHorizontalBox(Size);
		CardSlot->SetPadding(FMargin(12.f, 0.f));
	}

	if (bShop)
	{
		AddButton(FooterPanel, TEXT("WEITER ZUR NÄCHSTEN WELLE"), FLinearColor(0.7f, 0.35f, 0.1f), MakeProxy(0, false, true), true);
	}
}

void ULARunScreenWidget::ShowReplacePanel(int32 OfferIndex)
{
	ReplacePanel->ClearChildren();
	const ALAPlayerCharacter* Player = Cast<ALAPlayerCharacter>(GetOwningPlayerPawn());
	const ULALoadoutComponent* Loadout = Player ? Player->GetLoadout() : nullptr;
	if (!Loadout)
	{
		return;
	}
	AddText(ReplacePanel, TEXT("Alle Pfeil-Slots sind voll. Welchen Pfeil ersetzt du?"), 20, FLinearColor(1.f, 0.85f, 0.3f));
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	ReplacePanel->AddChildToVerticalBox(Row);
	for (int32 SlotIndex = 0; SlotIndex < ULALoadoutComponent::MaxSlots; ++SlotIndex)
	{
		UVerticalBox* Cell = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		const ULAArrowDefinition* Arrow = Loadout->GetSlot(SlotIndex);
		AddButton(Cell, FString::Printf(TEXT("Slot %d: %s"), SlotIndex + 1, Arrow ? *Arrow->DisplayName.ToString() : TEXT("leer")),
			Arrow ? Arrow->Color * 0.6f : FLinearColor(0.3f, 0.3f, 0.3f), MakeProxy(SlotIndex, true), true);
		UHorizontalBoxSlot* CellSlot = Row->AddChildToHorizontalBox(Cell);
		CellSlot->SetPadding(FMargin(8.f, 0.f));
	}
	AddButton(ReplacePanel, TEXT("ABBRECHEN"), FLinearColor(0.4f, 0.1f, 0.1f), MakeProxy(0, false, false, false, true), true);
}

void ULARunScreenWidget::ShowEndPanel(const ALAGameState& State)
{
	const bool bWon = State.GetRunPhase() == ELARunPhase::AreaComplete;
	const ALATreasureVault* Vault = State.GetVault();
	TitleText->SetText(FText::FromString(bWon ? TEXT("GEBIET GESCHAFFT!") : TEXT("DIE SCHATZKAMMER IST LEER")));
	TitleText->SetColorAndOpacity(FSlateColor(bWon ? FLinearColor(0.5f, 1.f, 0.5f) : FLinearColor(1.f, 0.4f, 0.3f)));
	ULAMetaSubsystem* Meta = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULAMetaSubsystem>() : nullptr;
	if (Meta && !bAwarded)
	{
		bAwarded = true;   // Scherben genau einmal pro Run gutschreiben
		const int32 Done = bWon ? State.GetStepCount() : State.GetStepIndex();
		LastAward = Meta->AwardRun(Done, State.GetRunKills(), bWon);
		if (const ULAMetaSave* Saved = Meta->GetSave())
		{
			PreviousBestChapter = Saved->BestChapter;
			PreviousBestWaves = Saved->BestWaves;
		}
		bNewRecord = Meta->RecordRun(State.GetChapter() + 1, State.GetCurrentWave(), State.GetRunKills());
	}
	const FString Record = bNewRecord
		? FString::Printf(TEXT("NEUER REKORD!   Kapitel %d, Welle %d\n"), State.GetChapter() + 1, State.GetCurrentWave())
		: FString::Printf(TEXT("Bestleistung: Kapitel %d, Welle %d\n"), FMath::Max(PreviousBestChapter, 1), PreviousBestWaves);
	InfoText->SetText(FText::FromString(Record + FString::Printf(TEXT("Erreicht: Kapitel %d, Welle %d   |   Abschüsse: %d   |   Gold: %d\nScherben verdient: +%d   (gesamt: %d)"),
		State.GetChapter() + 1, State.GetCurrentWave(), State.GetRunKills(), Vault ? Vault->GetGold() : 0,
		LastAward, Meta ? Meta->GetShards() : 0)));

	// Dauerhafte Upgrades: zwei Spalten
	const ULAMetaCatalog* Catalog = Meta ? Meta->GetCatalog() : nullptr;
	if (Catalog && Catalog->Upgrades.Num() > 0)
	{
		AddText(ReplacePanel, TEXT("DAUERHAFTE UPGRADES (Scherben)"), 20, FLinearColor(1.f, 0.85f, 0.3f));
		UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		ReplacePanel->AddChildToVerticalBox(Columns);
		UVerticalBox* Left = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Columns->AddChildToHorizontalBox(Left)->SetPadding(FMargin(8.f, 0.f));
		Columns->AddChildToHorizontalBox(Right)->SetPadding(FMargin(8.f, 0.f));
		for (int32 i = 0; i < Catalog->Upgrades.Num(); ++i)
		{
			const ULAMetaUpgradeDefinition* Upgrade = Catalog->Upgrades[i];
			if (!Upgrade)
			{
				continue;
			}
			const int32 Level = Meta->GetLevel(Upgrade);
			const bool bMax = Level >= Upgrade->MaxLevel;
			const FString Label = bMax
				? FString::Printf(TEXT("%s  (max)   %s"), *Upgrade->DisplayName.ToString(), *Upgrade->Description.ToString())
				: FString::Printf(TEXT("%s  %d/%d  -  %d Scherben   %s"), *Upgrade->DisplayName.ToString(), Level, Upgrade->MaxLevel, Meta->GetNextCost(Upgrade), *Upgrade->Description.ToString());
			AddButton(i % 2 == 0 ? Left : Right, Label, FLinearColor(0.3f, 0.25f, 0.55f), MakeProxy(i, false, false, false, false, true), Meta->CanBuy(Upgrade));
		}
	}
	AddButton(FooterPanel, bWon ? TEXT("NÄCHSTER RUN") : TEXT("NOCHMAL VERSUCHEN"), FLinearColor(0.15f, 0.5f, 0.3f), MakeProxy(0, false, false, true), true);
}

void ULARunScreenWidget::HandleClick(const ULARunScreenClickProxy& Proxy)
{
	ALAPlayerCharacter* Player = Cast<ALAPlayerCharacter>(GetOwningPlayerPawn());
	ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	if (Proxy.bIsMeta)
	{
		if (ULAMetaSubsystem* Meta = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULAMetaSubsystem>() : nullptr)
		{
			if (const ULAMetaCatalog* Catalog = Meta->GetCatalog())
			{
				if (Catalog->Upgrades.IsValidIndex(Proxy.Index))
				{
					Meta->Purchase(Catalog->Upgrades[Proxy.Index]);
					Refresh();
				}
			}
		}
		return;
	}
	if (Proxy.bIsRestart)
	{
		UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
		return;
	}
	if (!Player || !State)
	{
		return;
	}
	if (Proxy.bIsReroll)
	{
		Player->Server_RerollOffer(Proxy.Index);
		return;
	}
	if (Proxy.bIsCancel)
	{
		PendingOffer = INDEX_NONE;
		Refresh();
		return;
	}
	if (Proxy.bIsContinue)
	{
		Player->Server_ContinueShop();
		return;
	}
	if (Proxy.bIsSlot)
	{
		if (PendingOffer != INDEX_NONE)
		{
			Player->Server_ChooseOffer(PendingOffer, Proxy.Index);
			PendingOffer = INDEX_NONE;
		}
		return;
	}
	// Karte gewählt: bei vollen Pfeil-Slots erst fragen, welcher Pfeil ersetzt wird
	const TArray<FLAOffer>& Offers = State->GetOffers();
	if (Offers.IsValidIndex(Proxy.Index) && Offers[Proxy.Index].Item && Offers[Proxy.Index].Item->IsA<ULAArrowDefinition>() && !Player->GetLoadout()->HasFreeSlot())
	{
		PendingOffer = Proxy.Index;
		Refresh();
		return;
	}
	Player->Server_ChooseOffer(Proxy.Index, INDEX_NONE);
}
