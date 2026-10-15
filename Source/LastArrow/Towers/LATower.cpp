#include "Towers/LATower.h"
#include "Combat/LAHealthComponent.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LALoadoutComponent.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "Player/LAPlayerCharacter.h"
#include "Core/LASfx.h"
#include "Components/StaticMeshComponent.h"
#include "LastArrow.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyRegistry.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/LAArrowProjectile.h"
#include "Weapons/LABowFeelMath.h"
#include "Weapons/LAProjectilePool.h"
#include "World/LALayout.h"
#include "Castle/LATreasureVault.h"
#include "Core/LAGameState.h"
#include "Weapons/LAImpactFx.h"
#include "Weapons/LAImpactFxMath.h"
#include "World/LAShieldDome.h"
#include "World/LACarrierBird.h"
#include "Towers/LACoinBurst.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	constexpr float HeadHeight = 262.f;
	constexpr float MuzzleForward = 78.f;
	constexpr float TurnSpeed = 220.f;   // Grad pro Sekunde

	UStaticMesh* LoadTowerMesh(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Art/Towers/%s.%s"), Name, Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
	}
}

ALATower::ALATower()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetUpdateFrequency(10.f);
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Base"));
	Base->SetupAttachment(Root);
	Base->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Base->SetCanEverAffectNavigation(false);
	HeadPivot = CreateDefaultSubobject<USceneComponent>(TEXT("HeadPivot"));
	HeadPivot->SetupAttachment(Root);
	HeadPivot->SetRelativeLocation(FVector(0.f, 0.f, HeadHeight));
	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(HeadPivot);
	Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Head->SetCanEverAffectNavigation(false);
	Piece = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Piece"));
	Piece->SetupAttachment(Head);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetCanEverAffectNavigation(false);
	Piece->SetCastShadow(false);
	// Bogen, Hand, Sehnen und Arm haengen am Kopf: sie atmen und wippen mit dem Schuetzen
	auto MakePart = [this](TObjectPtr<UStaticMeshComponent>& Slot, const TCHAR* Name)
	{
		Slot = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Slot->SetupAttachment(Head);
		Slot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Slot->SetCanEverAffectNavigation(false);
		Slot->SetCastShadow(false);
	};
	MakePart(ArcherBow, TEXT("ArcherBow"));
	MakePart(ArcherHand, TEXT("ArcherHand"));
	MakePart(StringUp, TEXT("StringUp"));
	MakePart(StringDown, TEXT("StringDown"));
	MakePart(ArcherArm, TEXT("ArcherArm"));
}

void ALATower::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALATower, KindByte);
	DOREPLIFETIME(ALATower, bFrosted);
	DOREPLIFETIME(ALATower, TierRapid);
	DOREPLIFETIME(ALATower, TierPower);
	DOREPLIFETIME(ALATower, TargetModeByte);
	DOREPLIFETIME(ALATower, bPreferAir);
	DOREPLIFETIME_CONDITION(ALATower, HeadYawByte, COND_SkipOwner);
}

void ALATower::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* BaseMesh = LoadTowerMesh(TEXT("SM_LATowerBase")))
	{
		Base->SetStaticMesh(BaseMesh);
	}
	ArcherBow->SetStaticMesh(LoadTowerMesh(TEXT("SM_LAArcherBow")));
	ArcherHand->SetStaticMesh(LoadTowerMesh(TEXT("SM_LAArcherHand")));
	UStaticMesh* UnitTube = LoadTowerMesh(TEXT("SM_LAUnitTube"));
	StringUp->SetStaticMesh(UnitTube);
	StringDown->SetStaticMesh(UnitTube);
	ArcherArm->SetStaticMesh(UnitTube);
	if (UMaterialInterface* Green = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LastArrow/Art/Towers/M_LAArcherGreen.M_LAArcherGreen"), nullptr, LOAD_Quiet | LOAD_NoWarn))
	{
		ArcherArm->SetMaterial(0, Green);
	}
	RefreshVisual();
}

void ALATower::Setup(LATower::EKind InKind)
{
	if (!HasAuthority())
	{
		return;
	}
	Kind = InKind;
	KindByte = uint8(InKind);
	TierRapid = 0;
	TierPower = 0;
	RefreshVisual();
}

bool ALATower::ApplyUpgrade(LATower::EPath Path)
{
	if (!HasAuthority() || !LATower::CanUpgrade(TierRapid, TierPower, Path))
	{
		return false;
	}
	if (Path == LATower::EPath::Rapid)
	{
		++TierRapid;
	}
	else
	{
		++TierPower;
	}
	RefreshVisual();
	return true;
}

void ALATower::ToggleAirPriority()
{
	if (!HasAuthority())
	{
		return;
	}
	bPreferAir = !bPreferAir;
	Target.Reset();
}

void ALATower::CycleTarget()
{
	if (!HasAuthority())
	{
		return;
	}
	TargetMode = LATower::ETarget((int32(TargetMode) + 1) % int32(LATower::ETarget::Count));
	TargetModeByte = uint8(TargetMode);
	Target.Reset();
}

void ALATower::OnRep_Visual()
{
	RefreshVisual();
}

void ALATower::RefreshVisual()
{
	// Je mehr Stufen, desto größer und prächtiger: Sockel breiter und höher, Kopf größer. Schnellfeuer: Fähnchen am Kopf, Durchschlag: Glühkugeln am Sockel
	for (UStaticMeshComponent* Old : Accents)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	Accents.Reset();
	Kind = LATower::EKind(FMath::Clamp<int32>(KindByte, 0, int32(LATower::EKind::Count) - 1));
	const int32 Total = int32(TierRapid) + int32(TierPower);
	// Bis Stufe 2 steht ein Bogenschuetze auf dem Turm, danach eine Ballista; die Tuerme werden nur hoeher, nicht breiter
	bBallista = Kind != LATower::EKind::Bow || TierRapid >= 2 || Total >= 3;   // andere Arten haben immer ihren eigenen Aufsatz
	const float Height = HeadHeight * (1.f + 0.08f * float(Total)) - (bBallista ? 0.f : 12.f);
	// Sonderturme wachsen ueber neue Modelle je Stufe (0..3), nicht nur ueber die Groesse
	const int32 Level = Kind == LATower::EKind::Bow ? 0 : FMath::Clamp((Total + 1) / 2, 0, 3);
	const bool bBigHead = Kind == LATower::EKind::Frost || Kind == LATower::EKind::Mint;   // Eis- und Münzaufsatz sind größer, damit sie von oben und aus der Ferne lesbar sind
	HeadScale = bBallista ? (bBigHead ? 1.35f + 0.02f * float(Total) : 1.f + (Kind == LATower::EKind::Bow ? 0.12f * float(FMath::Max(0, Total - 2)) : 0.03f * float(Total))) : 1.f;
	HeadLift = Height;
	Base->SetRelativeScale3D(FVector(1.f, 1.f, 1.f + 0.08f * float(Total)));
	HeadPivot->SetRelativeLocation(FVector(0.f, 0.f, Height));
	FString HeadName = TEXT("SM_LAArcher");
	FString PieceName;
	switch (Kind)
	{
	case LATower::EKind::Cannon: HeadName = FString::Printf(TEXT("SM_LATowerCannon%d"), Level); PieceName = FString::Printf(TEXT("SM_LATowerCannonBarrel%d"), Level); break;
	case LATower::EKind::Frost: HeadName = FString::Printf(TEXT("SM_LATowerFrost%d"), Level); if (Level >= 2) { PieceName = FString::Printf(TEXT("SM_LATowerFrostShards%d"), Level); } break;
	case LATower::EKind::Mint: HeadName = FString::Printf(TEXT("SM_LATowerMint%d"), Level); PieceName = FString::Printf(TEXT("SM_LATowerMintCoin%d"), Level); break;
	default: HeadName = bBallista ? TEXT("SM_LATowerHead") : TEXT("SM_LAArcher"); break;
	}
	VisualLevel = Level;
	Head->SetStaticMesh(LoadTowerMesh(*HeadName));
	Piece->SetStaticMesh(PieceName.IsEmpty() ? nullptr : LoadTowerMesh(*PieceName));
	Piece->SetVisibility(!PieceName.IsEmpty());
	Head->SetRelativeScale3D(FVector(HeadScale));
	for (UStaticMeshComponent* Part : { ArcherBow.Get(), ArcherHand.Get(), StringUp.Get(), StringDown.Get(), ArcherArm.Get() })
	{
		Part->SetVisibility(!bBallista);
	}
	if (!bBallista)
	{
		UpdateArcherPose();
	}
	auto AddAccent = [this](UStaticMesh* Mesh, const FVector& Location, const FRotator& Rotation, float Scale)
	{
		if (!Mesh)
		{
			return;
		}
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetupAttachment(GetRootComponent());
		Part->SetRelativeLocationAndRotation(Location, Rotation);
		Part->SetRelativeScale3D(FVector(Scale));
		Part->RegisterComponent();
		Accents.Add(Part);
	};
	UStaticMesh* GemMesh = LoadTowerMesh(TEXT("SM_LATowerGem"));
	for (int32 Tier = 0; Tier < int32(TierPower); ++Tier)
	{
		const float Angle = FMath::DegreesToRadians(120.f * Tier + 90.f);
		AddAccent(GemMesh, FVector(FMath::Cos(Angle) * 112.f, FMath::Sin(Angle) * 112.f, 54.f), FRotator::ZeroRotator, 1.f + 0.3f * float(Tier));
	}
	// Vollausbau: grosse Fahne bzw. grosse Gluehkugeln als Krone
	if (TierPower >= 3)
	{
		AddAccent(GemMesh, FVector(0.f, 0.f, Height - 6.f), FRotator::ZeroRotator, 2.4f);
		AddAccent(GemMesh, FVector(0.f, 0.f, 150.f), FRotator::ZeroRotator, 2.0f);
	}
	// Auf dem Server und beim Spieler ohne Replikation steht der Zustand schon in den Feldern
	TargetMode = LATower::ETarget(FMath::Clamp<int32>(TargetModeByte, 0, int32(LATower::ETarget::Count) - 1));
}

int32 ALATower::PickTarget(const TArray<FCandidate>& Candidates, LATower::ETarget Mode)
{
	int32 Best = INDEX_NONE;
	float BestScore = -1e30f;
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		const FCandidate& C = Candidates[Index];
		const float Score = Mode == LATower::ETarget::Strong ? C.Health : (Mode == LATower::ETarget::Close ? -C.Distance : C.Progress);
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Index;
		}
	}
	return Best;
}

void ALATower::GatherPlayerModifiers(TArray<FLAStatModifier>& Out) const
{
	const ULALoadoutComponent* Loadout = nullptr;
	for (TActorIterator<ALAPlayerCharacter> It(GetWorld()); It; ++It)
	{
		Loadout = It->GetLoadout();   // alle Spieler verteidigen dasselbe Schloss: es zählt der erste (Host)
		break;
	}
	if (!Loadout)
	{
		return;
	}
	Out.Append(Loadout->GetMetaModifiers());
	for (const FLAOwnedUpgrade& Owned : Loadout->GetUpgrades())
	{
		const ULAUpgradeDefinition* Def = Owned.Definition;
		if (!Def)
		{
			continue;
		}
		if (Def->Scope == ELAUpgradeScope::Arrow)
		{
			// Pfeil-Upgrades gelten für die Türme der gleichen Art: Frost-Upgrades für den Frostturm, Spreng-Upgrades für die Kanone
			const ULAArrowDefinition* Arrow = Def->TargetArrow;
			bool bFits = !Arrow;
			if (Arrow)
			{
				switch (Kind)
				{
				case LATower::EKind::Frost: bFits = Arrow->FreezeChance > 0.f || Arrow->SlowFactor < 1.f; break;
				case LATower::EKind::Cannon: bFits = Arrow->ExplosionRadius > 0.f; break;
				default: break;
				}
			}
			if (!bFits)
			{
				continue;
			}
		}
		for (int32 Stack = 0; Stack < Owned.Stacks; ++Stack)
		{
			Out.Append(Def->Modifiers);
		}
	}
}

LATower::FStats ALATower::GetEffectiveStats(TArray<FLAStatModifier>* OutMods) const
{
	LATower::FStats Stats = GetStats();
	TArray<FLAStatModifier> Mods;
	GatherPlayerModifiers(Mods);
	if (!Stats.bShoots)
	{
		// Münzturm: Gold-Fähigkeiten (mehr Gold aus Abschüssen) erhöhen auch die Auszahlung
		Stats.GoldPerPayout = FMath::Max(1, LAStats::ResolveCount(float(Stats.GoldPerPayout), Mods, ELAStat::GoldFromKills));
	}
	else
	{
		Stats.Range = LAStats::Resolve(Stats.Range, Mods, ELAStat::Range);
		Stats.Interval = Stats.Interval / FMath::Max(LAStats::Resolve(1.f, Mods, ELAStat::AttackSpeed), 0.2f);
		Stats.Arrows = FMath::Max(1, LAStats::ResolveCount(float(Stats.Arrows), Mods, ELAStat::ProjectileCount));
	}
	if (OutMods)
	{
		*OutMods = MoveTemp(Mods);
	}
	return Stats;
}

namespace
{
	constexpr float AirRangeFactor = 0.55f;   // Reichweite gegen Vögel und getragene Kobolde im Verhältnis zur Bodenreichweite

	bool AliveTarget(const AActor* Actor)
	{
		const ILACombatTarget* Combat = Cast<ILACombatTarget>(Actor);
		return IsValid(Actor) && Combat && Combat->IsAlive();
	}

	/** Bewegung des Ziels fürs Vorhalten: ein getragener Kobold fliegt mit seinem Vogel. */
	FVector VelocityOfTarget(const AActor* Actor)
	{
		if (const ALACarrierBird* Bird = Cast<ALACarrierBird>(Actor))
		{
			return Bird->GetAirVelocity();
		}
		if (const ALADuckBase* Duck = Cast<ALADuckBase>(Actor))
		{
			if (Duck->IsCarried())
			{
				if (const ALACarrierBird* Carrier = Cast<ALACarrierBird>(Duck->GetAttachParentActor()))
				{
					return Carrier->GetAirVelocity();
				}
			}
		}
		return Actor->GetVelocity();
	}
}

AActor* ALATower::FindTarget(const LATower::FStats& Stats) const
{
	const ULAEnemyRegistry* Registry = GetWorld() ? GetWorld()->GetSubsystem<ULAEnemyRegistry>() : nullptr;
	if (!Registry)
	{
		return nullptr;
	}
	const FVector Origin = GetMuzzleLocation();
	TArray<FCandidate> Candidates;
	TArray<AActor*> Targets;
	auto Consider = [&](AActor* Actor, float Progress, bool bAir)
	{
		if (!AliveTarget(Actor) || LALayout::InEnemyFort(Actor->GetActorLocation().X, Actor->GetActorLocation().Y))
		{
			return;
		}
		const float Distance = FVector::Dist(Origin, Actor->GetActorLocation());
		if (Distance > Stats.Range * (bAir ? AirRangeFactor : 1.f))   // Luftziele nur auf kürzere Entfernung
		{
			return;
		}
		FCandidate Candidate;
		Candidate.Id = Targets.Num();
		Candidate.Distance = Distance;
		Candidate.Progress = Progress;
		const ULAHealthComponent* HealthOf = Cast<ILACombatTarget>(Actor)->GetHealthComponent();
		Candidate.Health = HealthOf ? HealthOf->GetHealth() : 0.f;
		Candidate.bAir = bAir;
		Candidates.Add(Candidate);
		Targets.Add(Actor);
	};
	for (ALADuckBase* Duck : Registry->GetDucks())
	{
		if (IsValid(Duck))
		{
			Consider(Duck, Duck->GetLaneProgress(), Duck->IsCarried());   // getragene Kobolde zählen als Luftziele
		}
	}
	for (TActorIterator<ALACarrierBird> It(GetWorld()); It; ++It)
	{
		Consider(*It, It->GetFlownDistance(), true);
	}
	// Zwei Durchgänge: zuerst die bevorzugte Art (Boden oder Luft), dann die andere
	for (const bool bAirPass : { bPreferAir, !bPreferAir })
	{
		TArray<FCandidate> Pool = Candidates.FilterByPredicate([bAirPass](const FCandidate& C) { return C.bAir == bAirPass; });
		// Das beste Ziel nach Modus, aber nur eines, das der Turm auch treffen kann: sonst das nächstbeste
		while (!Pool.IsEmpty())
		{
			const int32 Pick = PickTarget(Pool, TargetMode);
			if (Pick == INDEX_NONE)
			{
				break;
			}
			AActor* Chosen = Targets[Pool[Pick].Id];
			if (HasLineOfFire(Origin, Chosen))
			{
				return Chosen;
			}
			Pool.RemoveAt(Pick);
		}
	}
	return nullptr;
}

FVector ALATower::GetMuzzleLocation() const
{
	static const float FrostTipX[] = { 34.f, 40.f, 46.f, 54.f };   // wie FrostTip() in LABuildTowersCommandlet.cpp
	static const float FrostTipZ[] = { 92.f, 112.f, 136.f, 172.f };
	if (!bBallista)
	{
		return HeadPivot->GetComponentTransform().TransformPosition(FVector(38.f, 8.f, 90.f));   // am Griff des Bogens
	}
	switch (Kind)
	{
	case LATower::EKind::Cannon:
		return HeadPivot->GetComponentLocation() + HeadPivot->GetForwardVector() * (104.f + 14.f * VisualLevel) * HeadScale + FVector(0.f, 0.f, (60.f + 2.f * VisualLevel) * HeadScale);
	case LATower::EKind::Frost:
		return HeadPivot->GetComponentLocation() + HeadPivot->GetForwardVector() * FrostTipX[FMath::Clamp(VisualLevel, 0, 3)] * HeadScale + FVector(0.f, 0.f, FrostTipZ[FMath::Clamp(VisualLevel, 0, 3)] * HeadScale);
	default:
		return HeadPivot->GetComponentLocation() + HeadPivot->GetForwardVector() * MuzzleForward * HeadScale + FVector(0.f, 0.f, 12.f);
	}
}

void ALATower::UpdateArcherPose()
{
	// Zugstaerke: nach dem Schuss ist der Bogen locker, in den letzten Zehntelsekunden vor dem naechsten Schuss wird er gespannt
	const float Interval = GetStats().Interval;
	const float Draw = FMath::Min(0.5f, Interval * 0.55f);
	const float Alpha = FMath::Clamp((TimeSinceShot - (Interval - Draw)) / FMath::Max(Draw, 0.05f), 0.f, 1.f);
	const float Ease = Alpha * Alpha * (3.f - 2.f * Alpha);
	const FVector HandRest(22.f, 8.f, 88.f);
	const FVector HandDrawn(-1.f, 3.f, 92.f);
	const FVector Hand = FMath::Lerp(HandRest, HandDrawn, Ease);
	const FVector TipUp(22.f, 8.f, 132.f);
	const FVector TipDown(22.f, 8.f, 44.f);
	const FVector Shoulder(-8.f, -15.f, 84.f);
	auto Stretch = [](UStaticMeshComponent* Part, const FVector& From, const FVector& To, float Radius)
	{
		const FVector Delta = To - From;
		Part->SetRelativeLocationAndRotation(From, Delta.Rotation());
		Part->SetRelativeScale3D(FVector(FMath::Max(Delta.Size(), 1.f) / 100.f, Radius, Radius));
	};
	Stretch(StringUp, TipUp, Hand, 0.9f);
	Stretch(StringDown, TipDown, Hand, 0.9f);
	Stretch(ArcherArm, Shoulder, Hand, 5.4f);
	ArcherHand->SetRelativeLocation(Hand);
	ArcherHand->SetVisibility(Alpha > 0.03f);   // der Pfeil liegt erst auf, wenn gespannt wird
}

bool ALATower::HasLineOfFire(const FVector& From, const AActor* Victim) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LATowerLineOfFire), false, this);
	if (const ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
	{
		for (ALADuckBase* Duck : Registry->GetDucks())
		{
			Params.AddIgnoredActor(Duck);   // Kobolde im Weg zählen nicht: der Pfeil trifft dann eben den vorderen
		}
	}
	for (TActorIterator<ALAShieldDome> It(GetWorld()); It; ++It)
	{
		Params.AddIgnoredActor(*It);
	}
	for (TActorIterator<ALACarrierBird> It(GetWorld()); It; ++It)
	{
		Params.AddIgnoredActor(*It);
	}
	FHitResult Hit;
	const FVector To = Victim->GetActorLocation() + FVector(0.f, 0.f, 70.f);
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_GameTraceChannel1, Params);   // DD_Projectile: was Pfeile aufhält, hält auch die Schusslinie auf
}

void ALATower::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TimeSinceShot += DeltaSeconds;
	if (HasAuthority() && FrostLeft > 0.f)
	{
		FrostLeft -= DeltaSeconds;
		if (FrostLeft <= 0.f)
		{
			FrostLeft = 0.f;
			bFrosted = false;
		}
	}
	if (bFrosted)
	{
		// Eingefroren: dauernd blaue Splitter am Kopf
		FrostFxTimer -= DeltaSeconds;
		if (FrostFxTimer <= 0.f)
		{
			FrostFxTimer = 0.45f;
			ALAImpactFx::Spawn(GetWorld(), GetActorLocation() + FVector(FMath::FRandRange(-50.0, 50.0), FMath::FRandRange(-50.0, 50.0), HeadLift + FMath::FRandRange(0.0, 120.0)), FVector::UpVector, LAFx::EKind::Ice, FLinearColor(0.5f, 0.85f, 1.f));
		}
	}
	if (!bBallista)
	{
		UpdateArcherPose();
	}
	if (Recoil > 0.f)
	{
		Recoil = FMath::Max(0.f, Recoil - DeltaSeconds * 4.5f);
	}
	{
		const float Kick = Recoil * Recoil;
		if (Kind == LATower::EKind::Cannon)
		{
			// Nur das Rohr ruckt zurueck, die Lafette bleibt stehen
			Head->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
			Piece->SetRelativeLocation(FVector(-30.f * Kick, 0.f, 0.f));
		}
		else if (Kind == LATower::EKind::Frost)
		{
			// Der Hauptkristall pulsiert beim Schuss kurz auf, die Splitter kreisen
			Head->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
			Head->SetRelativeScale3D(FVector(HeadScale * (1.f + 0.14f * Kick)));
			Piece->SetRelativeRotation(FRotator(0.f, FMath::Fmod(GetWorld()->GetTimeSeconds() * 38.f + 200.f * Kick, 360.f), 0.f));
		}
		else if (Kind == LATower::EKind::Mint)
		{
			Head->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		}
		else if (bBallista)
		{
			Head->SetRelativeLocationAndRotation(FVector(-34.f * Kick * HeadScale, 0.f, 0.f), FRotator(4.f * Kick, 0.f, 0.f));
		}
		else
		{
			// Bogenschuetze: atmet, wiegt sich leicht und federt beim Loslassen kurz zurueck
			const float Time = GetWorld()->GetTimeSeconds() + float(GetUniqueID() % 97);
			Head->SetRelativeLocationAndRotation(FVector(-4.f * Kick, 0.f, 0.7f * FMath::Sin(Time * 1.7f)),
				FRotator(1.f * Kick + 0.8f * FMath::Sin(Time * 1.7f), 2.2f * FMath::Sin(Time * 0.65f), 0.f));
		}
	}
	if (Kind == LATower::EKind::Mint)
	{
		// Die grosse Muenze dreht sich langsam, schneller kurz nach einer Auszahlung; das Gestell steht still
		Piece->SetRelativeRotation(FRotator(0.f, FMath::Fmod(GetWorld()->GetTimeSeconds() * 38.f + 360.f * Recoil, 360.f), 0.f));
		Piece->SetRelativeScale3D(FVector(1.f + 0.16f * Recoil * Recoil));   // Aufblitzen bei der Auszahlung
	}
	if (!HasAuthority())
	{
		// Clients: den Kopf zum übertragenen Winkel drehen
		if (Kind == LATower::EKind::Mint)
		{
			return;
		}
		const float Wanted = float(HeadYawByte) * (360.f / 256.f);
		HeadYaw = FMath::FixedTurn(HeadYaw, Wanted, TurnSpeed * 1.5f * DeltaSeconds);
		HeadPivot->SetRelativeRotation(FRotator(0.f, HeadYaw, 0.f));
		return;
	}

	LATower::FStats Stats = GetEffectiveStats(&ActiveMods);
	const float FrostSlow = bFrosted ? 0.12f : 1.f;   // fast eingefroren: nur noch ein Achtel der Leistung
	if (bFrosted)
	{
		Stats.Range *= 0.7f;
	}
	if (!Stats.bShoots)
	{
		// Muenzturm: nur waehrend einer Welle laeuft die Presse, dann kommt Gold in die Schatzkammer
		const ALAGameState* MintState = GetWorld()->GetGameState<ALAGameState>();
		if (MintState && MintState->GetRunPhase() == ELARunPhase::Wave)
		{
			MintTimer += DeltaSeconds * FrostSlow;
			if (MintTimer >= Stats.PayoutInterval)
			{
				MintTimer -= Stats.PayoutInterval;
				if (ALATreasureVault* Vault = MintState->GetVault())
				{
					Vault->AddGold(Stats.GoldPerPayout);
					TotalPaid += Stats.GoldPerPayout;
					Multicast_Payout(Stats.GoldPerPayout);
				}
			}
		}
		return;
	}
	Cooldown = FMath::Max(0.f, Cooldown - DeltaSeconds * FrostSlow);
	RetargetTimer -= DeltaSeconds;
	if (RetargetTimer <= 0.f || !Target.IsValid() || !AliveTarget(Target.Get()))
	{
		RetargetTimer = 0.25f;
		Target = FindTarget(Stats);
	}
	if (!Target.IsValid())
	{
		return;
	}
	const FVector Origin = HeadPivot->GetComponentLocation();
	const FVector ToTarget = Target->GetActorLocation() - Origin;
	if (ToTarget.Size() > Stats.Range * 1.05f)
	{
		Target.Reset();
		return;
	}
	// Kopf zum Ziel drehen; geschossen wird, wenn er in etwa steht
	const float WantedYaw = FMath::UnwindDegrees(FMath::RadiansToDegrees(FMath::Atan2(ToTarget.Y, ToTarget.X)) - GetActorRotation().Yaw);
	HeadYaw = FMath::FixedTurn(HeadYaw, WantedYaw, TurnSpeed * DeltaSeconds);
	HeadPivot->SetRelativeRotation(FRotator(0.f, HeadYaw, 0.f));
	HeadYawByte = uint8(FMath::RoundToInt(FMath::Fmod(HeadYaw + 360.f, 360.f) * (256.f / 360.f)) & 0xFF);
	if (Cooldown <= 0.f && FMath::Abs(FMath::FindDeltaAngleDegrees(HeadYaw, WantedYaw)) < 12.f)
	{
		Fire(Target.Get(), Stats);
		Cooldown = Stats.Interval;
	}
}

void ALATower::Fire(AActor* Victim, const LATower::FStats& Stats)
{
	if (!Victim)
	{
		return;
	}
	++ShotsFired;
	// Mehrere Pfeile als Salve: kurz hintereinander, jeder mit gleicher Kraft auf dasselbe Ziel (kein Fächer, der am Ziel vorbeigeht)
	const float SalvoGap = Kind == LATower::EKind::Cannon ? 0.4f : 0.14f;
	LaunchArrow(Victim, Stats);
	for (int32 Index = 1; Index < Stats.Arrows; ++Index)
	{
		FTimerHandle Handle;
		const TWeakObjectPtr<AActor> Weak(Victim);
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Weak, Stats]()
		{
			if (AActor* Next = Weak.Get(); AliveTarget(Next))
			{
				LaunchArrow(Next, Stats);
			}
		}), SalvoGap * float(Index), false);
	}
}

namespace
{
	FLinearColor ShotColor(uint8 ShotKind)
	{
		switch (ShotKind)
		{
		case 3: return FLinearColor(1.f, 0.55f, 0.2f);
		case 2: return FLinearColor(0.35f, 0.85f, 1.f);
		case 1: return FLinearColor(1.f, 0.4f, 0.1f);
		default: return FLinearColor(1.f, 0.95f, 0.75f);
		}
	}
}

void ALATower::LaunchArrow(AActor* Victim, const LATower::FStats& Stats)
{
	ULAProjectilePool* Pool = GetWorld()->GetSubsystem<ULAProjectilePool>();
	if (!Pool || !Victim)
	{
		return;
	}
	const FVector Muzzle = GetMuzzleLocation();
	const LABowFeel::FLead Lead = LABowFeel::ComputeLead(Muzzle, Stats.Speed, Stats.Gravity, Victim->GetActorLocation() + FVector(0.0, 0.0, 70.0), VelocityOfTarget(Victim));
	const FVector Dir = (Lead.AimPoint - Muzzle).GetSafeNormal();

	FLAArrowPayload Payload;
	Payload.Damage = Stats.Damage;
	Payload.GravityScale = Stats.Gravity;
	Payload.CritChance = Stats.CritChance;
	Payload.PierceLeft = Stats.Pierce;
	Payload.BurnDps = Stats.BurnDps;
	Payload.BurnDuration = Stats.BurnDuration;
	Payload.ExplosionRadius = Stats.ExplosionRadius;
	Payload.ExplosionDamage = Stats.ExplosionDamage;
	Payload.SlowFactor = Stats.SlowFactor;
	Payload.SlowDuration = Stats.SlowDuration;
	Payload.FreezeChance = Stats.FreezeChance;
	Payload.FreezeDuration = Stats.FreezeDuration;
	ULAArrowDefinition::ResolveModifiers(Payload, ActiveMods);   // Fähigkeiten des Spielers wirken wie beim Bogen
	Payload.ArrowKind = Kind == LATower::EKind::Frost ? 2 : (Stats.ExplosionRadius > 0.f ? 3 : (Stats.BurnDps > 0.f ? 1 : 0));
	Payload.Color = ShotColor(Payload.ArrowKind);
	Payload.ProjectileKind = Kind == LATower::EKind::Cannon ? 2 : 0;   // der Kanonenturm schießt Kanonenkugeln
	if (ALAArrowProjectile* Arrow = Pool->Acquire(ALAArrowProjectile::StaticClass(), this))
	{
		Arrow->Launch(Muzzle, Dir, Stats.Speed, Payload, false);
	}
	Recoil = 1.f;
	TimeSinceShot = 0.f;
	Multicast_Shot(Muzzle, Dir, Stats.Speed, Payload.ArrowKind, Stats.Gravity);
	ULASfxSubsystem::PlayAt(this, Kind == LATower::EKind::Cannon ? ELASfx::ReleaseFull : ELASfx::ReleaseLight, Muzzle, 0.8f, Kind == LATower::EKind::Cannon ? 0.7f : 0.85f);
}

void ALATower::ApplyFrost(float Seconds, const FVector& From)
{
	if (!HasAuthority())
	{
		return;
	}
	FrostLeft = FMath::Max(FrostLeft, Seconds);
	bFrosted = true;
	Target.Reset();
	Multicast_FrostBolt(From);
}

void ALATower::Multicast_FrostBolt_Implementation(const FVector& From)
{
	// Eisstrahl vom Zauberer zum Turm: eine Kette blauer Splitter
	const FVector To = GetActorLocation() + FVector(0.0, 0.0, HeadLift + 40.0);
	for (int32 Step = 0; Step <= 10; ++Step)
	{
		ALAImpactFx::Spawn(GetWorld(), FMath::Lerp(From, To, float(Step) / 10.f), FVector::UpVector, LAFx::EKind::Ice, FLinearColor(0.5f, 0.85f, 1.f));
	}
	ULASfxSubsystem::PlayAt(this, ELASfx::ReleaseLight, To, 0.7f, 1.8f);
}

void ALATower::Multicast_Payout_Implementation(int32 Amount)
{
	ALACoinBurst::Spawn(GetWorld(), GetActorLocation() + FVector(0.0, 0.0, HeadLift + 150.0), Amount);
	Recoil = 1.f;
	const FVector At = GetActorLocation() + FVector(0.0, 0.0, HeadLift + 80.0);
	ALAImpactFx::Spawn(GetWorld(), At, FVector::UpVector, LAFx::EKind::Spark, FLinearColor(1.f, 0.8f, 0.2f));
	ULASfxSubsystem::PlayAt(this, ELASfx::StickGround, At, 0.5f, 1.7f);
}

void ALATower::Multicast_Shot_Implementation(const FVector& Muzzle, const FVector& Dir, float Speed, uint8 ShotKind, float Gravity)
{
	Recoil = 1.f;
	TimeSinceShot = 0.f;
	if (HasAuthority())
	{
		return;   // der Server hat den echten Pfeil schon
	}
	ULAProjectilePool* Pool = GetWorld()->GetSubsystem<ULAProjectilePool>();
	if (!Pool)
	{
		return;
	}
	FLAArrowPayload Payload;
	Payload.GravityScale = Gravity;
	Payload.ArrowKind = ShotKind;
	Payload.Color = ShotColor(ShotKind);
	Payload.ProjectileKind = Kind == LATower::EKind::Cannon ? 2 : 0;
	if (ALAArrowProjectile* Arrow = Pool->Acquire(ALAArrowProjectile::StaticClass(), this))
	{
		Arrow->Launch(Muzzle, Dir, Speed, Payload, true);
	}
	ULASfxSubsystem::PlayAt(this, ShotKind == 3 ? ELASfx::ReleaseFull : ELASfx::ReleaseLight, Muzzle, 0.8f, ShotKind == 3 ? 0.7f : 0.85f);
}
