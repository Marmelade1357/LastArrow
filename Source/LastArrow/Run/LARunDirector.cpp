#include "Run/LARunDirector.h"
#include "Arrows/LAArrowDefinition.h"
#include "Enemies/LAAffix.h"
#include "Arrows/LALoadoutComponent.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "Castle/LAGoldMine.h"
#include "Castle/LATreasureVault.h"
#include "Core/LAGameState.h"
#include "Data/LADuckTypeData.h"
#include "Debug/LATestSpawner.h"
#include "LastArrow.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyLane.h"
#include "Run/LAChapterMath.h"
#include "Kismet/GameplayStatics.h"
#include "Towers/LATowerSite.h"
#include "Towers/LATower.h"
#include "World/LACarrierBird.h"
#include "World/LAShopBuilding.h"
#include "Arrows/LAWeaponCatalog.h"
#include "Debug/LAStudio.h"
#include "Run/LARunSave.h"
#include "World/LATerrainMath.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "World/LALayout.h"
#include "Enemies/LAEnemyRegistry.h"
#include "EngineUtils.h"
#include "Components/SplineComponent.h"
#include "NavigationSystem.h"
#include "Misc/CommandLine.h"
#include "Castle/LADefenseStructure.h"
#include "Debug/LAShowcase.h"
#include "Debug/LAEnvTour.h"
#include "Characters/LACharacterLibrary.h"
#include "Debug/LABotComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Meta/LAMetaSubsystem.h"
#include "Combat/LAHealthComponent.h"

ALARunDirector::ALARunDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	bReplicates = false;   // nur Server; der Zustand läuft über ALAGameState

	PlanAsset = TSoftObjectPtr<ULARunPlan>(FSoftObjectPath(TEXT("/Game/LastArrow/Data/Runs/DA_Run_Forest.DA_Run_Forest")));
	PoolAsset = TSoftObjectPtr<ULALootPool>(FSoftObjectPath(TEXT("/Game/LastArrow/Data/Runs/DA_Pool_Main.DA_Pool_Main")));
	BalanceAsset = TSoftObjectPtr<ULABalanceData>(FSoftObjectPath(TEXT("/Game/LastArrow/Data/Runs/DA_Balance.DA_Balance")));
	// Bauplätze der Goldminen im Schlosshof (relativ zur Schatzkammer, Werte aus dem Level abgelesen)
}

void ALARunDirector::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() || bStarted)
	{
		return;
	}
#if !UE_BUILD_SHIPPING
	// Kobold-Schaufenster (-LAShowcase=<Art|All>): keine Wellen, nur die Vorführung
	if (FParse::Param(FCommandLine::Get(), TEXT("LAShowcase")) || FCommandLine::Get() && FString(FCommandLine::Get()).Contains(TEXT("-LAShowcase=")))
	{
		bStarted = false;
		SetActorTickEnabled(false);
		for (TActorIterator<ALATestSpawner> It(GetWorld()); It; ++It)
		{
			It->Destroy();   // der Platzhalter-Spawner würde sonst Kobolde ins Bild schicken
		}
		GetWorld()->SpawnActor<ALAShowcase>(FVector::ZeroVector, FRotator::ZeroRotator);
		return;
	}
#endif
#if !UE_BUILD_SHIPPING
	// Entwicklung: Bot, Schnelllauf, Einstieg mitten im Plan oder -LANoMenu starten ohne Hauptmenü
	const bool bSkipMenu = FParse::Param(FCommandLine::Get(), TEXT("LABot")) || FParse::Param(FCommandLine::Get(), TEXT("LAQuickRun"))
		|| FParse::Param(FCommandLine::Get(), TEXT("LANoMenu")) || FString(FCommandLine::Get()).Contains(TEXT("-LAEnvTour=")) || FParse::Param(FCommandLine::Get(), TEXT("LATrailer")) || FParse::Param(FCommandLine::Get(), TEXT("LAStudio")) || FString(FCommandLine::Get()).Contains(TEXT("-LAStartStep="));
	const bool bForceMenu = FString(FCommandLine::Get()).Contains(TEXT("-LABuilder"));
#else
	const bool bSkipMenu = false;
	const bool bForceMenu = false;
#endif
	if (FParse::Param(FCommandLine::Get(), TEXT("LAStudio")))
	{
		GetWorld()->SpawnActor<ALAStudio>(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (FString(FCommandLine::Get()).Contains(TEXT("-LAEnvTour=")) || FParse::Param(FCommandLine::Get(), TEXT("LATrailer")))
	{
		GetWorld()->SpawnActor<ALAEnvTour>(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (!bSkipMenu || bForceMenu)
	{
		if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
		{
			bAwaitingMenu = true;
			State->SetMenuOpen(true);
			for (TActorIterator<ALATestSpawner> It(GetWorld()); It; ++It)
			{
				It->Destroy();   // der Platzhalter-Spawner würde sonst hinter dem Menü Kobolde losschicken
			}
			return;
		}
	}
	StartFromMenu();
}

void ALARunDirector::StartFromMenu(ELAArea Area)
{
	if (!HasAuthority() || bStarted)
	{
		return;
	}
#if !UE_BUILD_SHIPPING
	// Entwicklung: -LAArea=<Nummer> wählt das Gebiet ohne Menü (Bot, Bildschirmfotos)
	int32 ForcedArea = -1;
	if (FParse::Value(FCommandLine::Get(), TEXT("LAArea="), ForcedArea))
	{
		Area = LAArea::FromIndex(ForcedArea);
	}
#endif
	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		State->SetMenuOpen(false);
		State->SetArea(Area);
	}
	bAwaitingMenu = false;
	StartArea = Area;
	{
		// Pläne aller Gebiete für den Gebietswechsel nach dem Boss (fehlt einer, bleibt das Gebiet dabei)
		AreaPlans.Reset();
		ULARunPlan* ForestPlan = PlanAsset.LoadSynchronous();
		ULARunPlan* SwampPlan = TSoftObjectPtr<ULARunPlan>(FSoftObjectPath(LAArea::PlanPath(ELAArea::Swamp))).LoadSynchronous();
		if (ForestPlan && SwampPlan)
		{
			// Frostland und Aschland haben eigene Pläne mit eigenen Bossen; fehlen sie, springt der Plan des Waldes beziehungsweise des Sumpfes ein
			ULARunPlan* FrostPlan = TSoftObjectPtr<ULARunPlan>(FSoftObjectPath(LAArea::PlanPath(ELAArea::Frost))).LoadSynchronous();
			ULARunPlan* EmberPlan = TSoftObjectPtr<ULARunPlan>(FSoftObjectPath(LAArea::PlanPath(ELAArea::Ember))).LoadSynchronous();
			AreaPlans.Add(ELAArea::Forest, ForestPlan);
			AreaPlans.Add(ELAArea::Frost, FrostPlan ? FrostPlan : ForestPlan);
			AreaPlans.Add(ELAArea::Swamp, SwampPlan);
			AreaPlans.Add(ELAArea::Ember, EmberPlan ? EmberPlan : SwampPlan);
		}
	}
	if (Area != ELAArea::Forest)
	{
		// Anderes Gebiet: dessen Wellenplan; fehlt er, bleibt der Standardplan
		TSoftObjectPtr<ULARunPlan> AreaPlan{FSoftObjectPath(LAArea::PlanPath(Area))};
		if (ULARunPlan* AreaLoaded = AreaPlan.LoadSynchronous())
		{
			StartRun(AreaLoaded, PoolAsset.LoadSynchronous(), true);
			return;
		}
		UE_LOG(LogLastArrow, Warning, TEXT("RunDirector: Wellenplan für %s fehlt, es startet der Plan des Waldes."), LAArea::Name(Area));
	}
	if (ULARunPlan* Loaded = PlanAsset.LoadSynchronous())
	{
		StartRun(Loaded, PoolAsset.LoadSynchronous(), true);
	}
	else
	{
		UE_LOG(LogLastArrow, Warning, TEXT("RunDirector: kein Wellenplan (DA_Run_Forest) gefunden, es startet keine Welle."));
	}
}

void ALARunDirector::StartRun(ULARunPlan* InPlan, ULALootPool* InPool, bool bInEndless)
{
	if (!HasAuthority() || !InPlan)
	{
		return;
	}
	bEndless = bInEndless;
	BasePlan = InPlan;
	// Der endlose Run hängt Kapitel an: dafür arbeitet er auf einer Kopie, das Asset bleibt unberührt
	Plan = bEndless ? DuplicateObject<ULARunPlan>(InPlan, this) : InPlan;
	Stage = 0;
	Chapter = 0;
	ChapterFirst = { 0 };
	GateBaseHealth = 0.f;
	if (ALAGameState* LevelState = GetWorld()->GetGameState<ALAGameState>())
	{
		LevelState->SetCastleLevels(0, 0);
	}
	Pool = InPool;
	bStarted = true;

	// Balancing-Tabelle übernehmen (fehlt sie, bleiben die Standardwerte)
	BalanceData = BalanceAsset.LoadSynchronous();
	Balance = LARun::FBalance();
	if (BalanceData)
	{
		for (int32 i = 0; i < 5; ++i)
		{
			if (BalanceData->RarityWeights.IsValidIndex(i)) { Balance.RarityWeight[i] = BalanceData->RarityWeights[i]; }
			if (BalanceData->RarityPriceMultipliers.IsValidIndex(i)) { Balance.RarityPriceMul[i] = BalanceData->RarityPriceMultipliers[i]; }
		}
		Balance.DepthRareBoost = BalanceData->DepthRareBoost;
		ShopReserve = BalanceData->ShopReserve;
		PityAfter = BalanceData->PityAfter;
		RecentMemory = BalanceData->RecentMemory;
		ShopOfferCount = BalanceData->ShopOfferCount;
		ShopRerollBase = BalanceData->ShopRerollBase;
		ShopRerollStep = BalanceData->ShopRerollStep;
		ShopSellRatio = BalanceData->ShopSellRatio;
		EasyHealth = BalanceData->EasyHealthScale;
		EasyCount = BalanceData->EasyCountScale;
		HardHealth = BalanceData->HardHealthScale;
		HardCount = BalanceData->HardCountScale;
		HardGold = BalanceData->HardGoldScale;
		HardDepthBoost = BalanceData->HardRewardDepthBoost;
	}
	Rng.Initialize(FMath::Rand());
	AffixRng.Initialize(FMath::Rand());

	// Wege einmal einsammeln und ordnen (Mitte, Süd, Nord, Süd außen, ...), damit Lane-Nummern im Plan stabil sind
	CollectLanes();
	if (bEndless)
	{
		SpawnTowerSites(-1, 1);   // Turmplätze der ersten Stufe (nur im echten Spiel, nicht in Tests)
#if !UE_BUILD_SHIPPING
		if (FParse::Param(FCommandLine::Get(), TEXT("LATowerDemo")))
		{
			// Entwicklung: baut nach 5 s auf den Plätzen Türme und verbessert sie verschieden (Bilder, Prüfung im echten Spiel)
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				const ALAGameState* GS = GetWorld()->GetGameState<ALAGameState>();
				if (GS && GS->GetVault())
				{
					GS->GetVault()->AddGold(5000);
				}
				int32 Index = 0;
				int32 DemoMode = 0;
				DemoMode = FParse::Param(FCommandLine::Get(), TEXT("LATowerKinds")) ? 2 : 0;   // 2: Sonderturme (Kanone, Frost, Muenze) auf allen Stufen
				for (TActorIterator<ALATowerSite> It(GetWorld()); It; ++It, ++Index)
				{
					const bool bTrailerDemo = FParse::Param(FCommandLine::Get(), TEXT("LATrailer"));
					if (DemoMode == 2 || bTrailerDemo)
					{
						static const ELATowerAction Kinds[] = {ELATowerAction::BuildCannon, ELATowerAction::BuildFrost, ELATowerAction::BuildMint};
						static const int32 Levels[] = {6, 6, 6, 6, 6, 6};
						It->Perform(Kinds[Index % 3]);
						for (int32 Step = 0; Step < Levels[Index % 6]; ++Step)
						{
							It->Perform(Step % 2 ? ELATowerAction::UpgradePower : ELATowerAction::UpgradeRapid);
						}
						continue;
					}
					const bool bBuilt = It->Perform(ELATowerAction::Build);
					const int32 Steps = Index % 4 == 3 ? 6 : Index % 4;   // 0 = Grundturm, 1..2 = etwas verbessert, 6 = voll ausgebaut (3 + 3)
					for (int32 Step = 0; Step < Steps; ++Step)
					{
						It->Perform(Step < 3 ? ELATowerAction::UpgradeRapid : (Index % 4 == 3 ? ELATowerAction::UpgradePower : (Index % 2 ? ELATowerAction::UpgradeRapid : ELATowerAction::UpgradePower)));
					}
					UE_LOG(LogTemp, Display, TEXT("LATowerDemo Platz %d (%.0f,%.0f) gebaut=%d Stufen=%d Gold=%d"), Index, It->GetActorLocation().X, It->GetActorLocation().Y, bBuilt, Steps, GS && GS->GetVault() ? GS->GetVault()->GetGold() : -1);
				}
			}), 5.f, false);
		}
#endif
	}
#if !UE_BUILD_SHIPPING
	// Entwicklung: -LAStage=<0..2> startet mit ausgebauter Burg (Bilder, Bot)
	int32 DevStage = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("LAStage="), DevStage) && DevStage > 0)
	{
		ExpandCastle(DevStage);
	}
#endif

	// Der Platzhalter-Spawner hat ausgedient
	for (TActorIterator<ALATestSpawner> It(GetWorld()); It; ++It)
	{
		It->Destroy();
	}

	TActorIterator<ALATreasureVault> VaultIt(GetWorld());
	Vault = VaultIt ? *VaultIt : nullptr;
	if (Vault)
	{
		Vault->OnHeartDestroyed.AddUniqueDynamic(this, &ALARunDirector::HandleVaultEmptied);
		if (BalanceData)
		{
			Vault->ConfigureStart(BalanceData->StartGold, BalanceData->StartHeart);
			for (TActorIterator<ALADefenseStructure> GateIt(GetWorld()); GateIt; ++GateIt)
			{
				GateIt->GetHealth()->SetMaxHealth(BalanceData->GateHealth, true);
			}
		}
		// Meta-Bonus auf das Startgold (Architektur 8)
		if (const ULAMetaSubsystem* Meta = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULAMetaSubsystem>() : nullptr)
		{
			const int32 Boosted = FMath::RoundToInt(Meta->ResolveStat(ELAStat::StartGold, float(Vault->GetStartGold())));
			Vault->AddGold(Boosted - Vault->GetGold());
		}
	}

	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		State->SetShopReserve(ShopReserve);
		State->SetKillGoldScale(BalanceData ? BalanceData->KillGoldScale : 1.f);
	}

	StepIndex = -1;
	WaveNumber = 0;
	if (ALAGameState* RulesState = GetWorld()->GetGameState<ALAGameState>())
	{
		RulesState->SetShopRules(Balance.RarityPriceMul, 5, ShopSellRatio);
	}
	RollShop();
#if !UE_BUILD_SHIPPING
	float TimeScale = 1.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("LATimeScale="), TimeScale) && TimeScale > 0.f)
	{
		GetWorld()->GetWorldSettings()->SetTimeDilation(TimeScale);
	}
#endif
#if !UE_BUILD_SHIPPING
	int32 StartStep = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("LAStartStep="), StartStep))
	{
		StepIndex = FMath::Clamp(StartStep, 0, Plan->Steps.Num() - 1) - 1;   // Entwicklung: mitten im Plan einsteigen
	}
	// -LAStartChapter=N steigt im Kapitel N ein (Burg, Gebiet und Pläne wie nach N-1 Bossen), -LAStartGold=G gibt Gold dazu (Balancing-Läufe des Bots)
	int32 StartChapter = 0;
	int32 StartGold = 0;
	FParse::Value(FCommandLine::Get(), TEXT("LAStartGold="), StartGold);
	if (StartGold > 0 && Vault)
	{
		Vault->AddGold(StartGold);
	}
	if (FParse::Value(FCommandLine::Get(), TEXT("LAStartChapter="), StartChapter) && StartChapter > 1 && bEndless)
	{
		JumpToChapter(StartChapter);
		return;
	}
#endif
	AdvanceStep();
}

void ALARunDirector::HandleVaultEmptied()
{
	Phase = ELARunPhase::Failed;
	SetActorTickEnabled(false);
	BotDecide(0.f);
	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		State->SetRunState(Phase, FMath::Max(StepIndex, 0), Plan ? Plan->Steps.Num() : 0, WaveNumber, TEXT("Das Herz des Schlosses ist zerstört"), 0.0);
	}
}

void ALARunDirector::CollectLanes()
{
	Lanes.Reset();
	for (TActorIterator<ALAEnemyLane> It(GetWorld()); It; ++It)
	{
		Lanes.Add(*It);
	}
	// Ordnung nach dem Tor: Mitte, dann abwechselnd Süd und Nord, je weiter außen desto später
	auto Key = [](const ALAEnemyLane& Lane)
	{
		const ALADefenseStructure* Gate = Lane.GetBlockingStructure();
		const double Y = Gate ? Gate->GetActorLocation().Y : Lane.GetPointLocation(Lane.GetNumPoints() - 1).Y;
		return FMath::Abs(Y) * 2.0 + (Y > 0.0 ? 1.0 : 0.0);
	};
	Lanes.Sort([&Key](const ALAEnemyLane& A, const ALAEnemyLane& B) { return Key(A) < Key(B); });
}

void ALARunDirector::SpawnTowerSites(int32 FromSide, int32 ToSide)
{
	for (int32 Side = FromSide; Side <= ToSide; ++Side)
	{
		for (const FVector2D& Spot : LATower::SitesForSide(Side))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			GetWorld()->SpawnActor<ALATowerSite>(FVector(Spot.X, Spot.Y, LATerrain::Height(Spot.X, Spot.Y)), FRotator(0.f, 0.f, 0.f), Params);
		}
	}
}

void ALARunDirector::ExpandCastle(int32 NewStage)
{
	if (!HasAuthority())
	{
		return;
	}
	NewStage = FMath::Clamp(NewStage, 0, LALayout::MaxStage);
	while (Stage < NewStage)
	{
		++Stage;
		// Die beiden neuen Seiten: Tor, Weg und Fluchtpunkt (der Weg endet wie die alten in der Beutezone vor der Schatzkammer)
		SpawnTowerSites(-(Stage + 1), -(Stage + 1));
		SpawnTowerSites(Stage + 1, Stage + 1);
		for (const int32 Side : { -(Stage + 1), Stage + 1 })
		{
			const double GateY = LALayout::GateY(Side);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ALADefenseStructure* Gate = GetWorld()->SpawnActor<ALADefenseStructure>(FVector(-8500.0, GateY, 200.0), FRotator::ZeroRotator, Params);
			if (Gate)
			{
				Gate->SetActorScale3D(FVector(1.f, 0.8333f, 0.8f));
				if (BalanceData)
				{
					Gate->GetHealth()->SetMaxHealth(GetGateMaxHealth(), true);
				}
			}
			ALAEnemyLane* Lane = GetWorld()->SpawnActor<ALAEnemyLane>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
			if (Lane)
			{
				TArray<FVector> Points;
				for (const FVector2D& Point : LALayout::Lane(Side))
				{
					Points.Add(FVector(Point.X, Point.Y, 0.0));
				}
				const double Sign = FMath::Sign(double(Side));
				// Im Hof erst an der Treppenreihe vorbei nach hinten, dann an der Rückwand entlang zur Beutezone
				Points.Add(FVector(-8900.0, GateY, 0.0));
				Points.Add(FVector(-9650.0, GateY, 0.0));
				Points.Add(FVector(-9650.0, 200.0 * Sign, 0.0));
				Lane->SetLanePoints(Points);
				Lane->SetBlockingStructure(Gate);
			}
		}
	}
	CollectLanes();
	// Das Navigationsvolumen reicht ursprünglich bis y = ±4500; die äußeren Wege der Stufe 2 liegen weiter draußen
	if (Stage >= 2)
	{
		for (TActorIterator<ANavMeshBoundsVolume> It(GetWorld()); It; ++It)
		{
			const FBox Bounds = It->GetComponentsBoundingBox(true);
			const FVector Scale = It->GetActorScale3D();
			if (Bounds.IsValid && Bounds.Max.Y < 6500.0)
			{
				const double Factor = 7400.0 / FMath::Max(Bounds.Max.Y, 1.0);
				It->SetActorScale3D(FVector(Scale.X, Scale.Y * Factor, Scale.Z));
				if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
				{
					Nav->OnNavigationBoundsUpdated(*It);
				}
			}
		}
	}
	// Goldminen ruecken mit den Seitenmauern nach aussen
	for (int32 Index = 0; Index < Mines.Num(); ++Index)
	{
		if (ALAGoldMine* Mine = Mines[Index])
		{
			const FVector Site = LALayout::MineSite(Index, Stage);
			Mine->SetActorLocationAndRotation(Site, (FVector(Site.X, 0.0, 0.0) - Site).GetSafeNormal2D().Rotation());
		}
	}
	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		State->SetStage(Stage, Chapter);
	}
	UE_LOG(LogLastArrow, Log, TEXT("Burg ausgebaut: Stufe %d, %d Wege"), Stage, Lanes.Num());
}

bool ALARunDirector::TryAppendChapter()
{
	if (!bEndless || !BasePlan || !Plan)
	{
		return false;
	}
	++Chapter;
	ExpandCastle(LAChapter::StageAfter(Chapter));
	// Nach jedem Boss ein anderes Gebiet: dessen Plan, dessen Optik, dessen Licht
	const ELAArea NewArea = AreaPlans.Num() > 0 ? LAArea::InChapter(StartArea, Chapter) : StartArea;
	const ULARunPlan* Source = AreaPlans.Num() > 0 && AreaPlans.Contains(NewArea) ? AreaPlans[NewArea].Get() : BasePlan.Get();
	ChapterFirst.SetNum(Chapter + 1);
	ChapterFirst[Chapter] = Plan->Steps.Num();
	Plan->Steps.Append(LAChapter::Build(Source->Steps, Chapter, AreaPlans.Num() > 0 ? FString(LAArea::Name(NewArea)) : FString()));
	Plan->MaxAlive = LAChapter::MaxAliveFor(BasePlan->MaxAlive, Chapter);
	ApplyChapterArea(Chapter);
	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		State->SetStage(Stage, Chapter);
	}
	UE_LOG(LogLastArrow, Log, TEXT("Kapitel %d beginnt: Burgstufe %d, %d Schritte"), Chapter + 1, Stage, Plan->Steps.Num());
	return true;
}

void ALARunDirector::ApplyChapterArea(int32 ChapterIndex)
{
	if (AreaPlans.Num() == 0)
	{
		return;
	}
	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		const ELAArea NewArea = LAArea::InChapter(StartArea, ChapterIndex);
		if (State->GetArea() != NewArea)
		{
			State->SetArea(NewArea);
			UE_LOG(LogLastArrow, Log, TEXT("Neues Gebiet: %s (Kapitel %d)"), LAArea::Name(NewArea), ChapterIndex + 1);
		}
	}
}

bool ALARunDirector::JumpToChapter(int32 ChapterNumber, int32 AbsoluteStep)
{
	if (!HasAuthority() || !bStarted || !Plan || !BasePlan || Phase == ELARunPhase::Failed)
	{
		return false;
	}
	const int32 Target = FMath::Clamp(ChapterNumber - 1, 0, 60);
	if (Target > 0 && !bEndless)
	{
		return false;
	}
	if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
	{
		for (ALADuckBase* Duck : TArray<TObjectPtr<ALADuckBase>>(Registry->GetDucks()))
		{
			if (Duck)
			{
				Duck->Destroy();
			}
		}
	}
	while (Chapter < Target && TryAppendChapter())
	{
	}
	const int32 Base = BasePlan->Steps.Num();
	const int32 First = Target <= 0 ? 0 : (ChapterFirst.IsValidIndex(Target) ? ChapterFirst[Target] : Base + (Target - 1) * (Base + 1));
	ApplyChapterArea(Target);
	const int32 Wanted = AbsoluteStep != INDEX_NONE ? AbsoluteStep : First;
	StepIndex = FMath::Clamp(Wanted, 0, Plan->Steps.Num() - 1) - 1;
	UE_LOG(LogLastArrow, Log, TEXT("Sprung zu Kapitel %d (Schritt %d)"), Target + 1, First);
	Phase = ELARunPhase::Reward;   // verlässt die laufende Welle sauber; AdvanceStep setzt die Phase neu
	AdvanceStep();
	return true;
}

bool ALARunDirector::SaveRun(const ULALoadoutComponent* Loadout, FString& OutSummary) const
{
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	if (!HasAuthority() || !bStarted || !Plan || !Vault || !Loadout || !State || Phase == ELARunPhase::Failed)
	{
		return false;
	}
	ULARunSave* Save = Cast<ULARunSave>(UGameplayStatics::CreateSaveGameObject(ULARunSave::StaticClass()));
	Save->Area = int32(State->GetArea());
	Save->Chapter = Chapter + 1;
	Save->Step = FMath::Max(StepIndex, 0);
	Save->Wave = WaveNumber;
	Save->Gold = Vault->GetGold();
	Save->Heart = Vault->GetHeart();
	for (int32 i = 0; i < Loadout->GetSlotCount(); ++i)
	{
		const ULAArrowDefinition* Arrow = Loadout->GetSlot(i);
		Save->Arrows.Add(Arrow ? Arrow->GetPathName() : FString());
	}
	for (const FLAOwnedUpgrade& Owned : Loadout->GetUpgrades())
	{
		if (Owned.Definition)
		{
			Save->Upgrades.Add(Owned.Definition->GetPathName());
			Save->UpgradeStacks.Add(Owned.Stacks);
		}
	}
	for (TActorIterator<ALATowerSite> It(GetWorld()); It; ++It)
	{
		const ALATower* Tower = It->GetTower();
		if (!Tower)
		{
			continue;
		}
		FLASavedTower& Out = Save->Towers.AddDefaulted_GetRef();
		Out.Site = FVector2D(It->GetActorLocation().X, It->GetActorLocation().Y);
		Out.Kind = uint8(Tower->GetKind());
		Out.Rapid = uint8(Tower->GetTier(LATower::EPath::Rapid));
		Out.Power = uint8(Tower->GetTier(LATower::EPath::Power));
		Out.Target = uint8(Tower->GetTargetMode());
	}
	if (!Save->Write())
	{
		return false;
	}
	OutSummary = FString::Printf(TEXT("Kapitel %d, Welle %d, %d Gold, %d Türme"), Save->Chapter, Save->Wave, Save->Gold, Save->Towers.Num());
	UE_LOG(LogLastArrow, Log, TEXT("Run gespeichert: %s"), *OutSummary);
	return true;
}

bool ALARunDirector::ResumeRun(const ULARunSave* Save, ULALoadoutComponent* Loadout)
{
	if (!HasAuthority() || !Save || !Loadout)
	{
		return false;
	}
	// Das gespeicherte Gebiet ist das des gespeicherten Kapitels: daraus folgt das Gebiet, in dem der Lauf begann
	const int32 N = int32(ELAArea::Count);
	const int32 StartIndex = ((Save->Area - (FMath::Max(Save->Chapter, 1) - 1)) % N + N) % N;
	StartFromMenu(LAArea::FromIndex(StartIndex));
	if (!bStarted || !Vault)
	{
		return false;
	}
	// Bogen: Pfeile in ihre Slots, Verbesserungen mit ihren Stufen
	Loadout->ResetRun();
	for (int32 i = 0; i < Save->Arrows.Num() && i < Loadout->GetSlotCount(); ++i)
	{
		ULAArrowDefinition* Arrow = Save->Arrows[i].IsEmpty() ? nullptr : LoadObject<ULAArrowDefinition>(nullptr, *Save->Arrows[i], nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (i == 0 && !Arrow)
		{
			continue;   // der Basis-Pfeil bleibt
		}
		Loadout->SetSlot(i, Arrow);
	}
	for (int32 i = 0; i < Save->Upgrades.Num(); ++i)
	{
		if (ULAUpgradeDefinition* Upgrade = LoadObject<ULAUpgradeDefinition>(nullptr, *Save->Upgrades[i], nullptr, LOAD_Quiet | LOAD_NoWarn))
		{
			for (int32 Stack = 0; Stack < Save->UpgradeStacks[i]; ++Stack)
			{
				Loadout->AddUpgrade(Upgrade);
			}
		}
	}
	SyncHeartAndMines();
	// Kapitel und Schritt (legt fehlende Kapitel samt Burgausbau und Turmplätzen an)
	JumpToChapter(Save->Chapter, Save->Step);
	// Türme: erst mit reichlich Gold bauen, danach Gold und Herz auf den gespeicherten Stand setzen
	Vault->AddGold(100000);
	for (const FLASavedTower& Saved : Save->Towers)
	{
		for (TActorIterator<ALATowerSite> It(GetWorld()); It; ++It)
		{
			if (It->HasTower() || FVector2D::DistSquared(FVector2D(It->GetActorLocation().X, It->GetActorLocation().Y), Saved.Site) > 50.f * 50.f)
			{
				continue;
			}
			static const ELATowerAction Builds[] = {ELATowerAction::Build, ELATowerAction::BuildCannon, ELATowerAction::BuildFrost, ELATowerAction::BuildMint};
			It->Perform(Builds[FMath::Clamp<int32>(Saved.Kind, 0, 3)]);
			for (int32 i = 0; i < Saved.Rapid; ++i)
			{
				It->Perform(ELATowerAction::UpgradeRapid);
			}
			for (int32 i = 0; i < Saved.Power; ++i)
			{
				It->Perform(ELATowerAction::UpgradePower);
			}
			for (int32 i = 0; i < int32(Saved.Target) && It->GetTower(); ++i)
			{
				It->Perform(ELATowerAction::CycleTarget);
			}
			break;
		}
	}
	const int32 Now = Vault->GetGold();
	if (Now > Save->Gold)
	{
		Vault->StealGold(Now - Save->Gold);
	}
	else
	{
		Vault->AddGold(Save->Gold - Now);
	}
	const float HeartNow = Vault->GetHeart();
	if (HeartNow > Save->Heart)
	{
		Vault->DamageHeart(HeartNow - Save->Heart);
	}
	else
	{
		Vault->HealHeart(Save->Heart - HeartNow);
	}
	UE_LOG(LogLastArrow, Log, TEXT("Run fortgesetzt: Kapitel %d, Schritt %d, %d Gold"), Save->Chapter, Save->Step, Save->Gold);
	return true;
}

void ALARunDirector::DevSkipStep()
{
	if (!HasAuthority() || !bStarted || !Plan || !Plan->Steps.IsValidIndex(StepIndex))
	{
		return;
	}
	if (Phase == ELARunPhase::Wave)
	{
		NextEvent = Schedule.Num();
		if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
		{
			for (ALADuckBase* Duck : TArray<TObjectPtr<ALADuckBase>>(Registry->GetDucks()))
			{
				if (Duck)
				{
					Duck->Destroy();
				}
			}
		}
	}
	else
	{
		SkipPhase();
	}
}

void ALARunDirector::AdvanceStep()
{
	++StepIndex;
	if (Plan && StepIndex >= Plan->Steps.Num() && TryAppendChapter())
	{
		// Neues Kapitel: der Schritt an dieser Stelle ist jetzt die Belohnung zum Auftakt
	}
	if (!Plan || StepIndex >= Plan->Steps.Num())
	{
		Phase = ELARunPhase::AreaComplete;
		PhaseEndTime = 0.0;
		PublishState();
		SetActorTickEnabled(false);
		UE_LOG(LogLastArrow, Log, TEXT("Gebiet geschafft"));
		BotDecide(0.f);
		return;
	}

	const FLARunStep& Step = Plan->Steps[StepIndex];
	const bool bFight = Step.Type == ELARunStepType::Wave || Step.Type == ELARunStepType::Elite || Step.Type == ELARunStepType::Boss;
#if !UE_BUILD_SHIPPING
	static const bool bQuick = FParse::Param(FCommandLine::Get(), TEXT("LAQuickRun"));
#else
	const bool bQuick = false;
#endif
	if (bFight && Step.PrepTime > 0.f && !bQuick)
	{
		Phase = ELARunPhase::Prep;
		// Die Welle startet erst, wenn der Spieler es will (Taste F); nur der Test-Bot wartet auf die Zeit
		bool bManual = true;
#if !UE_BUILD_SHIPPING
		bManual = !ULABotComponent::IsEnabled();
#endif
		PhaseEndTime = bManual ? 0.0 : GetWorld()->GetTimeSeconds() + Step.PrepTime;
		// Vor normalen Wellen wählt der Spieler die Route; der Test-Bot nimmt -LABotRoute=hard oder die leichte
		bRouteApplies = Step.Type == ELARunStepType::Wave;
		bRouteHard = false;
		bRoutePending = bRouteApplies && bManual;
		if (bRouteApplies && !bManual)
		{
			bRouteHard = FString(FCommandLine::Get()).Contains(TEXT("-LABotRoute=hard"));
		}
		PublishRoute();
		PublishState();
		return;
	}
	bRouteApplies = false;
	bRoutePending = false;
	PublishRoute();
	BeginStep();
}

void ALARunDirector::BeginStep()
{
	const FLARunStep& Step = Plan->Steps[StepIndex];
	PhaseEndTime = 0.0;
	StepStartTime = GetWorld()->GetTimeSeconds();
	switch (Step.Type)
	{
	case ELARunStepType::Reward:
	case ELARunStepType::Shop:
		BeginOffers(Step);
		break;
	default:
		BeginWave(Step);
		break;
	}
}

void ALARunDirector::BeginWave(const FLARunStep& Step)
{
	// Erst losschicken, wenn das NavMesh steht (höchstens 30 s warten), sonst bleiben die ersten Kobolde stehen
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		if (!bNavRebuilt)
		{
			// Das in der Karte gespeicherte NavMesh kann lückenhaft sein (Umbenennen, Speichern im Editor): einmal pro Start komplett neu bauen
			bNavRebuilt = true;
			Nav->Build();
			NavWaited = 1.f;
			Phase = ELARunPhase::Prep;
			PhaseEndTime = GetWorld()->GetTimeSeconds() + 1.5;
			PublishState();
			return;
		}
		NavWaited += 1.f;
		if (Nav->IsNavigationBuildInProgress() && NavWaited < 30.f)
		{
			Phase = ELARunPhase::Prep;
			PhaseEndTime = GetWorld()->GetTimeSeconds() + 1.0;
			PublishState();
			return;
		}
		NavWaited = 0.f;
	}
	Phase = ELARunPhase::Wave;
	++WaveNumber;
	// Elite und Boss: Das Schild des Feindes öffnet sich zu Beginn kurz, der Spieler kann sie am Austritt beschießen
	if (Step.Type == ELARunStepType::Elite || Step.Type == ELARunStepType::Boss)
	{
		ShieldOpenLeft = ShieldOpenSeconds;
		SetShieldOpen(true);
	}
	if (ALAGameState* WeatherState = GetWorld()->GetGameState<ALAGameState>())
	{
		WeatherState->SetWeather(Step.Weather);
	}
	WaveGroups = BuildRouteGroups(Step, bRouteApplies, bRouteHard);
	WaveHealthFactor = bRouteApplies ? (bRouteHard ? HardHealth : EasyHealth) : 1.f;
	bLastWaveHard = bRouteApplies && bRouteHard;
	bRouteApplies = false;
	bRoutePending = false;
	PublishRoute();
	if (Step.Type == ELARunStepType::Wave)
	{
		// Eigene Kobolde aus dem Character Builder mischen sich in normale Wellen
		if (ULACharacterLibrary* Library = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULACharacterLibrary>() : nullptr)
		{
			for (const FLAKoboldRecipe* Recipe : Library->GetRunRecipes())
			{
				if (StepIndex >= Recipe->FromStep && Recipe->PerWave > 0)
				{
					FLAWaveGroup Custom;
					Custom.Type = Library->BuildType(*Recipe);
					Custom.Count = Recipe->PerWave;
					Custom.StartDelay = 3.f;
					Custom.Interval = 2.5f;
					WaveGroups.Add(Custom);
				}
			}
		}
	}
	TArray<LARun::FSchedGroup> Groups;
	for (const FLAWaveGroup& Group : WaveGroups)
	{
		LARun::FSchedGroup G;
		G.Count = Group.Type ? Group.Count : 0;
		G.StartDelay = Group.StartDelay;
		G.Interval = Group.Interval;
		G.Lane = Group.Lane;
		Groups.Add(G);
	}
	Schedule = LARun::BuildSchedule(Groups, Lanes.Num());
	NextEvent = 0;
	Clock = 0.f;
	PublishState();

	// Diagnose: ohne NavMesh stehen die Kobolde still
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation Projected;
		const bool bOnNav = Lanes.Num() > 0 && Nav->ProjectPointToNavigation(Lanes[0]->GetPointLocation(0), Projected, FVector(300.f, 300.f, 500.f));
		UE_LOG(LogLastArrow, Log, TEXT("Welle %d: NavMesh wird gebaut: %d, Spawn auf NavMesh: %d"), WaveNumber, Nav->IsNavigationBuildInProgress() ? 1 : 0, bOnNav ? 1 : 0);
	}
}

void ALARunDirector::BeginOffers(const FLARunStep& Step)
{
	Phase = Step.Type == ELARunStepType::Shop ? ELARunPhase::Shop : ELARunPhase::Reward;
	RollOffers(Step);
	PublishState();
}

void ALARunDirector::CompleteStep()
{
	LogBalance(TEXT("Schritt geschafft"));
	ShieldOpenLeft = 0.f;
	SetShieldOpen(false);
	if (ALAGameState* WeatherState = GetWorld()->GetGameState<ALAGameState>())
	{
		WeatherState->SetWeather(ELAWeather::Clear);
	}
	const FLARunStep& Step = Plan->Steps[StepIndex];
	if (Step.BonusGold > 0 && Vault)
	{
		Vault->AddGold(FMath::RoundToInt(float(Step.BonusGold) * (BalanceData ? BalanceData->StepBonusScale : 1.f) * (bLastWaveHard && Step.Type == ELARunStepType::Wave ? HardGold : 1.f) * (Step.Weather != ELAWeather::Clear ? 1.15f : 1.f)));   // Wetter: +15 % Gold
	}
	// Das Herz erholt sich ein wenig nach jedem Kampfschritt
	if (Vault && BalanceData && BalanceData->HeartRegenPerFightStep > 0.f && (Step.Type == ELARunStepType::Wave || Step.Type == ELARunStepType::Elite || Step.Type == ELARunStepType::Boss))
	{
		Vault->HealHeart(BalanceData->HeartRegenPerFightStep);
	}
	// Goldminen (Upgrade): Gold nach jedem geschafften Kampfschritt
	if (Vault && (Step.Type == ELARunStepType::Wave || Step.Type == ELARunStepType::Elite || Step.Type == ELARunStepType::Boss))
	{
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			if (const ULALoadoutComponent* Loadout = FindLoadout(PC->GetPawn()))
			{
				const int32 Mine = FMath::RoundToInt(Loadout->ResolveGlobal(ELAStat::GoldPerWave, 0.f));
				if (Mine > 0)
				{
					Vault->AddGold(Mine);
				}
			}
		}
	}
	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		State->SetOffers({});
	}
	if (Step.Type == ELARunStepType::Wave || Step.Type == ELARunStepType::Elite || Step.Type == ELARunStepType::Boss)
	{
		RollShop();   // nach jeder Welle neue Waren
	}
	AdvanceStep();
}

void ALARunDirector::PublishState()
{
	ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	if (!State || !Plan)
	{
		return;
	}
	const FString Title = Plan->Steps.IsValidIndex(StepIndex) ? Plan->Steps[StepIndex].Title.ToString() : FString();
	State->SetRunState(Phase, StepIndex, Plan->Steps.Num(), WaveNumber, Title, PhaseEndTime);
}

void ALARunDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bStarted || !Plan)
	{
		return;
	}
	SyncHeartAndMines();
	BotDecide(DeltaSeconds);
	switch (Phase)
	{
	case ELARunPhase::Prep:
#if !UE_BUILD_SHIPPING
		{
			// -LAAutoStart=<Sekunden>: drückt in der Vorbereitung nach der Zeit selbst "Nächste Welle starten" (wie F), für Läufe ohne Mensch
			float AutoStart = 0.f;
			static float PrepWaited = 0.f;
			if (PhaseEndTime <= 0.0 && FParse::Value(FCommandLine::Get(), TEXT("LAAutoStart="), AutoStart))
			{
				PrepWaited += DeltaSeconds;
				if (PrepWaited >= AutoStart)
				{
					PrepWaited = 0.f;
					SkipPhase();
					break;
				}
			}
		}
#endif
		if (PhaseEndTime > 0.0 && !bRoutePending && GetWorld()->GetTimeSeconds() >= PhaseEndTime)
		{
			BeginStep();
		}
		break;
	case ELARunPhase::Wave:
		TickWave(DeltaSeconds);
		break;
	case ELARunPhase::Reward:
	case ELARunPhase::Shop:
#if !UE_BUILD_SHIPPING
		{
			// Schnelllauf (-LAQuickRun): nach ein paar Sekunden automatisch wählen bzw. weiter, damit Tests nicht auf Klicks warten
			static const bool bQuickRun = FParse::Param(FCommandLine::Get(), TEXT("LAQuickRun"));
			if (bQuickRun)
			{
				QuickWait += DeltaSeconds;
				if (QuickWait > 7.f)
				{
					QuickWait = 0.f;
					if (Phase == ELARunPhase::Reward)
					{
						ChooseOffer(GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr, 0);
					}
					else
					{
						ContinueFromShop();
					}
				}
			}
		}
#endif
		break;
	default:
		break;
	}
}

void ALARunDirector::LogBalance(const TCHAR* What) const
{
#if !UE_BUILD_SHIPPING
	if (!ULABotComponent::IsEnabled() || !Vault || !Plan || !Plan->Steps.IsValidIndex(StepIndex))
	{
		return;
	}
	int32 GatesUp = 0;
	int32 GatesAll = 0;
	for (TActorIterator<ALADefenseStructure> It(GetWorld()); It; ++It)
	{
		GatesUp += It->IsDestroyed() ? 0 : 1;
		++GatesAll;
	}
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	UE_LOG(LogLastArrow, Display, TEXT("BALANCE %s | Schritt %d (%s) | Dauer %.0f s | Herz %.0f/%.0f | Gold %d | Abschuesse %d | Tore %d/%d"),
		What, StepIndex, *Plan->Steps[StepIndex].Title.ToString(), GetWorld()->GetTimeSeconds() - StepStartTime,
		Vault->GetHeart(), Vault->GetMaxHeart(), Vault->GetGold(), State ? State->GetRunKills() : 0, GatesUp, GatesAll);
#endif
}

float ALARunDirector::BotScore(const UObject* Item, const ULALoadoutComponent& Loadout) const
{
	const float HeartRatio = Vault ? Vault->GetHeartPercent() : 1.f;
	if (const ULAArrowDefinition* Arrow = Cast<ULAArrowDefinition>(Item))
	{
		return Loadout.HasFreeSlot() ? 80.f + 10.f * float(int32(Arrow->Rarity)) : 0.f;
	}
	const ULAUpgradeDefinition* Upgrade = Cast<ULAUpgradeDefinition>(Item);
	if (!Upgrade)
	{
		return 0.f;
	}
	if (Upgrade->HealHeart > 0.f)
	{
		return HeartRatio < 0.6f ? 200.f : (HeartRatio < 0.85f ? 55.f : 0.f);
	}
	float Score = 40.f + 8.f * float(int32(Upgrade->Rarity));
	if (Upgrade->GrantsFlag == TEXT("GoldMine")) { Score = 110.f - 20.f * float(Loadout.GetStacksForFlag(TEXT("GoldMine"))); }
	else if (Upgrade->GrantsFlag == TEXT("ChainReaction") || Upgrade->GrantsFlag == TEXT("BurningBlast")) { Score = 30.f; }
	else if (Upgrade->Scope == ELAUpgradeScope::Bow) { Score += 25.f; }
	else if (Upgrade->Scope == ELAUpgradeScope::Arrow) { Score += 10.f; }
	for (const FLAStatModifier& Mod : Upgrade->Modifiers)
	{
		if (Mod.Stat == ELAStat::MaxHealth) { Score += HeartRatio < 0.8f ? 60.f : 25.f; }
	}
	return Score;
}

void ALARunDirector::BotDecide(float DeltaSeconds)
{
#if !UE_BUILD_SHIPPING
	if (!ULABotComponent::IsEnabled())
	{
		return;
	}
	if (Phase == ELARunPhase::AreaComplete || Phase == ELARunPhase::Failed)
	{
		LogBalance(Phase == ELARunPhase::AreaComplete ? TEXT("ERGEBNIS: GEBIET GESCHAFFT") : TEXT("ERGEBNIS: VERLOREN"));
		if (Vault)
		{
			UE_LOG(LogLastArrow, Display, TEXT("BALANCE ENDE | Schritt %d von %d | Herz %.0f | Gold %d"), StepIndex, Plan ? Plan->Steps.Num() : 0, Vault->GetHeart(), Vault->GetGold());
		}
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (Phase == ELARunPhase::Prep)
	{
		// Händler: der Bot kauft in der Vorbereitung das beste Angebot, das er bezahlen kann (kein Erneuern, kein Verkaufen)
		BotWait += DeltaSeconds;
		if (BotWait < 1.f)
		{
			return;
		}
		BotWait = 0.f;
		const APlayerController* ShopPC = GetWorld()->GetFirstPlayerController();
		AActor* ShopBuyer = ShopPC ? ShopPC->GetPawn() : nullptr;
		const ULALoadoutComponent* ShopLoadout = FindLoadout(ShopBuyer);
		const ALAGameState* ShopState = GetWorld()->GetGameState<ALAGameState>();
		if (!ShopLoadout || !ShopState)
		{
			return;
		}
		int32 Best = INDEX_NONE;
		float BestShopScore = 25.f;
		// Der Bot spart Gold fuer Tuerme, solange Plaetze frei sind (je 110 Gold, hoechstens 660)
		int32 TowerReserve = 0;
		if (!FParse::Param(FCommandLine::Get(), TEXT("LABotNoTowers")))
		{
			for (TActorIterator<ALATowerSite> SiteIt(GetWorld()); SiteIt; ++SiteIt)
			{
				TowerReserve += SiteIt->HasTower() ? 0 : 110;
			}
			TowerReserve = FMath::Min(TowerReserve, 660);
		}
		const TArray<FLAOffer>& ShopOffers = ShopState->GetShopOffers();
		for (int32 i = 0; i < ShopOffers.Num(); ++i)
		{
			if (ShopOffers[i].bSold || !ShopOffers[i].Item || !LARun::CanAfford(Vault ? Vault->GetGold() : 0, ShopOffers[i].Cost, ShopReserve + TowerReserve))
			{
				continue;
			}
			const float Score = BotScore(ShopOffers[i].Item, *ShopLoadout);
			if (Score > BestShopScore)
			{
				BestShopScore = Score;
				Best = i;
			}
		}
		if (Best != INDEX_NONE)
		{
			const FLAOffer Offer = ShopOffers[Best];
			if (ShopBuy(ShopBuyer, Best))
			{
				UE_LOG(LogLastArrow, Display, TEXT("BALANCE Bot kauft beim Haendler: %s (%d Gold)"), *Offer.Item->GetName(), Offer.Cost);
			}
		}
		return;
	}
	if (Phase != ELARunPhase::Reward && Phase != ELARunPhase::Shop)
	{
		BotWait = 0.f;
		return;
	}
	BotWait += DeltaSeconds;
	if (BotWait < 1.f)
	{
		return;
	}
	BotWait = 0.f;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AActor* Buyer = PC ? PC->GetPawn() : nullptr;
	const ULALoadoutComponent* Loadout = FindLoadout(Buyer);
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	if (!Loadout || !State)
	{
		return;
	}
	// Bestes noch mögliche Angebot
	int32 BestIndex = INDEX_NONE;
	float BestScore = 25.f;
	const TArray<FLAOffer>& Offers = State->GetOffers();
	for (int32 i = 0; i < Offers.Num(); ++i)
	{
		if (Offers[i].bSold || !Offers[i].Item)
		{
			continue;
		}
		if (Phase == ELARunPhase::Shop && !LARun::CanAfford(Vault ? Vault->GetGold() : 0, Offers[i].Cost, ShopReserve))
		{
			continue;
		}
		const float Score = BotScore(Offers[i].Item, *Loadout);
		if (Score > BestScore)
		{
			BestScore = Score;
			BestIndex = i;
		}
	}
	if (BestIndex != INDEX_NONE)
	{
		const FLAOffer Offer = Offers[BestIndex];
		if (ChooseOffer(Buyer, BestIndex))
		{
			UE_LOG(LogLastArrow, Display, TEXT("BALANCE Bot nimmt: %s (%d Gold)"), *Offer.Item->GetName(), Offer.Cost);
		}
		else
		{
			// geht nicht (z. B. Slots voll): Karte als erledigt behandeln, damit der Bot nicht hängt
			if (Phase == ELARunPhase::Reward) { CompleteStep(); } else { ContinueFromShop(); }
		}
		return;
	}
	if (Phase == ELARunPhase::Shop) { ContinueFromShop(); } else { CompleteStep(); }
#endif
}

void ALARunDirector::SetLoadoutOverride(ULALoadoutComponent* InLoadout)
{
	LoadoutOverride = InLoadout;
}

void ALARunDirector::SyncHeartAndMines()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const ULALoadoutComponent* Loadout = LoadoutOverride.IsValid() ? LoadoutOverride.Get() : (PC ? FindLoadout(PC->GetPawn()) : nullptr);
	if (!Vault || !Loadout)
	{
		return;
	}
	// Maximum des Herzens aus Basis, Meta-Upgrades und Run-Upgrades; der Zuwachs wird sofort aufgefüllt
	const ALAGameState* HeartState = GetWorld()->GetGameState<ALAGameState>();
	Vault->SetMaxHeart(Loadout->ResolveGlobal(ELAStat::MaxHealth, Vault->GetBaseHeart()) + LARun::HeartUpgradeAmount * float(HeartState ? HeartState->GetHeartLevel() : 0), true);

	// Goldminen: je Stufe des Goldminen-Upgrades ein Gebäude auf einem freien Bauplatz
	const int32 Want = FMath::Min(Loadout->GetStacksForFlag(TEXT("GoldMine")), 3);   // drei Bauplaetze (LALayout::MineSite)
	while (Mines.Num() < Want)
	{
		const FVector Site = LALayout::MineSite(Mines.Num(), Stage);
		const FRotator Facing = (FVector(Site.X, 0.0, 0.0) - Site).GetSafeNormal2D().Rotation();   // Eingang zeigt zur Hofmitte
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ALAGoldMine* Mine = GetWorld()->SpawnActor<ALAGoldMine>(ALAGoldMine::StaticClass(), Site, Facing, Params);
		if (!Mine)
		{
			break;
		}
		Mine->InitMine(Vault, BalanceData ? BalanceData->MineGold : 5, BalanceData ? BalanceData->MineInterval : 6.f);
		Mines.Add(Mine);
	}
}

void ALARunDirector::SetShieldOpen(bool bOpen)
{
	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		State->SetShieldOpen(bOpen);
	}
}

void ALARunDirector::TickWave(float DeltaSeconds)
{
	if (ShieldOpenLeft > 0.f)
	{
		ShieldOpenLeft -= DeltaSeconds;
		if (ShieldOpenLeft <= 0.f)
		{
			SetShieldOpen(false);   // das Schild schließt sich wieder
		}
	}
	const FLARunStep& Step = Plan->Steps[StepIndex];
	const ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>();
	const int32 Alive = Registry ? Registry->GetNumDucks() : 0;

#if !UE_BUILD_SHIPPING
	static const bool bQuickRun = FParse::Param(FCommandLine::Get(), TEXT("LAQuickRun"));
	if (bQuickRun && Registry)
	{
		const TArray<TObjectPtr<ALADuckBase>> Ducks = Registry->GetDucks();
		for (ALADuckBase* Duck : Ducks)
		{
			if (Duck && Duck->IsAlive())
			{
				Duck->GetHealthComponent()->ApplyDamage(1000000.f, nullptr, nullptr);
			}
		}
	}
#endif

	Clock = LARun::AdvanceClock(Clock, DeltaSeconds, Alive, Plan->MaxAlive);
	int32 AliveNow = Alive;
	// Alle fälligen Spawns; bei vollem Limit bleibt der Rest für später
	while (NextEvent < Schedule.Num() && Schedule[NextEvent].Time <= Clock && AliveNow < Plan->MaxAlive)
	{
		const LARun::FSpawnEvent& Event = Schedule[NextEvent];
		int32 Index = 0;
		const FLAWaveGroup* Group = nullptr;
		for (const FLAWaveGroup& G : WaveGroups)
		{
			if (Index++ == Event.Group)
			{
				Group = &G;
				break;
			}
		}
		ALAEnemyLane* Lane = Lanes.IsValidIndex(Event.Lane) ? Lanes[Event.Lane].Get() : nullptr;
		if (Group && Group->Type && Lane)
		{
			ALADuckBase* Spawned = ALADuckBase::SpawnDuck(GetWorld(), Group->Type, Lane, Step.HealthMultiplier * WaveHealthFactor * (BalanceData ? BalanceData->EnemyHealthScale : 1.f));
			if (Spawned && bEndless)
			{
				const int32 Rank = Group->Type->Rank;
				const uint8 Rolled = LAAffix::Roll(Step.Chapter, Rank, AffixRng);
				Spawned->ApplyAffixes(Rolled);
				if (Rolled != 0)
				{
					FString Names;
					for (int32 Bit = 0; Bit < LAAffix::Count; ++Bit)
					{
						Names += (Rolled >> Bit) & 1 ? FString(LAAffix::Name(uint8(1 << Bit))) + TEXT(" ") : FString();
					}
					UE_LOG(LogLastArrow, Display, TEXT("BALANCE Eigenschaften: %s (%s) Kapitel %d: %s"), *Spawned->GetName(), Group->Type->DisplayName.IsEmpty() ? *Group->Type->GetName() : *Group->Type->DisplayName.ToString(), Step.Chapter + 1, *Names);
				}
			}
			if (Spawned && Group->bAirborne && bEndless)
			{
				ALACarrierBird::Deliver(GetWorld(), Spawned, Lane);   // ein Vogel trägt ihn über das Feld bis vors Tor
			}
			++AliveNow;
		}
		++NextEvent;
	}

#if !UE_BUILD_SHIPPING
	// Entwicklung (-LABot): bleiben am Ende einer Welle wenige Kobolde übrig, steht im Log, wo sie hängen
	static double LastDump = 0.0;
	if ((ULABotComponent::IsEnabled() || FParse::Param(FCommandLine::Get(), TEXT("LALog"))) && Registry && AliveNow > 0
		&& GetWorld()->GetTimeSeconds() - StepStartTime > 12.0 && GetWorld()->GetTimeSeconds() - LastDump > 6.0)
	{
		LastDump = GetWorld()->GetTimeSeconds();
		if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
		{
			UE_LOG(LogLastArrow, Display, TEXT("BALANCE Nav: Bau läuft %d, Nav-Daten %d, Lanes %d, Grenzen %s"), Nav->IsNavigationBuildInProgress() ? 1 : 0, Nav->GetDefaultNavDataInstance() ? 1 : 0, Lanes.Num(), *Nav->GetNavigableWorldBounds().ToString());
		}
		int32 Printed = 0;
		for (ALADuckBase* Duck : Registry->GetDucks())
		{
			if (Duck && Printed++ < 16)
			{
				UE_LOG(LogLastArrow, Display, TEXT("BALANCE Nachzuegler %s (%s) bei %s, Fortschritt %.0f, Tempo %.0f, greift an %d, plündert %d, Beute %d"),
					*Duck->GetName(), Duck->GetTypeData() && !Duck->GetTypeData()->DisplayName.IsEmpty() ? *Duck->GetTypeData()->DisplayName.ToString() : TEXT("?"),
					*Duck->GetActorLocation().ToCompactString(), Duck->GetLaneProgress(), Duck->GetVelocity().Size(), Duck->IsAttacking(), Duck->IsLooting(), Duck->GetCarriedGold());
			}
		}
	}
#endif

	const int32 Remaining = (Schedule.Num() - NextEvent) + AliveNow;
	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		State->SetEnemiesRemaining(Remaining);
	}
	if (NextEvent >= Schedule.Num() && AliveNow == 0)
	{
		UE_LOG(LogLastArrow, Log, TEXT("Schritt %d (%s) geschafft"), StepIndex, *Step.Title.ToString());
		CompleteStep();
	}
}

TArray<FLAOffer> ALARunDirector::BuildOffers(int32 Count, bool bPriced, bool bBoost, const TArray<const UObject*>* Exclude)
{
	TArray<FLAOffer> Offers;
	if (Pool)
	{
		// Kandidaten: Pfeile, die der Spieler noch nicht hat, und Upgrades, die noch nicht voll gestuft sind
		const ULALoadoutComponent* Loadout = nullptr;
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			Loadout = FindLoadout(PC->GetPawn());
		}
		if (!Loadout)
		{
			Loadout = LastBuyerLoadout.Get();   // ohne Spieler-Controller (Tests, Dedicated Server): der zuletzt kaufende Spieler
		}
		TArray<LARun::FCandidate> Candidates;
		TArray<UObject*> Items;
		const ULAMetaSubsystem* Meta = GetGameInstance() ? GetGameInstance()->GetSubsystem<ULAMetaSubsystem>() : nullptr;
		for (ULAArrowDefinition* Arrow : Pool->Arrows)
		{
			if (Arrow && !(Exclude && Exclude->Contains(Arrow)) && (!Loadout || Loadout->FindSlot(Arrow) == INDEX_NONE) && (!Meta || Meta->IsArrowUnlocked(Arrow)))
			{
				Candidates.Add({ Items.Num(), Arrow->Rarity, 1.f });
				Items.Add(Arrow);
			}
		}
		for (ULAUpgradeDefinition* Upgrade : Pool->Upgrades)
		{
			const bool bNothingToHeal = Upgrade && Upgrade->HealHeart > 0.f && (!Vault || Vault->GetHeart() >= Vault->GetMaxHeart());
			const bool bArrowMissing = Loadout && Upgrade && Upgrade->Scope == ELAUpgradeScope::Arrow && Upgrade->TargetArrow && Loadout->FindSlot(Upgrade->TargetArrow) == INDEX_NONE;
			if (Upgrade && !(Exclude && Exclude->Contains(Upgrade)) && !bArrowMissing && !bNothingToHeal && (!Loadout || Loadout->GetStacks(Upgrade) < Upgrade->MaxStacks))
			{
				Candidates.Add({ Items.Num(), Upgrade->Rarity, Upgrade->Weight });
				Items.Add(Upgrade);
			}
		}
		const float Depth = Plan->Steps.Num() > 1 ? float(FMath::Max(StepIndex, 0)) / float(Plan->Steps.Num() - 1) : 0.f;
		const float RollDepth = FMath::Min(1.f, Depth + (bBoost ? HardDepthBoost : 0.f));
		const bool bPity = RollsSinceRare >= PityAfter || bBoost;   // nach einer schweren Welle ist eine seltene Karte sicher
		const TArray<int32> Picked = LARun::Roll(Candidates, Count, Rng, RecentKeys, RollDepth, bPity, Balance);

		bool bHasRare = false;
		for (const int32 Key : Picked)
		{
			FLAOffer Offer;
			Offer.Item = Items[Key];
			if (const ULAArrowDefinition* Arrow = Cast<ULAArrowDefinition>(Items[Key]))
			{
				Offer.Rarity = Arrow->Rarity;
				Offer.Cost = bPriced ? LARun::PriceFor(Arrow->ShopCost, Arrow->Rarity, Balance) : 0;
			}
			else if (const ULAUpgradeDefinition* Upgrade = Cast<ULAUpgradeDefinition>(Items[Key]))
			{
				Offer.Rarity = Upgrade->Rarity;
				Offer.Cost = bPriced ? LARun::PriceFor(Upgrade->ShopCost, Upgrade->Rarity, Balance) : 0;
			}
			bHasRare |= Offer.Rarity >= ELARarity::Rare;
			Offers.Add(Offer);
			RecentKeys.Add(Key);
		}
		RollsSinceRare = bHasRare ? 0 : RollsSinceRare + 1;
		while (RecentKeys.Num() > RecentMemory)
		{
			RecentKeys.RemoveAt(0);
		}
	}
	return Offers;
}

void ALARunDirector::RollOffers(const FLARunStep& Step)
{
	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		bRewardBoost = bLastWaveHard && Step.Type == ELARunStepType::Reward;
		State->SetOffers(BuildOffers(Step.OfferCount, Step.Type == ELARunStepType::Shop, bRewardBoost));
		if (Step.Type == ELARunStepType::Reward)
		{
			bLastWaveHard = false;
		}
	}
}

void ALARunDirector::RollShop()
{
	// Der Händler verkauft nur noch Türme (Turmkommando). Bogenverbesserungen und Pfeile gibt es allein als Belohnung nach einem Sieg.
	ShopRerolls = 0;
	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		State->SetShopOffers(TArray<FLAOffer>(), 0);
	}
}


ULALoadoutComponent* ALARunDirector::FindLoadout(AActor* Buyer) const
{
	return Buyer ? Buyer->FindComponentByClass<ULALoadoutComponent>() : nullptr;
}

bool ALARunDirector::TryAcquire(AActor* Buyer, const FLAOffer& Offer, int32 ReplaceSlot)
{
	ULALoadoutComponent* Loadout = FindLoadout(Buyer);
	if (!Loadout)
	{
		return false;
	}

	// Erst prüfen, dann bezahlen
	ULAArrowDefinition* Arrow = Cast<ULAArrowDefinition>(Offer.Item);
	ULAUpgradeDefinition* Upgrade = Cast<ULAUpgradeDefinition>(Offer.Item);
	int32 TargetSlot = INDEX_NONE;
	if (Arrow)
	{
		if (Loadout->FindSlot(Arrow) != INDEX_NONE)
		{
			return false;
		}
		TargetSlot = Loadout->FirstFree();
		if (TargetSlot == INDEX_NONE)
		{
			if (ReplaceSlot < 0 || ReplaceSlot >= ULALoadoutComponent::MaxSlots)
			{
				return false;   // alle Slots voll: der Spieler muss entscheiden, was er ersetzt
			}
			TargetSlot = ReplaceSlot;
		}
	}
	else if (Upgrade)
	{
		if (Upgrade->HealHeart > 0.f)
		{
			if (!Vault || Vault->GetHeart() >= Vault->GetMaxHeart())
			{
				return false;   // nichts zu heilen
			}
		}
		else if (Loadout->GetStacks(Upgrade) >= Upgrade->MaxStacks)
		{
			return false;
		}
	}
	else
	{
		return false;
	}

	if (Offer.Cost > 0)
	{
		if (!Vault || !Vault->SpendGold(Offer.Cost, ShopReserve))
		{
			return false;
		}
	}
	if (Arrow)
	{
		Loadout->SetSlot(TargetSlot, Arrow);
	}
	else if (Upgrade->HealHeart > 0.f)
	{
		Vault->HealHeart(Upgrade->HealHeart);   // Sofort-Effekt, nicht im Run gespeichert
	}
	else
	{
		Loadout->AddUpgrade(Upgrade);
	}
	return true;
}

void ALARunDirector::PruneOffers(AActor* Buyer)
{
	ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	const ULALoadoutComponent* Loadout = FindLoadout(Buyer);
	if (!State || !Loadout)
	{
		return;
	}
	LastBuyerLoadout = FindLoadout(Buyer);
	// Was jetzt voll ausgebaut ist (Upgrade auf der letzten Stufe) oder schon im Köcher liegt (Pfeil), verschwindet aus den Angeboten
	auto Filter = [Loadout](const TArray<FLAOffer>& In, bool& bChanged)
	{
		TArray<FLAOffer> Out;
		for (const FLAOffer& Offer : In)
		{
			bool bValid = true;
			if (!Offer.bSold)
			{
				if (const ULAArrowDefinition* Arrow = Cast<ULAArrowDefinition>(Offer.Item))
				{
					bValid = Loadout->FindSlot(Arrow) == INDEX_NONE;
				}
				else if (const ULAUpgradeDefinition* Upgrade = Cast<ULAUpgradeDefinition>(Offer.Item))
				{
					bValid = Upgrade->HealHeart > 0.f || Loadout->GetStacks(Upgrade) < Upgrade->MaxStacks;
				}
			}
			if (bValid)
			{
				Out.Add(Offer);
			}
			else
			{
				bChanged = true;
			}
		}
		return Out;
	};
	bool bShopChanged = false;
	const TArray<FLAOffer> Shop = Filter(State->GetShopOffers(), bShopChanged);
	if (bShopChanged)
	{
		State->SetShopOffers(Shop, State->GetShopRerollCost());
	}
	bool bCardsChanged = false;
	const TArray<FLAOffer> Cards = Filter(State->GetOffers(), bCardsChanged);
	if (bCardsChanged)
	{
		State->SetOffers(Cards);
	}
}

bool ALARunDirector::ChooseOffer(AActor* Buyer, int32 OfferIndex, int32 ReplaceSlot)
{
	ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	if (!HasAuthority() || !State || (Phase != ELARunPhase::Reward && Phase != ELARunPhase::Shop))
	{
		return false;
	}
	const TArray<FLAOffer>& Offers = State->GetOffers();
	if (!Offers.IsValidIndex(OfferIndex) || Offers[OfferIndex].bSold)
	{
		return false;
	}
	if (!TryAcquire(Buyer, Offers[OfferIndex], ReplaceSlot))
	{
		return false;
	}
	State->MarkOfferSold(OfferIndex);
	PruneOffers(Buyer);

	if (Phase == ELARunPhase::Reward)
	{
		CompleteStep();   // eine Karte pro Belohnung
	}
	return true;
}

bool ALARunDirector::ShopBuy(AActor* Buyer, int32 Index, int32 ReplaceSlot)
{
	return false;   // der Händler verkauft keine Bogenverbesserungen mehr
}

bool ALARunDirector::ShopBuyDisabled(AActor* Buyer, int32 Index, int32 ReplaceSlot)
{
	ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	if (!HasAuthority() || !State || !bStarted || Phase == ELARunPhase::Failed || Phase == ELARunPhase::AreaComplete)
	{
		return false;
	}
	const TArray<FLAOffer>& Offers = State->GetShopOffers();
	if (!Offers.IsValidIndex(Index) || Offers[Index].bSold || !TryAcquire(Buyer, Offers[Index], ReplaceSlot))
	{
		return false;
	}
	State->MarkShopSold(Index);
	PruneOffers(Buyer);
	return true;
}

bool ALARunDirector::ShopReroll()
{
	return false;
}

bool ALARunDirector::ShopRerollDisabled()
{
	ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	if (!HasAuthority() || !State || !bStarted || !Vault || Phase == ELARunPhase::Failed || Phase == ELARunPhase::AreaComplete)
	{
		return false;
	}
	const int32 Cost = LARun::RerollPrice(ShopRerollBase, ShopRerollStep, ShopRerolls);
	if (!Vault->SpendGold(Cost, ShopReserve))
	{
		return false;
	}
	++ShopRerolls;
	// Der gesamte Laden wird neu bestückt, auch die Plätze der schon gekauften Waren (was voll ausgebaut oder schon im Besitz ist, kommt gar nicht erst vor)
	State->SetShopOffers(BuildOffers(ShopOfferCount, true), LARun::RerollPrice(ShopRerollBase, ShopRerollStep, ShopRerolls));
	return true;
}

int32 ALARunDirector::GetSellPrice(const UObject* Item) const
{
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	return State ? State->GetSellPrice(Item) : 0;
}

bool ALARunDirector::ShopSell(AActor* Seller, bool bArrow, int32 Index)
{
	return ShopSellDisabled(Seller, bArrow, Index);   // Verkaufen von Pfeilen und Upgrades gilt weiter (jetzt im Turmkommando)
}

bool ALARunDirector::ShopSellDisabled(AActor* Seller, bool bArrow, int32 Index)
{
	ULALoadoutComponent* Loadout = FindLoadout(Seller);
	if (!HasAuthority() || !bStarted || !Loadout || !Vault || Phase == ELARunPhase::Failed || Phase == ELARunPhase::AreaComplete)
	{
		return false;
	}
	const UObject* Item = nullptr;
	if (bArrow)
	{
		Item = Loadout->GetSlot(Index);
	}
	else if (Loadout->GetUpgrades().IsValidIndex(Index))
	{
		Item = Loadout->GetUpgrades()[Index].Definition;
	}
	const int32 Price = GetSellPrice(Item);
	if (!Item || Price <= 0)
	{
		return false;   // der Basis-Pfeil und Sofort-Karten haben keinen Wert
	}
	const bool bDone = bArrow ? Loadout->ClearSlot(Index) : Loadout->RemoveUpgradeStack(Cast<ULAUpgradeDefinition>(Item));
	if (bDone)
	{
		Vault->AddGold(Price);
	}
	return bDone;
}

bool ALARunDirector::CanUseWeaponMerchant(AActor* Who) const
{
	// Der Händler steht in der Burg: nur in seiner Nähe, nur im laufenden Run
	return HasAuthority() && bStarted && Vault && Who && Phase != ELARunPhase::Failed && Phase != ELARunPhase::AreaComplete && ALAShopBuilding::IsInRange(Who->GetActorLocation());
}

int32 ALARunDirector::GetWeaponSellPrice(const ULAArrowDefinition* Weapon, int32 Level) const
{
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	return State ? State->GetWeaponSellPrice(Weapon, Level) : 0;
}

bool ALARunDirector::WeaponBuy(AActor* Buyer, int32 CatalogIndex, int32 ReplaceSlot)
{
	ULALoadoutComponent* Loadout = FindLoadout(Buyer);
	const ULAWeaponCatalog* Catalog = ULAWeaponCatalog::Get();
	if (!Loadout || !Catalog || !Catalog->Weapons.IsValidIndex(CatalogIndex) || !CanUseWeaponMerchant(Buyer))
	{
		return false;
	}
	ULAArrowDefinition* Weapon = Catalog->Weapons[CatalogIndex];
	if (!Weapon || Weapon->ShopCost <= 0 || Loadout->FindSlot(Weapon) != INDEX_NONE)
	{
		return false;
	}
	int32 Slot = Loadout->FirstFree();
	if (Slot == INDEX_NONE)
	{
		Slot = ReplaceSlot;   // alle belegt: der Spieler wählt, welche Waffe weicht (der Standardbogen auf Platz 1 nie)
		if (Slot < 1 || Slot >= ULALoadoutComponent::MaxSlots)
		{
			return false;
		}
	}
	// Beim Ersetzen bekommt der Spieler den Verkaufswert der alten Waffe gleich gutgeschrieben
	int32 Refund = 0;
	if (const ULAArrowDefinition* Old = Loadout->GetSlot(Slot))
	{
		Refund = GetWeaponSellPrice(Old, Loadout->GetLevel(Slot));
	}
	const int32 Net = Weapon->ShopCost - Refund;
	if (Net > 0 && !Vault->SpendGold(Net, ShopReserve))
	{
		return false;
	}
	if (Net < 0)
	{
		Vault->AddGold(-Net);   // die alte Waffe war mehr wert als die neue
	}
	if (Loadout->GetSlot(Slot))
	{
		Loadout->SetSlot(Slot, Weapon);
	}
	else
	{
		Loadout->GiveArrow(Weapon);
	}
	return true;
}

float ALARunDirector::GetGateMaxHealth() const
{
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	const float Base = BalanceData ? BalanceData->GateHealth : GateBaseHealth;
	return Base * LARun::GateHealthFactor(State ? State->GetGateLevel() : 0);
}

void ALARunDirector::ApplyGateLevel()
{
	if (!BalanceData && GateBaseHealth <= 0.f)
	{
		for (TActorIterator<ALADefenseStructure> It(GetWorld()); It; ++It)
		{
			GateBaseHealth = It->GetHealth()->GetMaxHealth();
			break;
		}
	}
	const float Max = GetGateMaxHealth();
	if (Max <= 0.f)
	{
		return;
	}
	for (TActorIterator<ALADefenseStructure> It(GetWorld()); It; ++It)
	{
		It->GetHealth()->SetMaxHealth(Max, true);
	}
}

bool ALARunDirector::BuyCastleUpgrade(uint8 Kind)
{
	ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	if (!HasAuthority() || !bStarted || !Vault || !State || Phase == ELARunPhase::Failed || Phase == ELARunPhase::AreaComplete)
	{
		return false;
	}
	switch (Kind)
	{
	case 0:   // Herz heilen
		if (Vault->GetHeart() >= Vault->GetMaxHeart() - 0.5f || !Vault->SpendGold(LARun::HeartHealCost, 0))
		{
			return false;
		}
		Vault->HealHeart(LARun::HeartHealAmount);
		return true;
	case 1:   // Herz ausbauen
	{
		const int32 Level = State->GetHeartLevel();
		if (Level >= LARun::MaxHeartLevel || !Vault->SpendGold(LARun::HeartUpgradeCost(Level), 0))
		{
			return false;
		}
		State->SetCastleLevels(Level + 1, State->GetGateLevel());
		Vault->SetMaxHeart(Vault->GetMaxHeart() + LARun::HeartUpgradeAmount, true);   // spätere Neuberechnungen (SyncHeartAndMines) rechnen die Stufe mit
		return true;
	}
	case 2:   // Tore verstärken
	{
		const int32 Level = State->GetGateLevel();
		if (Level >= LARun::MaxGateLevel || !Vault->SpendGold(LARun::GateUpgradeCost(Level), 0))
		{
			return false;
		}
		State->SetCastleLevels(State->GetHeartLevel(), Level + 1);
		ApplyGateLevel();
		return true;
	}
	default:
		return false;
	}
}

bool ALARunDirector::WeaponUpgrade(AActor* Buyer, int32 Slot)
{
	ULALoadoutComponent* Loadout = FindLoadout(Buyer);
	const ULAArrowDefinition* Weapon = Loadout ? Loadout->GetSlot(Slot) : nullptr;
	if (!Weapon || !CanUseWeaponMerchant(Buyer))
	{
		return false;
	}
	const int32 Level = Loadout->GetLevel(Slot);
	if (Level >= Weapon->MaxWeaponLevel || !Vault->SpendGold(Weapon->GetUpgradeCost(Level), ShopReserve))
	{
		return false;
	}
	return Loadout->SetLevel(Slot, Level + 1);
}

bool ALARunDirector::WeaponSell(AActor* Seller, int32 Slot)
{
	ULALoadoutComponent* Loadout = FindLoadout(Seller);
	const ULAArrowDefinition* Weapon = Loadout ? Loadout->GetSlot(Slot) : nullptr;
	if (!Weapon || Slot < 1 || !CanUseWeaponMerchant(Seller))
	{
		return false;   // der Standardbogen auf Platz 1 ist nicht verkäuflich
	}
	const int32 Price = GetWeaponSellPrice(Weapon, Loadout->GetLevel(Slot));
	if (!Loadout->ClearSlot(Slot))
	{
		return false;
	}
	Vault->AddGold(Price);
	return true;
}

TArray<FLAWaveGroup> ALARunDirector::BuildRouteGroups(const FLARunStep& Step, bool bApplies, bool bHard) const
{
	TArray<FLAWaveGroup> Out = Step.Groups;
	if (!bApplies)
	{
		return Out;
	}
	for (FLAWaveGroup& Group : Out)
	{
		Group.Count = LARun::ScaleCount(Group.Count, bHard ? HardCount : EasyCount);
	}
	if (bHard)
	{
		Out.Append(Step.HardGroups);
	}
	return Out;
}

FString ALARunDirector::DescribeRoute(const FLARunStep& Step, bool bHard) const
{
	const TArray<FLAWaveGroup> Groups = BuildRouteGroups(Step, true, bHard);
	int32 Total = 0;
	TArray<FString> Names;
	TArray<int32> Counts;
	for (const FLAWaveGroup& Group : Groups)
	{
		if (!Group.Type)
		{
			continue;
		}
		Total += Group.Count;
		const FString Name = Group.Type->DisplayName.IsEmpty() ? Group.Type->GetName() : Group.Type->DisplayName.ToString();
		const int32 Existing = Names.IndexOfByKey(Name);
		if (Existing == INDEX_NONE)
		{
			Names.Add(Name);
			Counts.Add(Group.Count);
		}
		else
		{
			Counts[Existing] += Group.Count;
		}
	}
	FString Mix;
	for (int32 i = 0; i < Names.Num(); ++i)
	{
		Mix += FString::Printf(TEXT("%s%dx %s"), i > 0 ? TEXT(", ") : TEXT(""), Counts[i], *Names[i]);
	}
	FString Text = FString::Printf(TEXT("Gegner: %d\n%s\nLeben der Kobolde: %d %%\n"), Total, *Mix, FMath::RoundToInt((bHard ? HardHealth : EasyHealth) * 100.f));
	switch (Step.Weather)
	{
	case ELAWeather::Fog: Text += TEXT("Wetter: Nebel (schlechte Sicht, +15 % Gold)\n"); break;
	case ELAWeather::Rain: Text += TEXT("Wetter: Regen (dunkel und nass, +15 % Gold)\n"); break;
	case ELAWeather::Dusk: Text += TEXT("Wetter: Abenddämmerung (tiefe Sonne, +15 % Gold)\n"); break;
	default: break;
	}
	if (bHard)
	{
		Text += FString::Printf(TEXT("Belohnung: deutlich seltenere Karten (mindestens eine seltene) und +%d %% Gold"), FMath::RoundToInt((HardGold - 1.f) * 100.f));
	}
	else
	{
		Text += TEXT("Belohnung: normale Karten");
	}
	return Text;
}

void ALARunDirector::PublishRoute()
{
	ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	if (!State)
	{
		return;
	}
	if (bRoutePending && Plan && Plan->Steps.IsValidIndex(StepIndex))
	{
		State->SetRoute(true, bRouteHard, DescribeRoute(Plan->Steps[StepIndex], false), DescribeRoute(Plan->Steps[StepIndex], true));
	}
	else
	{
		State->SetRoute(false, bRouteHard, State->GetRouteEasyText(), State->GetRouteHardText());
	}
}

bool ALARunDirector::ChooseRoute(bool bHard)
{
	if (!HasAuthority() || !bRoutePending || Phase != ELARunPhase::Prep)
	{
		return false;
	}
	bRouteHard = bHard;
	bRoutePending = false;
	PublishRoute();
	return true;
}

bool ALARunDirector::RerollOffer(int32 Index)
{
	ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	if (!HasAuthority() || !State || Phase != ELARunPhase::Reward)
	{
		return false;
	}
	const TArray<FLAOffer>& Offers = State->GetOffers();
	if (!Offers.IsValidIndex(Index) || Offers[Index].bSold || Offers[Index].bRerolled)
	{
		return false;
	}
	TArray<const UObject*> Exclude;
	for (const FLAOffer& Offer : Offers)
	{
		Exclude.Add(Offer.Item);
	}
	TArray<FLAOffer> Fresh = BuildOffers(1, false, bRewardBoost, &Exclude);
	if (Fresh.IsEmpty())
	{
		return false;
	}
	Fresh[0].bRerolled = true;
	State->ReplaceOffer(Index, Fresh[0]);
	return true;
}

void ALARunDirector::ContinueFromShop()
{
	if (HasAuthority() && Phase == ELARunPhase::Shop)
	{
		CompleteStep();
	}
}

void ALARunDirector::SkipPhase()
{
	if (!HasAuthority())
	{
		return;
	}
	if (Phase == ELARunPhase::Prep)
	{
		if (bRoutePending)
		{
			ChooseRoute(false);   // ohne Wahl gilt die leichte Route
		}
		BeginStep();
	}
	else if (Phase == ELARunPhase::Reward || Phase == ELARunPhase::Shop)
	{
		CompleteStep();
	}
}
