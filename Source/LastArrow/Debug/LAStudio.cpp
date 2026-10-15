#include "Debug/LAStudio.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/LADuckTypeData.h"
#include "Debug/LAEnvTour.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Enemies/LADuckBase.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Towers/LATower.h"
#include "UnrealClient.h"

bool ALAStudio::bActive = false;

namespace
{
	const FVector Origin(0.0, -80000.0, 30000.0);   // hoch über der Karte: dort steht nichts im Bild
	constexpr float StudioFov = 28.f;
	float FitFactor = 1.7f;   // Abstand im Verhältnis zum Mindestabstand (Rand um das Objekt)
	const TCHAR* ViewNames[] = { TEXT("vorn"), TEXT("rechts"), TEXT("hinten"), TEXT("links"), TEXT("schraeg") };
	constexpr float ViewYaw[] = { 0.f, 90.f, 180.f, 270.f, 35.f };
	constexpr float ViewElevation[] = { 8.f, 8.f, 8.f, 8.f, 30.f };
}

ALAStudio::ALAStudio()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(GetRootComponent());
	Backdrop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Backdrop"));
	Backdrop->SetupAttachment(GetRootComponent());
	Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Backdrop->SetCastShadow(false);
	Fill = CreateDefaultSubobject<UPointLightComponent>(TEXT("Fill"));
	Fill->SetupAttachment(GetRootComponent());
	Fill->SetCastShadows(false);
}

AActor* ALAStudio::SpawnMesh(const FString& Folder, const FString& MeshName, const FVector& Offset, float Scale)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/%s/%s.%s"), *Folder, *MeshName, *MeshName), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Mesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("LAStudio: Mesh %s/%s fehlt"), *Folder, *MeshName);
		return nullptr;
	}
	AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(Origin + Offset, FRotator::ZeroRotator);
	Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
	Actor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Actor->SetActorScale3D(FVector(Scale));
	Spawned.Add(Actor);
	return Actor;
}

void ALAStudio::AddMesh(const TCHAR* Group, const FString& Name, const TArray<FString>& MeshNames, const FString& Folder)
{
	FEntry Entry;
	Entry.Group = Group;
	Entry.Name = Name;
	Entry.Spawn = [MeshNames, Folder](ALAStudio& S)
	{
		for (const FString& MeshName : MeshNames)
		{
			S.SpawnMesh(Folder, MeshName);
		}
	};
	Entries.Add(Entry);
}

void ALAStudio::BuildEntryList()
{
	// Türme: ganzer Turm und nur der Aufsatz je Stufe
	struct FTowerSpec { const TCHAR* Name; LATower::EKind Kind; int32 Rapid; int32 Power; };
	const FTowerSpec Towers[] = {
		{ TEXT("Turm_Bogenschuetze"), LATower::EKind::Bow, 0, 0 }, { TEXT("Turm_Ballista"), LATower::EKind::Bow, 3, 2 },
		{ TEXT("Turm_Kanone_Stufe0"), LATower::EKind::Cannon, 0, 0 }, { TEXT("Turm_Kanone_Stufe3"), LATower::EKind::Cannon, 3, 2 },
		{ TEXT("Turm_Frost_Stufe0"), LATower::EKind::Frost, 0, 0 }, { TEXT("Turm_Frost_Stufe3"), LATower::EKind::Frost, 3, 2 },
		{ TEXT("Turm_Muenze_Stufe0"), LATower::EKind::Mint, 0, 0 }, { TEXT("Turm_Muenze_Stufe3"), LATower::EKind::Mint, 3, 2 },
	};
	for (const FTowerSpec& Spec : Towers)
	{
		FEntry Entry;
		Entry.Group = TEXT("Tuerme");
		Entry.Name = Spec.Name;
		Entry.Spawn = [Spec](ALAStudio& S)
		{
			ALATower* Tower = S.GetWorld()->SpawnActor<ALATower>(Origin, FRotator::ZeroRotator);
			if (!Tower)
			{
				return;
			}
			Tower->Setup(Spec.Kind);
			for (int32 i = 0; i < Spec.Rapid; ++i) { Tower->ApplyUpgrade(LATower::EPath::Rapid); }
			for (int32 i = 0; i < Spec.Power; ++i) { Tower->ApplyUpgrade(LATower::EPath::Power); }
			Tower->SetActorTickEnabled(false);
			S.Spawned.Add(Tower);
		};
		Entries.Add(Entry);
	}
	const FString T = TEXT("Art/Towers");
	AddMesh(TEXT("Tuerme"), TEXT("Turmschaft"), { TEXT("SM_LATowerBase") }, T);
	AddMesh(TEXT("Tuerme"), TEXT("Turmplatz"), { TEXT("SM_LATowerSite") }, T);
	AddMesh(TEXT("Tuerme"), TEXT("Ballista_Kopf"), { TEXT("SM_LATowerHead") }, T);
	AddMesh(TEXT("Tuerme"), TEXT("Bogenschuetze_Figur"), { TEXT("SM_LAArcher"), TEXT("SM_LAArcherBow") }, T);
	AddMesh(TEXT("Tuerme"), TEXT("Edelstein"), { TEXT("SM_LATowerGem") }, T);
	AddMesh(TEXT("Tuerme"), TEXT("Fahnenstange"), { TEXT("SM_LATowerBanner") }, T);
	for (int32 L = 0; L <= 3; ++L)
	{
		AddMesh(TEXT("Tuerme"), FString::Printf(TEXT("Kanone_Aufsatz_Stufe%d"), L), { FString::Printf(TEXT("SM_LATowerCannon%d"), L), FString::Printf(TEXT("SM_LATowerCannonBarrel%d"), L) }, T);
		TArray<FString> Frost = { FString::Printf(TEXT("SM_LATowerFrost%d"), L) };
		if (L >= 2) { Frost.Add(FString::Printf(TEXT("SM_LATowerFrostShards%d"), L)); }
		AddMesh(TEXT("Tuerme"), FString::Printf(TEXT("Frost_Aufsatz_Stufe%d"), L), Frost, T);
		AddMesh(TEXT("Tuerme"), FString::Printf(TEXT("Muenze_Aufsatz_Stufe%d"), L), { FString::Printf(TEXT("SM_LATowerMint%d"), L), FString::Printf(TEXT("SM_LATowerMintCoin%d"), L) }, T);
	}
	AddMesh(TEXT("Burg"), TEXT("Goldmine"), { TEXT("SM_LAGoldMine") }, T);

	// Burg
	const FString C = TEXT("Art/Castle");
	AddMesh(TEXT("Burg"), TEXT("Tor"), { TEXT("SM_LAGate") }, C);
	AddMesh(TEXT("Burg"), TEXT("Tor_beschaedigt1"), { TEXT("SM_LAGateDamaged1") }, C);
	AddMesh(TEXT("Burg"), TEXT("Tor_beschaedigt2"), { TEXT("SM_LAGateDamaged2") }, C);
	AddMesh(TEXT("Burg"), TEXT("Tor_beschaedigt3"), { TEXT("SM_LAGateDamaged3") }, C);
	AddMesh(TEXT("Burg"), TEXT("Haendlerstand"), { TEXT("SM_LAShop") }, C);
	AddMesh(TEXT("Burg"), TEXT("Schatzkammer"), { TEXT("SM_LAVault") }, C);
	AddMesh(TEXT("Burg"), TEXT("Herz"), { TEXT("SM_LAHeart") }, C);
	AddMesh(TEXT("Burg"), TEXT("Haus"), { TEXT("SM_LAHouse") }, C);
	AddMesh(TEXT("Burg"), TEXT("Fahne"), { TEXT("SM_LAFlag") }, C);

	// Bogen
	const FString B = TEXT("Art/Bow");
	AddMesh(TEXT("Bogen"), TEXT("Bogen_Teile_zusammen"), { TEXT("SM_LABow"), TEXT("SM_LABowLimb"), TEXT("SM_LABowString") }, B);
	AddMesh(TEXT("Bogen"), TEXT("Bogen"), { TEXT("SM_LABow") }, B);
	AddMesh(TEXT("Bogen"), TEXT("Bogenarm"), { TEXT("SM_LABowLimb") }, B);
	AddMesh(TEXT("Bogen"), TEXT("Sehne"), { TEXT("SM_LABowString") }, B);
	AddMesh(TEXT("Bogen"), TEXT("Pfeil"), { TEXT("SM_LAArrowNocked") }, B);

	// Welt
	const FString W = TEXT("Art/World");
	const TCHAR* WorldNames[][2] = { { TEXT("Busch"), TEXT("SM_LABush") }, { TEXT("Kristall"), TEXT("SM_LACrystal") }, { TEXT("Zaun"), TEXT("SM_LAFence") }, { TEXT("Gluehwuermchen"), TEXT("SM_LAFirefly") },
		{ TEXT("Blume_blau"), TEXT("SM_LAFlowerBlue") }, { TEXT("Blume_rot"), TEXT("SM_LAFlowerRed") }, { TEXT("Blume_weiss"), TEXT("SM_LAFlowerWhite") }, { TEXT("Blume_gelb"), TEXT("SM_LAFlowerYellow") },
		{ TEXT("Pilz"), TEXT("SM_LAMushroom") }, { TEXT("Schilf"), TEXT("SM_LAReed") }, { TEXT("Fels"), TEXT("SM_LARock") }, { TEXT("Baum_tot"), TEXT("SM_LATreeDead") }, { TEXT("Baum_Eiche"), TEXT("SM_LATreeOak") },
		{ TEXT("Baum_Kiefer"), TEXT("SM_LATreePine") }, { TEXT("Baum_Weide"), TEXT("SM_LATreeWillow") }, { TEXT("Grasbueschel"), TEXT("SM_LATuft") }, { TEXT("Bruecke"), TEXT("SM_LABridge") }, { TEXT("Koboldburg"), TEXT("SM_LAEnemyFort") } };
	for (const auto& Pair : WorldNames)
	{
		AddMesh(TEXT("Welt"), Pair[0], { Pair[1] }, W);
	}

	// Zubehör der Kobolde
	const FString P = TEXT("Art/Props");
	const TCHAR* PropNames[] = { TEXT("Axe"), TEXT("Barrel"), TEXT("Bow"), TEXT("Cape"), TEXT("Club"), TEXT("Crown"), TEXT("Helmet"), TEXT("Mohawk"), TEXT("PaperCrown"), TEXT("Pauldron"), TEXT("Sack"), TEXT("Shield"), TEXT("Spear"), TEXT("Staff") };
	for (const TCHAR* Prop : PropNames)
	{
		AddMesh(TEXT("Zubehoer"), FString::Printf(TEXT("Zubehoer_%s"), Prop), { FString::Printf(TEXT("SM_LAProp_%s"), Prop) }, P);
	}

	// Vogel: Körper, zwei Flügel und deren Spitzen (wie ALACarrierBird, Flügel leicht gehoben)
	{
		FEntry Entry;
		Entry.Group = TEXT("Tiere");
		Entry.Name = TEXT("Vogel");
		Entry.Spawn = [](ALAStudio& S)
		{
			AActor* Body = S.SpawnMesh(TEXT("Art/World"), TEXT("SM_LABirdBody"));
			if (!Body)
			{
				return;
			}
			Body->SetActorScale3D(FVector(3.2f));
			const FTransform RootLeft(FQuat::Identity, FVector(2.f, 0.f, 3.f), FVector::OneVector);
			const FTransform RootRight(FQuat::Identity, FVector(2.f, 0.f, 3.f), FVector(1.f, -1.f, 1.f));
			const FTransform WingLocal(FRotator(0.f, 0.f, 22.f).Quaternion(), FVector(0.f, 4.f, 0.f), FVector::OneVector);
			const FTransform TipLocal(FRotator(0.f, 0.f, 14.f).Quaternion(), FVector(-0.4f, 22.f, 0.f), FVector::OneVector);
			for (const FTransform& Root : { RootLeft, RootRight })
			{
				AActor* Wing = S.SpawnMesh(TEXT("Art/World"), TEXT("SM_LABirdWing"));
				AActor* Tip = S.SpawnMesh(TEXT("Art/World"), TEXT("SM_LABirdWingTip"));
				if (!Wing || !Tip)
				{
					continue;
				}
				Wing->AttachToActor(Body, FAttachmentTransformRules::KeepRelativeTransform);
				Wing->SetActorRelativeTransform(WingLocal * Root);
				Tip->AttachToActor(Wing, FAttachmentTransformRules::KeepRelativeTransform);
				Tip->SetActorRelativeTransform(TipLocal);
			}
		};
		Entries.Add(Entry);
	}

	// Kobolde
	const TCHAR* KoboldNames[] = { TEXT("Standard"), TEXT("Tank"), TEXT("Speed"), TEXT("Berserker"), TEXT("Shield"), TEXT("Healer"), TEXT("Archer"), TEXT("Thief"), TEXT("Explosive"), TEXT("Elite"), TEXT("King"),
		TEXT("Charger"), TEXT("FrostMage"), TEXT("Spitter"), TEXT("FrogRider"), TEXT("SwampCrawler"), TEXT("SwampCaptain"), TEXT("SwampKing"), TEXT("Witch") };
	for (const TCHAR* Kobold : KoboldNames)
	{
		FEntry Entry;
		Entry.Group = TEXT("Kobolde");
		Entry.Name = FString::Printf(TEXT("Kobold_%s"), Kobold);
		const FString Asset = FString::Printf(TEXT("DA_Duck_%s"), Kobold);
		Entry.Spawn = [Asset](ALAStudio& S)
		{
			ULADuckTypeData* Type = LoadObject<ULADuckTypeData>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Data/Ducks/%s.%s"), *Asset, *Asset));
			if (!Type)
			{
				return;
			}
			const FTransform Transform(FRotator::ZeroRotator, Origin);
			ALADuckBase* Duck = S.GetWorld()->SpawnActorDeferred<ALADuckBase>(Type->DuckClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!Duck)
			{
				return;
			}
			Duck->AutoPossessAI = EAutoPossessAI::Disabled;
			Duck->InitDuck(Type, nullptr, 1000.f);
			Duck->FinishSpawning(Transform);
			Duck->GetCharacterMovement()->SetMovementMode(MOVE_None);
			S.Spawned.Add(Duck);
		};
		Entries.Add(Entry);
	}

	FString Only;
	if (FParse::Value(FCommandLine::Get(), TEXT("LAStudioOnly="), Only, false))
	{
		Entries.RemoveAll([&Only](const FEntry& E) { return !E.Name.Contains(Only, ESearchCase::IgnoreCase) && !E.Group.Contains(Only, ESearchCase::IgnoreCase); });
	}
}

void ALAStudio::BeginPlay()
{
	Super::BeginPlay();
	bActive = true;
	ALAEnvTour::SetStudioActive(true);
	SetActorLocation(Origin);
	BuildEntryList();
	UE_LOG(LogTemp, Display, TEXT("LAStudio: %d Eintraege"), Entries.Num());
	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		Backdrop->SetStaticMesh(Sphere);
	}
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LastArrow/Art/Towers/M_LATowerGlow.M_LATowerGlow"), nullptr, LOAD_Quiet | LOAD_NoWarn))
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
		Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor::Black);
		Mid->SetVectorParameterValue(TEXT("Glow"), FLinearColor(1.6f, 1.6f, 1.65f));
		Backdrop->SetMaterial(0, Mid);
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->GetHUD())
		{
			PC->GetHUD()->bShowHUD = false;
		}
	}
	WaitFrames = 40;   // die Welt erst ruhig laden lassen
}

void ALAStudio::EndPlay(const EEndPlayReason::Type Reason)
{
	bActive = false;
	ALAEnvTour::SetStudioActive(false);
	Super::EndPlay(Reason);
}

void ALAStudio::EndEntry()
{
	for (AActor* Actor : Spawned)
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	Spawned.Reset();
}

void ALAStudio::BeginEntry()
{
	const FEntry& Entry = Entries[EntryIndex];
	Pivot->SetWorldLocationAndRotation(Origin, FRotator::ZeroRotator);
	Entry.Spawn(*this);
	// Mitte und Größe aller Teile bestimmen, dann die Mitte in den Ursprung des Studios schieben
	FBox Box(ForceInit);
	for (AActor* Actor : Spawned)
	{
		FVector O, E;
		Actor->GetActorBounds(false, O, E, true);
		Box += FBox(O - E, O + E);
	}
	if (!Box.IsValid)
	{
		Radius = 100.f;
		return;
	}
	ObjectCenter = Box.GetCenter();
	Radius = FMath::Max(Box.GetExtent().Size(), 30.f);
	for (AActor* Actor : Spawned)
	{
		if (!Actor->GetAttachParentActor())
		{
			Actor->AddActorWorldOffset(Origin - ObjectCenter);
		}
		Actor->AttachToComponent(Pivot, FAttachmentTransformRules::KeepWorldTransform);
	}
	const float Distance = Radius / FMath::Sin(FMath::DegreesToRadians(StudioFov * 0.5f)) * FitFactor;
	Backdrop->SetWorldScale3D(FVector(FMath::Max(Distance * 2.2f, 2500.f) / 50.f));
	UE_LOG(LogTemp, Display, TEXT("LAStudio: %s/%s Radius %.0f"), *Entry.Group, *Entry.Name, Radius);
}

void ALAStudio::PlaceView(int32 View)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	const bool bIso = View == 4;
	Pivot->SetWorldRotation(FRotator(0.f, bIso ? ViewYaw[View] : ViewYaw[View], 0.f));
	const float Elevation = FMath::DegreesToRadians(ViewElevation[View]);
	const float Distance = Radius / FMath::Sin(FMath::DegreesToRadians(StudioFov * 0.5f)) * FitFactor;
	const FVector Dir(FMath::Cos(Elevation), 0.f, FMath::Sin(Elevation));
	const FVector CameraPos = Origin + Dir * Distance;
	Pawn->SetActorHiddenInGame(true);
	if (UCharacterMovementComponent* Move = Pawn->FindComponentByClass<UCharacterMovementComponent>())
	{
		Move->GravityScale = 0.f;
		Move->Velocity = FVector::ZeroVector;
	}
	Pawn->SetActorLocation(CameraPos - FVector(0.0, 0.0, 70.0), false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation((Origin - CameraPos).Rotation());
	if (UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>())
	{
		Camera->SetFieldOfView(StudioFov);
		FPostProcessSettings& PP = Camera->PostProcessSettings;
		PP.bOverride_AutoExposureMinBrightness = true;
		PP.bOverride_AutoExposureMaxBrightness = true;
		PP.AutoExposureMinBrightness = 1.f;
		PP.AutoExposureMaxBrightness = 1.f;
		PP.bOverride_BloomIntensity = true;
		PP.BloomIntensity = 0.f;
		PP.bOverride_VignetteIntensity = true;
		PP.VignetteIntensity = 0.f;
		PP.bOverride_SceneFringeIntensity = true;
		PP.SceneFringeIntensity = 0.f;
		PP.bOverride_FilmGrainIntensity = true;
		PP.FilmGrainIntensity = 0.f;
		PP.bOverride_MotionBlurAmount = true;
		PP.MotionBlurAmount = 0.f;
	}
	// Fülllicht neben der Kamera: gleichmäßig von vorn, ohne Schatten
	Fill->SetWorldLocation(CameraPos + FVector(0.f, Distance * 0.25f, Distance * 0.35f));
	Fill->SetAttenuationRadius(Distance * 6.f);
	Fill->SetIntensity(18.f * FMath::Square(Distance * 0.01f) * 100.f);
}

void ALAStudio::Shoot(int32 View)
{
	const FEntry& Entry = Entries[EntryIndex];
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Export/TripoRefs") / Entry.Group / Entry.Name);
	FScreenshotRequest::RequestScreenshot(Dir / FString::Printf(TEXT("%s.png"), ViewNames[View]), false, false);
}

void ALAStudio::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (WaitFrames > 0)
	{
		--WaitFrames;
		return;
	}
	if (EntryIndex >= Entries.Num())
	{
		return;
	}
	if (ViewIndex < 0 || ViewIndex >= 5)
	{
		if (ViewIndex >= 5)
		{
			EndEntry();
		}
		++EntryIndex;
		ViewIndex = -1;
		if (EntryIndex >= Entries.Num())
		{
			UE_LOG(LogTemp, Display, TEXT("LAStudio: fertig"));
			FPlatformMisc::RequestExit(false);
			return;
		}
		BeginEntry();
		ViewIndex = 0;
		PlaceView(0);
		WaitFrames = 36;   // beim ersten Blick auf ein neues Teil brauchen Materialien und Netze einen Moment (sonst sieht man Platzhalterfarben)
		bShotTaken = false;
		return;
	}
	if (!bShotTaken)
	{
		Shoot(ViewIndex);
		bShotTaken = true;
		WaitFrames = 4;
		return;
	}
	++ViewIndex;
	bShotTaken = false;
	if (ViewIndex < 5)
	{
		PlaceView(ViewIndex);
		WaitFrames = 5;
	}
}
