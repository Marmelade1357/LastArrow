#include "Towers/LATowerSite.h"
#include "Castle/LATreasureVault.h"
#include "Components/StaticMeshComponent.h"
#include "Core/LAGameState.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Towers/LATower.h"

ALATowerSite::ALATowerSite()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Marker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Marker"));
	Marker->SetupAttachment(GetRootComponent());
	Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Marker->SetCanEverAffectNavigation(false);
	Marker->SetCastShadow(false);
}

void ALATowerSite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALATowerSite, Tower);
}

void ALATowerSite::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Towers/SM_LATowerSite.SM_LATowerSite"), nullptr, LOAD_Quiet | LOAD_NoWarn))
	{
		Marker->SetStaticMesh(Mesh);
	}
	OnRep_Tower();
}

void ALATowerSite::OnRep_Tower()
{
	// Mit Turm verschwindet der Marker (der Sockel des Turms steht an seiner Stelle)
	Marker->SetVisibility(Tower == nullptr);
}

ALATowerSite* ALATowerSite::FindNearest(const UWorld* World, const FVector& Location, float MaxDistance)
{
	ALATowerSite* Best = nullptr;
	float BestDistance = MaxDistance;
	for (TActorIterator<ALATowerSite> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetActorLocation(), Location);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = *It;
		}
	}
	return Best;
}

bool ALATowerSite::Perform(ELATowerAction Action)
{
	if (!HasAuthority())
	{
		return false;
	}
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	ALATreasureVault* Vault = State ? State->GetVault() : nullptr;
	if (!Vault)
	{
		return false;
	}
	if (Action == ELATowerAction::UpgradeAllRapid || Action == ELATowerAction::UpgradeAllPower)
	{
		// Alle Türme eine Stufe auf einem Weg: der Reihe nach, solange das Gold reicht (die billigsten zuerst wäre gleich, die Stufen sind gleich teuer je Weg)
		const ELATowerAction Single = Action == ELATowerAction::UpgradeAllRapid ? ELATowerAction::UpgradeRapid : ELATowerAction::UpgradePower;
		bool bAny = false;
		for (TActorIterator<ALATowerSite> It(GetWorld()); It; ++It)
		{
			if (It->HasTower())
			{
				bAny |= It->Perform(Single);
			}
		}
		return bAny;
	}
	switch (Action)
	{
	case ELATowerAction::Build:
	case ELATowerAction::BuildCannon:
	case ELATowerAction::BuildFrost:
	case ELATowerAction::BuildMint:
	{
		if (Tower)
		{
			return false;
		}
		const LATower::EKind Kind = Action == ELATowerAction::BuildCannon ? LATower::EKind::Cannon
			: (Action == ELATowerAction::BuildFrost ? LATower::EKind::Frost : (Action == ELATowerAction::BuildMint ? LATower::EKind::Mint : LATower::EKind::Bow));
		if (!Vault->SpendGold(LATower::BuildCost(Kind), 0))
		{
			return false;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.Owner = this;
		Tower = GetWorld()->SpawnActor<ALATower>(GetActorLocation(), GetActorRotation(), Params);
		if (!Tower)
		{
			Vault->AddGold(LATower::BuildCost(Kind));
			return false;
		}
		Tower->Setup(Kind);
		OnRep_Tower();
		return true;
	}
	case ELATowerAction::UpgradeRapid:
	case ELATowerAction::UpgradePower:
	{
		if (!Tower)
		{
			return false;
		}
		const LATower::EPath Path = Action == ELATowerAction::UpgradeRapid ? LATower::EPath::Rapid : LATower::EPath::Power;
		if (!LATower::CanUpgrade(Tower->GetTier(LATower::EPath::Rapid), Tower->GetTier(LATower::EPath::Power), Path))
		{
			return false;
		}
		const int32 Cost = LATower::UpgradeCost(Tower->GetKind(), Path, Tower->GetTier(Path) + 1);
		if (!Vault->SpendGold(Cost, 0))
		{
			return false;
		}
		return Tower->ApplyUpgrade(Path);
	}
	case ELATowerAction::Sell:
	{
		if (!Tower)
		{
			return false;
		}
		Vault->AddGold(Tower->GetSellValue());
		Tower->Destroy();
		Tower = nullptr;
		OnRep_Tower();
		return true;
	}
	case ELATowerAction::ToggleAir:
		if (!Tower)
		{
			return false;
		}
		Tower->ToggleAirPriority();
		return true;
	case ELATowerAction::CycleTarget:
		if (!Tower)
		{
			return false;
		}
		Tower->CycleTarget();
		return true;
	}
	return false;
}

void ALATowerSite::CountUpgradable(const UWorld* World, LATower::EPath Path, int32& OutCount, int32& OutCost)
{
	OutCount = 0;
	OutCost = 0;
	for (TActorIterator<ALATowerSite> It(World); It; ++It)
	{
		const ALATower* Tower = It->GetTower();
		if (Tower && LATower::CanUpgrade(Tower->GetTier(LATower::EPath::Rapid), Tower->GetTier(LATower::EPath::Power), Path))
		{
			++OutCount;
			OutCost += LATower::UpgradeCost(Tower->GetKind(), Path, Tower->GetTier(Path) + 1);
		}
	}
}
