#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Run/LARunTypes.h"
#include "LARunScreenWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UHorizontalBox;
class UTextBlock;
class UVerticalBox;
class ULARunScreenWidget;

/** Verbindet einen Knopf mit einem Index (Karte oder Slot), weil Knöpfe in UMG keine Parameter mitschicken. */
UCLASS()
class ULARunScreenClickProxy : public UObject
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<ULARunScreenWidget> Owner;
	int32 Index = 0;
	bool bIsSlot = false;
	bool bIsContinue = false;
	bool bIsRestart = false;
	bool bIsCancel = false;
	bool bIsMeta = false;
	bool bIsReroll = false;

	UFUNCTION() void OnClicked();
};

/**
 * Vollbild-Oberfläche des Runs (Architektur 8): Auswahlkarten nach der Belohnung, Shop mit Preisen, Pfeil ersetzen, Run-Ende.
 * Wird komplett im Code gebaut (keine Editor-Assets nötig). Zeigt sich nur in den Phasen Reward, Shop, AreaComplete und Failed.
 */
UCLASS()
class LASTARROW_API ULARunScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Ein Knopf wurde angeklickt (aus dem Proxy). */
	void HandleClick(const ULARunScreenClickProxy& Proxy);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BuildLayout();
	UFUNCTION() void Refresh();
	UFUNCTION() void HandleGoldChanged(int32 NewGold, int32 Delta);
	void RebuildCards(const class ALAGameState& State);
	void ShowReplacePanel(int32 OfferIndex);
	void ShowEndPanel(const class ALAGameState& State);
	void SetInteractive(bool bInteractive);
	UButton* AddButton(UVerticalBox* Parent, const FString& Label, const FLinearColor& Color, ULARunScreenClickProxy* Proxy, bool bEnabled);
	ULARunScreenClickProxy* MakeProxy(int32 Index, bool bSlot = false, bool bContinue = false, bool bRestart = false, bool bCancel = false, bool bMeta = false, bool bReroll = false);
	UButton* AddRerollButton(UVerticalBox* Parent, ULARunScreenClickProxy* Proxy, bool bEnabled);
	UTextBlock* AddText(UVerticalBox* Parent, const FString& Text, int32 Size, const FLinearColor& Color, bool bWrap = false, float WrapWidth = 0.f);

	UPROPERTY(Transient) TObjectPtr<UBorder> Dimmer;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> CardRow;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> ReplacePanel;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> FooterPanel;
	UPROPERTY(Transient) TArray<TObjectPtr<ULARunScreenClickProxy>> Proxies;

	ELARunPhase ShownPhase = ELARunPhase::Prep;
	bool bInteractive = false;
	int32 PendingOffer = INDEX_NONE;
	bool bAwarded = false;
	int32 LastAward = 0;
	bool bNewRecord = false;
	int32 PreviousBestChapter = 0;
	int32 PreviousBestWaves = 0;
};
