#include "Core/LAGameState.h"
#include "Run/LARunMath.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "Arrows/LAArrowDefinition.h"
#include "Castle/LATreasureVault.h"
#include "Net/UnrealNetwork.h"

void ALAGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALAGameState, Vault);
	DOREPLIFETIME(ALAGameState, CurrentWave);
	DOREPLIFETIME(ALAGameState, bRunOver);
	DOREPLIFETIME(ALAGameState, bMenuOpen);
	DOREPLIFETIME(ALAGameState, ShopOffers);
	DOREPLIFETIME(ALAGameState, ShopRerollCost);
	DOREPLIFETIME(ALAGameState, ShopPriceMul);
	DOREPLIFETIME(ALAGameState, ShopSellRatio);
	DOREPLIFETIME(ALAGameState, bShieldOpen);
	DOREPLIFETIME(ALAGameState, Weather);
	DOREPLIFETIME(ALAGameState, Area);
	DOREPLIFETIME(ALAGameState, Stage);
	DOREPLIFETIME(ALAGameState, Chapter);
	DOREPLIFETIME(ALAGameState, bRoutePending);
	DOREPLIFETIME(ALAGameState, bRouteHard);
	DOREPLIFETIME(ALAGameState, RouteEasyText);
	DOREPLIFETIME(ALAGameState, RouteHardText);
	DOREPLIFETIME(ALAGameState, RunPhase);
	DOREPLIFETIME(ALAGameState, StepIndex);
	DOREPLIFETIME(ALAGameState, StepCount);
	DOREPLIFETIME(ALAGameState, EnemiesRemaining);
	DOREPLIFETIME(ALAGameState, ShopReserve);
	DOREPLIFETIME(ALAGameState, HeartLevel);
	DOREPLIFETIME(ALAGameState, GateLevel);
	DOREPLIFETIME(ALAGameState, RunKills);
	DOREPLIFETIME(ALAGameState, KillGoldScale);
	DOREPLIFETIME(ALAGameState, StepTitle);
	DOREPLIFETIME(ALAGameState, PhaseEndTime);
	DOREPLIFETIME(ALAGameState, Offers);
}

void ALAGameState::SetRunOver()
{
	if (HasAuthority() && !bRunOver)
	{
		bRunOver = true;
		OnRunOver.Broadcast();
	}
}

void ALAGameState::SetRunState(ELARunPhase Phase, int32 InStepIndex, int32 InStepCount, int32 InWave, const FString& InTitle, double InPhaseEnd)
{
	if (!HasAuthority())
	{
		return;
	}
	RunPhase = Phase;
	StepIndex = InStepIndex;
	StepCount = InStepCount;
	CurrentWave = InWave;
	StepTitle = InTitle;
	PhaseEndTime = InPhaseEnd;
	OnRunStateChanged.Broadcast();
}

void ALAGameState::SetEnemiesRemaining(int32 Count)
{
	if (HasAuthority())
	{
		EnemiesRemaining = Count;
	}
}

void ALAGameState::SetOffers(const TArray<FLAOffer>& NewOffers)
{
	if (HasAuthority())
	{
		Offers = NewOffers;
		OnRunStateChanged.Broadcast();
	}
}

void ALAGameState::MarkOfferSold(int32 Index)
{
	if (HasAuthority() && Offers.IsValidIndex(Index))
	{
		Offers[Index].bSold = true;
		OnRunStateChanged.Broadcast();
	}
}

void ALAGameState::SetShopRules(const float* RarityPriceMul, int32 Count, float SellRatio)
{
	if (!HasAuthority())
	{
		return;
	}
	ShopPriceMul.Reset();
	for (int32 i = 0; i < Count; ++i)
	{
		ShopPriceMul.Add(RarityPriceMul[i]);
	}
	ShopSellRatio = SellRatio;
}

int32 ALAGameState::GetSellPrice(const UObject* Item) const
{
	LARun::FBalance Rules;
	for (int32 i = 0; i < ShopPriceMul.Num() && i < 5; ++i)
	{
		Rules.RarityPriceMul[i] = ShopPriceMul[i];
	}
	int32 Base = 0;
	if (const ULAArrowDefinition* Arrow = Cast<ULAArrowDefinition>(Item))
	{
		Base = LARun::PriceFor(Arrow->ShopCost, Arrow->Rarity, Rules);
	}
	else if (const ULAUpgradeDefinition* Upgrade = Cast<ULAUpgradeDefinition>(Item))
	{
		Base = LARun::PriceFor(Upgrade->ShopCost, Upgrade->Rarity, Rules);
	}
	return LARun::SellPrice(Base, ShopSellRatio);
}

int32 ALAGameState::GetWeaponSellPrice(const ULAArrowDefinition* Weapon, int32 Level) const
{
	if (!Weapon)
	{
		return 0;
	}
	int32 Paid = Weapon->ShopCost;
	for (int32 L = 0; L < Level; ++L)
	{
		Paid += Weapon->GetUpgradeCost(L);
	}
	return FMath::RoundToInt(float(Paid) * ShopSellRatio);
}

void ALAGameState::SetRoute(bool bPending, bool bHard, const FString& EasyText, const FString& HardText)
{
	if (HasAuthority())
	{
		bRoutePending = bPending;
		bRouteHard = bHard;
		RouteEasyText = EasyText;
		RouteHardText = HardText;
		OnRunStateChanged.Broadcast();
	}
}

void ALAGameState::ReplaceOffer(int32 Index, const FLAOffer& Offer)
{
	if (HasAuthority() && Offers.IsValidIndex(Index))
	{
		Offers[Index] = Offer;
		OnRunStateChanged.Broadcast();
	}
}

void ALAGameState::SetStage(int32 InStage, int32 InChapter)
{
	if (HasAuthority())
	{
		Stage = InStage;
		Chapter = InChapter;
	}
}

void ALAGameState::SetArea(ELAArea InArea)
{
	if (HasAuthority())
	{
		Area = InArea;
	}
}

void ALAGameState::SetWeather(ELAWeather InWeather)
{
	if (HasAuthority())
	{
		Weather = InWeather;
	}
}

void ALAGameState::SetShieldOpen(bool bOpen)
{
	if (HasAuthority())
	{
		bShieldOpen = bOpen;
	}
}

void ALAGameState::MarkShopSold(int32 Index)
{
	if (HasAuthority() && ShopOffers.IsValidIndex(Index))
	{
		ShopOffers[Index].bSold = true;
		OnRunStateChanged.Broadcast();
	}
}

void ALAGameState::SetShopOffers(const TArray<FLAOffer>& NewOffers, int32 RerollCost)
{
	if (HasAuthority())
	{
		ShopOffers = NewOffers;
		ShopRerollCost = RerollCost;
		OnRunStateChanged.Broadcast();
	}
}

void ALAGameState::OnRep_RunState()
{
	OnRunStateChanged.Broadcast();
}

void ALAGameState::OnRep_RunOver()
{
	if (bRunOver)
	{
		OnRunOver.Broadcast();
	}
}

void ALAGameState::SetMenuOpen(bool bOpen)
{
	if (HasAuthority() && bMenuOpen != bOpen)
	{
		bMenuOpen = bOpen;
		OnRunStateChanged.Broadcast();
	}
}
