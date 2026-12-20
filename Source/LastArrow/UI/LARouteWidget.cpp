#include "UI/LARouteWidget.h"
#include "UI/LAUiInput.h"
#include "Core/LAGameState.h"
#include "GameFramework/PlayerController.h"
#include "Player/LAPlayerCharacter.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FButtonStyle& RouteFlatStyle()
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

	TSharedRef<SWidget> RouteText(const FString& Value, int32 Size, FLinearColor Color, bool bBold = false)
	{
		return SNew(STextBlock).Text(FText::FromString(Value)).Font(Font(Size, bBold)).ColorAndOpacity(Color).AutoWrapText(true);
	}

	TSharedRef<SWidget> Card(const FString& Title, const FString& Body, FLinearColor Color, TFunction<void()> OnPick)
	{
		TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
		TArray<FString> Parts;
		Body.ParseIntoArrayLines(Parts);
		for (const FString& Line : Parts)
		{
			Lines->AddSlot().AutoHeight().Padding(0.f, 3.f)[ RouteText(Line, 17, FLinearColor(0.92f, 0.92f, 0.96f)) ];
		}
		return SNew(SBox).WidthOverride(420.f).MinDesiredHeight(360.f)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(Color).Padding(3.f)
			[
				SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox")).BorderBackgroundColor(FLinearColor(0.07f, 0.06f, 0.1f, 1.f)).Padding(18.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)[ RouteText(Title, 28, Color, true) ]
					+ SVerticalBox::Slot().FillHeight(1.f)[ Lines ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
					[
						SNew(SButton).ButtonStyle(&RouteFlatStyle()).ButtonColorAndOpacity(Color * 0.8f).ContentPadding(FMargin(10.f, 8.f)).HAlign(HAlign_Center)
						.OnClicked_Lambda([OnPick]() { OnPick(); return FReply::Handled(); })
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("DIESEN WEG WÄHLEN"))).Font(Font(18, true)).ColorAndOpacity(FLinearColor::White)
						]
					]
				]
			]
		];
	}
}

TSharedRef<SWidget> ULARouteWidget::RebuildWidget()
{
	SAssignNew(Content, SBox);
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	const FString Easy = State ? State->GetRouteEasyText() : FString();
	const FString Hard = State ? State->GetRouteHardText() : FString();
	auto Pick = [this](bool bHard)
	{
		if (ALAPlayerCharacter* Player = Cast<ALAPlayerCharacter>(GetOwningPlayerPawn()))
		{
			Player->Server_ChooseRoute(bHard);
		}
	};
	Content->SetContent(
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 18.f)[ RouteText(State ? State->GetStepTitle() : FString(), 34, FLinearColor(1.f, 0.85f, 0.3f), true) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 18.f)[ RouteText(TEXT("Wähle deinen Weg: die schwere Route bringt die bessere Belohnung."), 18, FLinearColor(0.85f, 0.85f, 0.95f)) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(14.f, 0.f)[ Card(TEXT("LEICHTE ROUTE"), Easy, FLinearColor(0.35f, 0.8f, 0.4f), [Pick]() { Pick(false); }) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(14.f, 0.f)[ Card(TEXT("SCHWERE ROUTE"), Hard, FLinearColor(0.95f, 0.45f, 0.2f), [Pick]() { Pick(true); }) ]
			]
		]);
	return Content.ToSharedRef();
}

void ULARouteWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Content.Reset();
}

void ULARouteWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (APlayerController* PC = GetOwningPlayer())
	{
		LAUiInput::Acquire(PC, this);
	}
}

void ULARouteWidget::NativeDestruct()
{
	if (APlayerController* PC = GetOwningPlayer())
	{
		LAUiInput::Release(PC, this);
	}
	Super::NativeDestruct();
}
