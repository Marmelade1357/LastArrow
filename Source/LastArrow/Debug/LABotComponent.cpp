#include "Debug/LABotComponent.h"
#include "Castle/LADefenseStructure.h"
#include "Combat/LAHealthComponent.h"
#include "Run/LARunDirector.h"
#include "LastArrow.h"
#include "Arrows/LAArrowDefinition.h"
#include "Castle/LATreasureVault.h"
#include "Core/LAGameState.h"
#include "Data/LADuckTypeData.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyRegistry.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Weapons/LABowComponent.h"
#include "Weapons/LABowFeelMath.h"
#include "EngineUtils.h"
#include "Towers/LATower.h"
#include "Towers/LATowerSite.h"

ULABotComponent::ULABotComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

bool ULABotComponent::IsEnabled()
{
#if UE_BUILD_SHIPPING
	return false;
#else
	static const bool bEnabled = FParse::Param(FCommandLine::Get(), TEXT("LABot"));
	return bEnabled;
#endif
}

ALADuckBase* ULABotComponent::PickTarget(const FVector& From) const
{
	const ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>();
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	const ALATreasureVault* Vault = State ? State->GetVault() : nullptr;
	if (!Registry)
	{
		return nullptr;
	}
	ALADuckBase* Best = nullptr;
	float BestScore = -1e9f;
	for (ALADuckBase* Duck : Registry->GetDucks())
	{
		if (!IsValid(Duck) || !Duck->IsAlive() || !Duck->IsShootable())
		{
			continue;
		}
		const float DistToMe = FVector::Dist(Duck->GetActorLocation(), From);
		if (DistToMe > 5600.f || DistToMe < 300.f)   // weiter weg verfehlt auch ein guter Schuetze und verschwendet nur den Koecher
		{
			continue;
		}
		// Gefährlich ist, wer dem Schloss nah ist, Beute trägt oder heilt
		float Score = -FVector::Dist(Duck->GetActorLocation(), Vault ? Vault->GetActorLocation() : From) * 0.01f;
		Score += Duck->GetCarriedGold() > 0 ? 40.f : 0.f;
		if (Duck->GetTypeData() && Duck->GetTypeData()->HealAmount > 0.f)
		{
			Score += 25.f;
		}
		Score -= DistToMe * 0.002f;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Duck;
		}
	}
	return Best;
}

int32 ULABotComponent::PickKind(const ULABowComponent& Bow, const ALADuckBase& Target) const
{
	const ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>();
	int32 Cluster = 0;
	if (Registry)
	{
		for (ALADuckBase* Other : Registry->GetDucks())
		{
			if (IsValid(Other) && Other != &Target && Other->IsAlive() && FVector::Dist(Other->GetActorLocation(), Target.GetActorLocation()) < 600.f)
			{
				++Cluster;
			}
		}
	}
	int32 BestKind = 0;
	float BestScore = -1e9f;
	for (int32 Kind = 0; Kind < Bow.GetKindCount(); ++Kind)
	{
		if (!Bow.IsKindAvailable(Kind))
		{
			continue;
		}
		const int32 Cost = Bow.GetKindCost(Kind);
		if (Bow.IsAmmoEnabled() && Bow.GetArrowsLeft() < Cost)
		{
			continue;
		}
		float Score = 2.5f;
		if (const ULAArrowDefinition* Def = Bow.GetDefinition(Kind))
		{
			Score = 2.5f;
			Score += Def->ExplosionRadius > 0.f ? 1.5f + Cluster * 1.5f : 0.f;
			Score += Def->ChainJumps > 0 ? 0.5f + Cluster * 1.2f : 0.f;
			Score += Def->SplitCount > 0 ? Cluster * 0.8f : 0.f;
			Score += Def->RicochetCount > 0 ? Cluster * 0.8f : 0.f;
			Score += Def->PierceCount > 0 ? 0.5f + Cluster * 0.4f : 0.f;
			Score += Def->ExtraProjectiles > 0 ? 0.8f : 0.f;
			Score += (Def->BleedDps > 0.f || Def->BurnDps > 0.f) ? 0.4f : 0.f;
			Score += Def->FreezeChance > 0.f ? 0.5f : 0.f;
			Score -= Def->MagnetRadius > 0.f ? 1.5f : 0.f;
		}
		Score -= 0.35f * float(Cost) - 0.35f;
		if (Score > BestScore)
		{
			BestScore = Score;
			BestKind = Kind;
		}
	}
	return BestKind;
}

void ULABotComponent::ManageTowers(float DeltaTime)
{
	// Der Bot gibt sein Gold fuer Tuerme aus (wie ein Spieler mit Turmfenster): erst alle Plaetze bebauen, dann abwechselnd
	// "alle Tuerme" Schnellfeuer und Durchschlag eine Stufe hoeher. -LABotNoTowers schaltet das ab.
	static const bool bOff = FParse::Param(FCommandLine::Get(), TEXT("LABotNoTowers"));
	TowerTimer -= DeltaTime;
	if (bOff || TowerTimer > 0.f || !GetOwner()->HasAuthority())
	{
		return;
	}
	TowerTimer = 1.5f;
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	ALATreasureVault* Vault = State ? const_cast<ALATreasureVault*>(State->GetVault()) : nullptr;
	if (!Vault)
	{
		return;
	}
	// Tore zuerst: zerstörte oder stark beschädigte Tore sofort reparieren (wie ein Spieler mit Turmfenster); -LABotNoRepair schaltet das ab
	static const bool bNoRepair = FParse::Param(FCommandLine::Get(), TEXT("LABotNoRepair"));
	if (!bNoRepair)
	{
		ALADefenseStructure* Worst = nullptr;
		for (TActorIterator<ALADefenseStructure> It(GetWorld()); It; ++It)
		{
			const int32 Cost = It->GetRepairCost();
			if (Cost <= 0 || (!It->IsDestroyed() && It->GetHealth()->GetHealthPercent() > 0.6f))
			{
				continue;
			}
			if (!Worst || (It->IsDestroyed() && !Worst->IsDestroyed()))
			{
				Worst = *It;
			}
		}
		if (Worst && Vault->GetGold() >= Worst->GetRepairCost() + 20 && Vault->SpendGold(Worst->GetRepairCost(), 0))
		{
			Worst->Repair();
			UE_LOG(LogLastArrow, Display, TEXT("BALANCE Bot repariert ein Tor"));
			return;
		}
	}
	// Leere Plaetze zuerst, naechster zum Burgtor in der Mitte vor
	ALATowerSite* Empty = nullptr;
	for (TActorIterator<ALATowerSite> It(GetWorld()); It; ++It)
	{
		if (!It->HasTower() && (!Empty || FMath::Abs(It->GetActorLocation().Y) < FMath::Abs(Empty->GetActorLocation().Y)))
		{
			Empty = *It;
		}
	}
	if (Empty)
	{
		// Der Bot baut gemischt: jeder dritte Platz Kanone, jeder vierte Frost, Muenzturm nur am aeussersten Platz mit viel Gold
		int32 Built = 0;
		for (TActorIterator<ALATowerSite> It(GetWorld()); It; ++It)
		{
			Built += It->HasTower() ? 1 : 0;
		}
		const ELATowerAction Wanted = Built % 4 == 2 ? ELATowerAction::BuildCannon : (Built % 4 == 3 ? ELATowerAction::BuildFrost : ELATowerAction::Build);
		const LATower::EKind Kind = Wanted == ELATowerAction::BuildCannon ? LATower::EKind::Cannon : (Wanted == ELATowerAction::BuildFrost ? LATower::EKind::Frost : LATower::EKind::Bow);
		if (Vault->GetGold() >= LATower::BuildCost(Kind) + 20)
		{
			Empty->Perform(Wanted);
		}
		return;
	}
	// Alle bebaut: eine Stufe fuer alle, abwechselnd die beiden Wege
	if (!Empty)
	{
		const LATower::EPath Path = bNextRapid ? LATower::EPath::Rapid : LATower::EPath::Power;
		int32 Count = 0;
		int32 Cost = 0;
		ALATowerSite::CountUpgradable(GetWorld(), Path, Count, Cost);
		if (Count == 0)
		{
			bNextRapid = !bNextRapid;
			// Türme sind ausgebaut: das übrige Gold geht in die Burg (Herz heilen, Herz ausbauen, Tore verstärken)
			for (TActorIterator<ALARunDirector> DirIt(GetWorld()); DirIt; ++DirIt)
			{
				const uint8 Order[] = { uint8(Vault->GetHeartPercent() < 0.7f ? 0 : 2), 1, 2, 0 };
				for (const uint8 Kind : Order)
				{
					if (Vault->GetGold() >= 120 + 20 && DirIt->BuyCastleUpgrade(Kind))
					{
						UE_LOG(LogLastArrow, Display, TEXT("BALANCE Bot baut die Burg aus (Art %d)"), int32(Kind));
						break;
					}
				}
				break;
			}
			return;
		}
		if (Vault->GetGold() >= Cost + 20)
		{
			for (TActorIterator<ALATowerSite> It(GetWorld()); It; ++It)
			{
				It->Perform(bNextRapid ? ELATowerAction::UpgradeRapid : ELATowerAction::UpgradePower);
			}
			bNextRapid = !bNextRapid;
		}
	}
}

void ULABotComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!IsEnabled())
	{
		return;
	}
	ULABowComponent* Bow = GetOwner()->FindComponentByClass<ULABowComponent>();
	const APawn* Pawn = Cast<APawn>(GetOwner());
	AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (!Bow || !Controller)
	{
		return;
	}

	ManageTowers(DeltaTime);

	FVector CamLoc;
	FRotator CamRot;
	Controller->GetPlayerViewPoint(CamLoc, CamRot);
	ALADuckBase* Target = PickTarget(CamLoc);
	static double LastReport = 0.0;
	if (GetWorld()->GetTimeSeconds() - LastReport > 5.0)
	{
		LastReport = GetWorld()->GetTimeSeconds();
		const ULAEnemyRegistry* Reg = GetWorld()->GetSubsystem<ULAEnemyRegistry>();
		UE_LOG(LogTemp, Display, TEXT("BALANCE BotStatus: Spieler %s, Ziele %d, Ziel %s, Pfeile %d, haelt %d"), *CamLoc.ToCompactString(), Reg ? Reg->GetDucks().Num() : -1, Target ? *Target->GetActorLocation().ToCompactString() : TEXT("keins"), Bow->GetArrowsLeft(), bHolding);
	}
	if (!Target)
	{
		if (bHolding)
		{
			Bow->ReleaseFire();
			bHolding = false;
		}
		return;
	}

	// Vorhalt mit der Geschwindigkeit und Schwerkraft eines vollen Zuges (oder Schnellschusses bei Nähe)
	const FLABowStats& Stats = Bow->GetStats();
	const float Distance = FVector::Dist(CamLoc, Target->GetActorLocation());
	const bool bQuick = Distance < 2200.f;
	const float Charge = bQuick ? 0.f : 1.f;
	const float Speed = FMath::Lerp(Stats.MinSpeed, Stats.MaxSpeed, Charge);
	const float Gravity = FMath::Lerp(Stats.MinGravity, Stats.MaxGravity, Charge);
	const FVector TargetPos = Target->GetActorLocation() + FVector(0.0, 0.0, 70.0);
	const LABowFeel::FLead Lead = LABowFeel::ComputeLead(CamLoc, Speed, Gravity, TargetPos, Target->GetVelocity());
	// Ungenauigkeit: -LABotError=Grad (Standardabweichung, pro Schuss neu gezogen) macht aus dem Zielhilfe-Bot einen menschlicheren Spieler
	FRotator Aim = (Lead.AimPoint - CamLoc).Rotation();
	Aim.Yaw += AimErrorYaw;
	Aim.Pitch += AimErrorPitch;
	Controller->SetControlRotation(Aim);

	if (!bHolding)
	{
		// Der Koecher fuellt sich nur langsam: bei wenig Pfeilen nur noch nahe Ziele (sicherer Treffer) beschiessen
		if (Bow->IsAmmoEnabled() && Bow->GetArrowsLeft() < 4 && Distance > 2600.f)
		{
			return;
		}
		Bow->SelectKind(PickKind(*Bow, *Target));
		if (Bow->CanAffordSelected())
		{
			static const float ErrorDeg = []() { float V = 0.f; FParse::Value(FCommandLine::Get(), TEXT("LABotError="), V); return V; }();
			AimErrorYaw = ErrorDeg * FMath::FRandRange(-1.7f, 1.7f);     // grob normalverteilt: Standardabweichung = ErrorDeg
			AimErrorPitch = ErrorDeg * FMath::FRandRange(-1.7f, 1.7f);
			Bow->PressFire();
			bHolding = true;
			HoldStart = GetWorld()->GetTimeSeconds();
		}
		return;
	}
	if (bQuick || Bow->GetCharge() >= 0.97f || GetWorld()->GetTimeSeconds() - HoldStart > 1.5)
	{
		Bow->ReleaseFire();
		bHolding = false;
	}
}
