#include "Enemies/LADuckBase.h"
#include "Arrows/LALoadoutComponent.h"
#include "Castle/LADefenseStructure.h"
#include "Run/LARunMath.h"
#include "Core/LAGameState.h"
#include "EngineUtils.h"
#include "Weapons/LAImpactFx.h"
#include "Weapons/LAImpactFxMath.h"
#include "Arrows/LAArrowEffectMath.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Enemies/LAKoboldAnimInstance.h"
#include "Enemies/LAKoboldClips.h"
#include "Core/LASfx.h"
#include "Weapons/LABowFeelMath.h"
#include "Engine/StaticMeshSocket.h"
#include "World/LALayout.h"
#include "LastArrow.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "BrainComponent.h"
#include "Towers/LATower.h"
#include "EngineUtils.h"
#include "Castle/LAGoldPile.h"
#include "Castle/LADefenseStructure.h"
#include "Castle/LATreasureVault.h"
#include "Components/BoxComponent.h"
#include "Core/LAGameState.h"
#include "Net/UnrealNetwork.h"
#include "Enemies/LADuckAnimMath.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/LAHitFeedbackMath.h"
#include "Combat/LAHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/LADuckTypeData.h"
#include "Enemies/LADuckAIController.h"
#include "Enemies/LAEnemyLane.h"
#include "Enemies/LAEnemyRegistry.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

ALADuckBase::ALADuckBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;   // Watscheln, Treffer-Pop und Todes-Schrumpfen
	bReplicates = true;
	SetNetUpdateFrequency(15.f);   // Architektur 5.5
	AIControllerClass = ALADuckAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Kapsel etwas grÃ¶ÃŸer als das Modell: groÃŸzÃ¼gige Trefferzone (Architektur 3.1a)
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(46.f, 80.f);
	Capsule->SetCollisionResponseToChannel(ECC_LA_Projectile, ECR_Overlap);
	// Enten blockieren sich nicht: Eine Ente mit Beute soll nicht von neu hereinkommenden aufgehalten werden
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Capsule->SetCollisionResponseToChannel(ECC_LA_Player, ECR_Overlap);   // und auch den Spieler nicht
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);   // Ziel-Trace des Bogens trifft die Ente
	Capsule->SetGenerateOverlapEvents(true);
	GetMesh()->SetGenerateOverlapEvents(false);   // Overlaps nur an der Kapsel (Architektur 3.5)

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 540.f, 0.f);
	Movement->MaxWalkSpeed = 350.f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	// Platzhalter wie beim Trainings-Dummy; im Blueprint durch das echte Entenmodell ersetzen
	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetCanEverAffectNavigation(false);   // Kobolde sind bewegliche Figuren und dÃ¼rfen das NavMesh nie verÃ¤ndern
	BodyMesh->SetupAttachment(Capsule);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetGenerateOverlapEvents(false);
	MeshBaseScale = FVector(0.8f, 0.8f, 1.1f);   // Platzhalter-Zylinder; das Entenmodell setzt 1
	BodyMesh->SetRelativeScale3D(MeshBaseScale);
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -25.f));
	if (CylinderMesh.Succeeded())
	{
		BodyMesh->SetStaticMesh(CylinderMesh.Object);
	}

	// Kopf: nur fÃ¼r den Kopftreffer-Trace, kollidiert mit nichts
	Head = CreateDefaultSubobject<USphereComponent>(TEXT("Head"));
	Head->SetupAttachment(Capsule);
	Head->InitSphereRadius(22.f);
	Head->SetRelativeLocation(FVector(16.f, 0.f, 56.f));   // am Kopf des Entenmodells (MaÃŸ der Standard-Ente)
	Head->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Head->SetCollisionResponseToAllChannels(ECR_Ignore);
	Head->SetGenerateOverlapEvents(false);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetCanEverAffectNavigation(false);
	HeadMesh->SetupAttachment(Head);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh->SetGenerateOverlapEvents(false);
	HeadMesh->SetRelativeScale3D(FVector(0.4f));
	if (SphereMesh.Succeeded())
	{
		HeadMesh->SetStaticMesh(SphereMesh.Object);
	}

	SackMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SackMesh"));
	SackMesh->SetCanEverAffectNavigation(false);
	SackMesh->SetupAttachment(Capsule);
	SackMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SackMesh->SetGenerateOverlapEvents(false);
	SackMesh->SetRelativeLocation(FVector(-35.f, 0.f, 30.f));
	SackMesh->SetRelativeScale3D(FVector(0.35f));
	SackMesh->SetVisibility(false);
	if (SphereMesh.Succeeded())
	{
		SackMesh->SetStaticMesh(SphereMesh.Object);
	}

	// Entenmodell in Teilen, damit Beine, FlÃ¼gel und Kopf einzeln animiert werden kÃ¶nnen
	auto MakePart = [this](TObjectPtr<UStaticMeshComponent>& Out, const TCHAR* Name)
	{
		Out = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Out->SetCanEverAffectNavigation(false);
		Out->SetupAttachment(BodyMesh);
		Out->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Out->SetGenerateOverlapEvents(false);
		Out->SetVisibility(false);   // sichtbar erst, wenn das Mesh geladen ist
	};
	MakePart(HeadPart, TEXT("DuckHeadPart"));
	MakePart(WingLeftPart, TEXT("DuckWingLeftPart"));
	MakePart(WingRightPart, TEXT("DuckWingRightPart"));
	MakePart(LegLeftPart, TEXT("DuckLegLeftPart"));
	MakePart(LegRightPart, TEXT("DuckLegRightPart"));

	KoboldMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("KoboldMesh"));
	KoboldMesh->SetCanEverAffectNavigation(false);
	KoboldMesh->SetupAttachment(BodyMesh);
	KoboldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	KoboldMesh->SetGenerateOverlapEvents(false);
	KoboldMesh->SetVisibility(false);   // sichtbar erst, wenn das Skelett-Mesh geladen ist
	KoboldMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	KoboldMeshAsset = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Ducks/kobold/SkeletalMeshes/SK_LAKobold.SK_LAKobold")));

	DuckMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Ducks/SM_LADuckTorso.SM_LADuckTorso")));
	HeadMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Ducks/SM_LADuckHead.SM_LADuckHead")));
	WingMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Ducks/SM_LADuckWing.SM_LADuckWing")));
	LegMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Ducks/SM_LADuckLeg.SM_LADuckLeg")));
	SackMaterialAsset = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Ducks/M_LAGold.M_LAGold")));

	Health = CreateDefaultSubobject<ULAHealthComponent>(TEXT("Health"));
	GoldPileClass = ALAGoldPile::StaticClass();
}

ALADuckBase* ALADuckBase::SpawnDuck(UWorld* World, const ULADuckTypeData* Type, ALAEnemyLane* InLane, float HealthMultiplier, const FVector* AtLocation, float StartProgress)
{
	if (!World || !Type || !Type->DuckClass || !InLane || InLane->GetNumPoints() < 2)
	{
		UE_LOG(LogLastArrow, Warning, TEXT("SpawnDuck: Welt, Typdaten, DuckClass oder Lane fehlt"));
		return nullptr;
	}

	// Aufeinanderfolgende Kobolde stehen nebeneinander statt exakt Ã¼bereinander: Wer im selben Punkt startet, verhakt sich im GedrÃ¤nge
	// (Detour Crowd) und bleibt am Spawn stehen. Der Versatz geht quer zur Laufrichtung.
	static int32 SpawnCounter = 0;
	static constexpr float Lateral[] = { 0.f, 60.f, -60.f, 120.f, -120.f, 30.f, -30.f, 90.f, -90.f };
	const FVector Start = InLane->GetPointLocation(0);
	const FVector Direction = (InLane->GetPointLocation(1) - Start).GetSafeNormal2D();
	const FVector Side = FVector(-Direction.Y, Direction.X, 0.0);
	const FVector Offset = Side * Lateral[SpawnCounter++ % UE_ARRAY_COUNT(Lateral)] - Direction * float(SpawnCounter % 3) * 25.f;
	const FTransform SpawnTransform(Direction.Rotation(), AtLocation ? *AtLocation : Start + Offset + FVector(0.f, 0.f, 100.f));

	ALADuckBase* Duck = World->SpawnActorDeferred<ALADuckBase>(Type->DuckClass, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Duck)
	{
		return nullptr;
	}
	Duck->SetLaneOffset(Lateral[(SpawnCounter - 1) % UE_ARRAY_COUNT(Lateral)] * 0.7f);   // bleibt die ganze Strecke ueber seine Spur
	Duck->InitDuck(Type, InLane, HealthMultiplier);
	if (AtLocation)
	{
		Duck->SetLaneProgress(StartProgress);
	}
	Duck->FinishSpawning(SpawnTransform);
	return Duck;
}

void ALADuckBase::InitDuck(const ULADuckTypeData* Type, ALAEnemyLane* InLane, float HealthMultiplier)
{
	if (!HasAuthority() || !Type)
	{
		return;
	}
	TypeData = Type;
	Lane = InLane;
	SpawnHealthMultiplier = HealthMultiplier;
	Health->SetMaxHealth(Type->MaxHealth * FMath::Max(HealthMultiplier, 0.01f), true);
	GetCharacterMovement()->MaxWalkSpeed = Type->WalkSpeed;
	BodyTint = Type->BodyTint;
	BodyScale = Type->BodyScale;
	PropMask = LAKoboldProps::MaskOf(Type->Props);
	PropData = Type->PropOverrides.Num() > 0 ? LAKoboldProps::Serialize(Type->PropOverrides) : FString();
	AnimTweaks = Type->AnimTweaks;
	AttackPeriod = FMath::Max(Type->AttackInterval, 0.1f);
	ApplyLook();
}

void ALADuckBase::ApplyAffixes(uint8 Mask)
{
	if (!HasAuthority())
	{
		return;
	}
	Affixes = Mask & LAAffix::AllBits;
	RecomputeSpeed();
	ApplyLook();
}

void ALADuckBase::BeginPlay()
{
	Super::BeginPlay();
	Health->OnDied.AddDynamic(this, &ALADuckBase::HandleDied);
	Health->OnHealthChanged.AddDynamic(this, &ALADuckBase::HandleHealthChanged);
	HeadBaseScale = HeadMesh->GetRelativeScale3D();

	// Entenmodell statt Platzhalter-Zylinder (FÃ¼ÃŸe am Kapselboden); fehlt es, bleibt der Zylinder
	if (UStaticMesh* DuckMesh = DuckMeshAsset.LoadSynchronous())
	{
		BodyMesh->SetStaticMesh(DuckMesh);
		BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
		MeshBaseScale = FVector::OneVector;
		HeadMesh->SetVisibility(false);   // der Kopf ist jetzt Teil des Modells, die Kapsel dafÃ¼r bleibt als Trefferzone

		// Gelenke im Rumpf-Raum: Kopf am Halsansatz, FlÃ¼gel an den Schultern (rechts gespiegelt), Beine an den HÃ¼ften
		auto LoadPart = [this](UStaticMeshComponent* Part, const TSoftObjectPtr<UStaticMesh>& Asset, const FVector& Joint, const FVector& PartScale, bool bTinted)
		{
			if (UStaticMesh* PartMesh = Asset.LoadSynchronous())
			{
				Part->SetStaticMesh(PartMesh);
				Part->SetRelativeLocation(Joint);
				Part->SetRelativeScale3D(PartScale);
				Part->SetVisibility(true);
				if (bTinted)
				{
					TintMaterials.Add(Part->CreateDynamicMaterialInstance(0));
				}
			}
		};
		// Gelenke stehen als Sockets am Rumpfmesh (Editor-Befehl LABuildKobold); ohne Sockets gelten die alten MaÃŸe
		auto SocketOr = [DuckMesh](const TCHAR* Name, const FVector& Fallback)
		{
			const UStaticMeshSocket* Socket = DuckMesh->FindSocket(Name);
			return Socket ? Socket->RelativeLocation : Fallback;
		};
		HeadJoint = SocketOr(TEXT("Head"), HeadJoint);
		ArmJoint = SocketOr(TEXT("ArmL"), ArmJoint);
		LegJoint = SocketOr(TEXT("LegL"), LegJoint);
		HeadCenterLocal = SocketOr(TEXT("HeadCenter"), HeadCenterLocal);
		HeadHitRadius = SocketOr(TEXT("HeadRadius"), FVector(HeadHitRadius, 0.f, 0.f)).X;
		if (USkeletalMesh* Rig = KoboldMeshAsset.LoadSynchronous())
		{
			// Geskinnter Kobold: Rumpf-Mesh bleibt nur als TrÃ¤ger der GrÃ¶ÃŸe und der Socket-Daten unsichtbar im Hintergrund
			bUseRig = true;
			BodyMesh->SetVisibility(false);
			KoboldMesh->SetSkeletalMesh(Rig);
			KoboldMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			KoboldMesh->SetAnimInstanceClass(ULAKoboldAnimInstance::StaticClass());
			KoboldMesh->SetVisibility(true);
			TintMaterials.Add(KoboldMesh->CreateDynamicMaterialInstance(0));
			BuildProps();
		}
		else
		{
			TintMaterials.Add(BodyMesh->CreateDynamicMaterialInstance(0));
			LoadPart(HeadPart, HeadMeshAsset, HeadJoint, FVector::OneVector, true);
			LoadPart(WingLeftPart, WingMeshAsset, ArmJoint, FVector::OneVector, true);
			LoadPart(WingRightPart, WingMeshAsset, FVector(ArmJoint.X, -ArmJoint.Y, ArmJoint.Z), FVector(1.f, -1.f, 1.f), true);
			LoadPart(LegLeftPart, LegMeshAsset, LegJoint, FVector::OneVector, true);
			LoadPart(LegRightPart, LegMeshAsset, FVector(LegJoint.X, -LegJoint.Y, LegJoint.Z), FVector::OneVector, true);
		}
	}
	if (UMaterialInterface* Gold = SackMaterialAsset.LoadSynchronous())
	{
		SackMesh->SetMaterial(0, Gold);
	}
	ApplyLook();
	if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
	{
		Registry->Register(this);
	}
}

void ALADuckBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
	{
		Registry->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

bool ALADuckBase::IsWeakSpotHit(const FVector& Start, const FVector& End) const
{
	FHitResult Hit;
	return Head->LineTraceComponent(Hit, Start, End, FCollisionQueryParams(SCENE_QUERY_STAT(DuckHead), false));
}

void ALADuckBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALADuckBase, CarriedGold);
	DOREPLIFETIME(ALADuckBase, bDying);
	DOREPLIFETIME(ALADuckBase, BodyTint);
	DOREPLIFETIME(ALADuckBase, BodyScale);
	DOREPLIFETIME(ALADuckBase, bAttacking);
	DOREPLIFETIME(ALADuckBase, bFusing);
	DOREPLIFETIME(ALADuckBase, AttackPeriod);
	DOREPLIFETIME(ALADuckBase, bLooting);
	DOREPLIFETIME(ALADuckBase, StatusFlags);
	DOREPLIFETIME(ALADuckBase, PropMask);
	DOREPLIFETIME(ALADuckBase, bCarriedRep);
	DOREPLIFETIME(ALADuckBase, KnockCounter);
	DOREPLIFETIME(ALADuckBase, PropData);
	DOREPLIFETIME(ALADuckBase, AnimTweaks);
	DOREPLIFETIME(ALADuckBase, Affixes);
	DOREPLIFETIME(ALADuckBase, HitSerial);
	DOREPLIFETIME(ALADuckBase, bLastHitHead);
}

bool ALADuckBase::IsAtLaneEnd() const
{
	return Lane && LaneProgress >= Lane->GetLength() - 1.f;
}

bool ALADuckBase::IsBlockedByStructure() const
{
	return Lane && !bPastGate && Lane->IsGateBlocking() && LaneProgress >= GetGateAttackDistance() - 1.f;
}

ALADefenseStructure* ALADuckBase::GetBlockingStructure() const
{
	return Lane ? Lane->GetBlockingStructure() : nullptr;
}

ALATreasureVault* ALADuckBase::GetVault() const
{
	const ALAGameState* GameState = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	return GameState ? GameState->GetVault() : nullptr;
}

bool ALADuckBase::IsInLootZone() const
{
	const ALATreasureVault* Vault = GetVault();
	const UBoxComponent* Zone = Vault ? Vault->GetLootZone() : nullptr;
	if (!Zone)
	{
		return false;
	}
	const FVector Local = Zone->GetComponentTransform().InverseTransformPosition(GetActorLocation());
	const FVector Extent = Zone->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

float ALADuckBase::GetHeartDamage() const
{
	return TypeData ? TypeData->HeartDamage : 10.f;
}

int32 ALADuckBase::GetStealAmount() const
{
	return TypeData ? TypeData->StealAmount : 0;
}

float ALADuckBase::GetStructureDamagePerHit() const
{
	return TypeData ? TypeData->StructureDamage * TypeData->StructureDamageMultiplier : 0.f;
}

float ALADuckBase::GetAttackInterval() const
{
	return TypeData ? TypeData->AttackInterval : 1.f;
}

void ALADuckBase::StartLooting()
{
	if (HasAuthority())
	{
		Multicast_StartLooting();
	}
}

void ALADuckBase::Multicast_StartLooting_Implementation()
{
	BP_OnStartLooting();
}

void ALADuckBase::SetLoot(int32 Gold)
{
	if (!HasAuthority())
	{
		return;
	}
	bHasLooted = true;
	CarriedGold = FMath::Max(0, Gold);
	UpdateSackVisuals();
	BP_OnCarryingChanged(CarriedGold);
}

void ALADuckBase::OnRep_CarriedGold()
{
	UpdateSackVisuals();
	BP_OnCarryingChanged(CarriedGold);
}

void ALADuckBase::UpdateSackVisuals()
{
	SackMesh->SetVisibility(CarriedGold > 0);
}

void ALADuckBase::UpdateRush(const FVector& Target)
{
	const float RushDistance = TypeData ? TypeData->RushDistance : 0.f;
	SetRushing(RushDistance > 0.f && FVector::Dist2D(GetActorLocation(), Target) < RushDistance);
}

void ALADuckBase::SetRushing(bool bNewRushing)
{
	if (bRushing == bNewRushing)
	{
		return;
	}
	bRushing = bNewRushing;
	RecomputeSpeed();
}

void ALADuckBase::RecomputeSpeed()
{
	const float BaseSpeed = TypeData ? TypeData->WalkSpeed : 350.f;
	GetCharacterMovement()->MaxWalkSpeed = BaseSpeed * ((Affixes & LAAffix::Swift) ? LAAffix::SwiftSpeed : 1.f) * (bRushing ? RushSpeedMultiplier : 1.f) * LABowFeel::SlowMultiplier(SlowFactor, SlowTime) * ((FreezeTime > 0.f || StunTime > 0.f || LandStillTime > 0.f) ? 0.f : 1.f);
}

void ALADuckBase::ApplyBurn(float Dps, float Duration, AController* InInstigator)
{
	if (!HasAuthority() || Dps <= 0.f || Duration <= 0.f || bDyingVisualsApplied)
	{
		return;
	}
	BurnDps = FMath::Max(BurnDps * (BurnTime > 0.f ? 1.f : 0.f), Dps);
	BurnTime = FMath::Max(BurnTime, Duration);
	BurnInstigator = InInstigator;
	StatusFlags |= 1;
}

void ALADuckBase::ApplySlow(float Factor, float Duration)
{
	if (!HasAuthority() || Duration <= 0.f || Factor >= 1.f || bDyingVisualsApplied)
	{
		return;
	}
	SlowFactor = Factor;
	SlowTime = FMath::Max(SlowTime, Duration);
	StatusFlags |= 2;
	RecomputeSpeed();
}

void ALADuckBase::ApplyBleed(float DpsPerStack, float Duration, int32 MaxStacks, AController* InInstigator, bool bSpread)
{
	if (!HasAuthority() || DpsPerStack <= 0.f || Duration <= 0.f || bDyingVisualsApplied)
	{
		return;
	}
	BleedMaxStacks = FMath::Max(1, MaxStacks);
	BleedStacks = FMath::Min(BleedStacks + 1, BleedMaxStacks);
	BleedPerStack = FMath::Max(BleedPerStack, DpsPerStack);
	BleedTime = FMath::Max(BleedTime, Duration);   // jeder Treffer erneuert die Dauer
	BleedInstigator = InInstigator;
	bBleedSpreads = bBleedSpreads || bSpread;
	StatusFlags |= 8;
}

void ALADuckBase::ApplyFreeze(float Duration)
{
	if (!HasAuthority() || Duration <= 0.f || bDyingVisualsApplied)
	{
		return;
	}
	FreezeTime = FMath::Max(FreezeTime, Duration);
	StatusFlags |= 4;
	RecomputeSpeed();
}

void ALADuckBase::ApplyStun(float Duration)
{
	if (!HasAuthority() || Duration <= 0.f || bDyingVisualsApplied)
	{
		return;
	}
	StunTime = FMath::Max(StunTime, Duration);
	RecomputeSpeed();
}

void ALADuckBase::Pull(const FVector& Velocity)
{
	if (!HasAuthority() || bDyingVisualsApplied || IsHeavy() || Velocity.IsNearlyZero())
	{
		return;
	}
	LastPull = Velocity;
	LaunchCharacter(FVector(Velocity.X, Velocity.Y, 0.0), true, false);
}

void ALADuckBase::KnockBack(const FVector& Direction, float Speed)
{
	if (!HasAuthority() || bDyingVisualsApplied || bCarried || IsHeavy() || Speed <= 0.f)
	{
		return;
	}
	Pull(Direction.GetSafeNormal2D() * Speed);
	StunTime = FMath::Max(StunTime, 0.45f);   // kurz benommen, solange der RÃ¼ckstoÃŸ lÃ¤uft
	RecomputeSpeed();
	++KnockCounter;
	KnockAge = 0.f;
}

void ALADuckBase::OnArrowHit(const FLAArrowPayload& Payload, bool bWeakSpot, const FVector&)
{
	if (!HasAuthority())
	{
		return;
	}
	bLastHitHead = bWeakSpot;
	++HitSerial;
	StartHitReact(bWeakSpot);   // der Server bekommt kein OnRep
	ApplyBurn(Payload.BurnDps, Payload.BurnDuration, Payload.InstigatorController.Get());
	ApplySlow(Payload.SlowFactor, Payload.SlowDuration);
	ApplyBleed(Payload.BleedDps, Payload.BleedDuration, 5, Payload.InstigatorController.Get(), Payload.bBleedSpreads);
	if (Payload.FreezeChance > 0.f && FMath::FRand() < Payload.FreezeChance)
	{
		ApplyFreeze(Payload.FreezeDuration);
	}
	if (Payload.StunChance > 0.f && FMath::FRand() < Payload.StunChance)
	{
		ApplyStun(Payload.StunDuration);
	}
}

void ALADuckBase::OnRep_HitReact()
{
	StartHitReact(bLastHitHead);
}

void ALADuckBase::StartHitReact(bool bHead)
{
	if (bDyingVisualsApplied)
	{
		return;
	}
	HitReactAge = 0.f;
	bHitReactHead = bHead;
	// Tank wankt kaum, der kleine Speed taumelt stark
	HitReactStrength = BodyScale > 1.25f ? 0.4f : (BodyScale < 0.9f ? 1.5f : 1.f);
	// Quieken: grÃ¶ÃŸere Kobolde klingen tiefer
	ULASfxSubsystem::PlayAt(this, ELASfx::KoboldHurt, GetActorLocation() + FVector(0.0, 0.0, 100.0), 0.8f,
		FMath::Clamp(1.15f / FMath::Max(BodyScale, 0.5f), 0.7f, 1.5f) * (bHead ? 1.15f : 1.f));
}

void ALADuckBase::UpdateStatus(float DeltaSeconds)
{
	if (HasAuthority() && !bDyingVisualsApplied)
	{
		if (BurnTime > 0.f)
		{
			BurnTime -= DeltaSeconds;
			BurnCarry += BurnDps * DeltaSeconds;
			if (BurnCarry >= 3.f)   // in kleinen StÃ¶ÃŸen abziehen, nicht jeden Frame
			{
				const float Amount = BurnCarry;
				BurnCarry = 0.f;
				Health->ApplyDamage(Amount, this, BurnInstigator.Get());
			}
			if (BurnTime <= 0.f)
			{
				BurnTime = 0.f;
				BurnDps = 0.f;
				StatusFlags &= ~uint8(1);
			}
		}
		if (BleedTime > 0.f)
		{
			BleedTime -= DeltaSeconds;
			BleedCarry += LAArrowFx::BleedDps(BleedPerStack, BleedStacks, BleedMaxStacks) * DeltaSeconds;
			if (BleedCarry >= 2.f)
			{
				const float Amount = BleedCarry;
				BleedCarry = 0.f;
				Health->ApplyDamage(Amount, this, BleedInstigator.Get());
			}
			if (BleedTime <= 0.f)
			{
				BleedTime = 0.f;
				BleedStacks = 0;
				BleedPerStack = 0.f;
				bBleedSpreads = false;
				StatusFlags &= ~uint8(8);
			}
		}
		if (FreezeTime > 0.f || StunTime > 0.f)
		{
			FreezeTime = FMath::Max(0.f, FreezeTime - DeltaSeconds);
			StunTime = FMath::Max(0.f, StunTime - DeltaSeconds);
			if (FreezeTime <= 0.f)
			{
				StatusFlags &= ~uint8(4);
			}
			if (FreezeTime <= 0.f && StunTime <= 0.f)
			{
				RecomputeSpeed();
			}
		}
		if (SlowTime > 0.f)
		{
			SlowTime -= DeltaSeconds;
			if (SlowTime <= 0.f)
			{
				SlowTime = 0.f;
				SlowFactor = 1.f;
				StatusFlags &= ~uint8(2);
			}
			RecomputeSpeed();
		}
	}

	// FÃ¤rbung auf allen Maschinen: brennend orange flackernd, verlangsamt eisblau
	if (StatusFlags != 0 && !bDyingVisualsApplied)
	{
		StatusTintAge += DeltaSeconds;
		FLinearColor Tint = BodyTint;
		if (StatusFlags & 1)
		{
			Tint = FMath::Lerp(Tint, FLinearColor(1.f, 0.38f, 0.04f), 0.55f + 0.25f * FMath::Sin(StatusTintAge * 18.f));
		}
		if (StatusFlags & 2)
		{
			Tint = FMath::Lerp(Tint, FLinearColor(0.3f, 0.8f, 1.f), 0.55f);
		}
		if (StatusFlags & 4)
		{
			Tint = FMath::Lerp(Tint, FLinearColor(0.55f, 0.82f, 1.f), 0.7f);
		}
		if (StatusFlags & 8)
		{
			Tint = FMath::Lerp(Tint, FLinearColor(0.5f, 0.02f, 0.03f), 0.4f);
		}
		for (UMaterialInstanceDynamic* Material : TintMaterials)
		{
			if (Material)
			{
				Material->SetVectorParameterValue(TEXT("Color"), Tint);
			}
		}
		bTintedByStatus = true;
	}
	else if (bTintedByStatus)
	{
		bTintedByStatus = false;
		for (UMaterialInstanceDynamic* Material : TintMaterials)
		{
			if (Material)
			{
				Material->SetVectorParameterValue(TEXT("Color"), BodyTint);
			}
		}
	}
}

void ALADuckBase::Escape()
{
	if (!HasAuthority() || bEscaped)
	{
		return;
	}
	bEscaped = true;
	UE_LOG(LogLastArrow, Log, TEXT("%s entkommt mit %d Gold"), *GetName(), CarriedGold);

	// Nicht sofort zerstÃ¶ren: Escape lÃ¤uft mitten im StateTree-Tick des eigenen Controllers
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetLifeSpan(0.1f);
}

float ALADuckBase::GetGateAttackDistance() const
{
	if (!Lane)
	{
		return 0.f;
	}
	const float StandOff = TypeData ? TypeData->AttackStandOff : 0.f;
	return FMath::Max(0.f, Lane->GetGateAttackDistance() - StandOff);
}

FVector ALADuckBase::GetGateAttackLocation() const
{
	return Lane ? Lane->GetLocationAtDistance(GetGateAttackDistance()) : GetActorLocation();
}

float ALADuckBase::ModifyIncomingDamage(float Damage, const FLAArrowPayload& Payload, bool bWeakSpot, const FVector& ShotDirection) const
{
	if (Affixes & LAAffix::Armored)
	{
		Damage *= bWeakSpot ? LAAffix::ArmoredHead : LAAffix::ArmoredBody;
	}
	const float Front = TypeData ? TypeData->ShieldFrontFactor : 1.f;
	if (Front >= 1.f || bWeakSpot || ShotDirection.IsNearlyZero())
	{
		return Damage;
	}
	// Der Pfeil kommt von vorn, wenn er dem Blick des Kobolds entgegenfliegt
	if (FVector::DotProduct(ShotDirection.GetSafeNormal(), GetActorForwardVector()) > -0.3f)
	{
		return Damage;
	}
	// Durchschlagende Pfeile drÃ¼cken das Schild zur HÃ¤lfte weg
	const float Factor = Payload.PierceLeft > 0 ? FMath::Lerp(Front, 1.f, 0.5f) : Front;
	return Damage * Factor;
}

void ALADuckBase::SetCarried(bool bInCarried)
{
	if (!HasAuthority() || bCarried == bInCarried)
	{
		return;
	}
	bCarried = bInCarried;
	bCarriedRep = bInCarried;
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (bCarried)
	{
		// Im Griff des Vogels: Pfeile treffen weiter (Projektil-Kanal), aber nichts schiebt oder blockiert ihn mehr
		SavedResponses = Capsule->GetCollisionResponseToChannels();
		for (const ECollisionChannel Channel : { ECC_Pawn, ECC_WorldStatic, ECC_WorldDynamic, ECC_PhysicsBody, ECC_Vehicle, ECC_Destructible })
		{
			Capsule->SetCollisionResponseToChannel(Channel, ECR_Ignore);
		}
	}
	else
	{
		Capsule->SetCollisionResponseToChannels(SavedResponses);
	}
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		if (UBrainComponent* Brain = AI->GetBrainComponent())
		{
			if (bCarried)
			{
				Brain->PauseLogic(TEXT("Getragen"));
			}
			else
			{
				Brain->ResumeLogic(TEXT("Getragen"));   // erst die Pause aufheben, sonst bleibt der Baum nach dem Neustart pausiert
				Brain->RestartLogic();                  // von vorn: sonst lÃ¤uft er zu seinem alten Ziel am Feindtor zurÃ¼ck
			}
		}
		if (bCarried)
		{
			AI->StopMovement();
		}
	}
	GetCharacterMovement()->SetMovementMode(bCarried ? MOVE_None : MOVE_Falling);
}

FString ALADuckBase::DebugState() const
{
	const AAIController* AI = Cast<AAIController>(GetController());
	const UBrainComponent* Brain = AI ? AI->GetBrainComponent() : nullptr;
	return FString::Printf(TEXT("Modus=%d Tempo=%.0f Geschw=%.0f Brain=%s%s Carried=%d Land=%.2f Frozen=%d Stun=%d Attack=%d Loot=%d Fuse=%d Escaped=%d Controller=%s"),
		int32(GetCharacterMovement()->MovementMode.GetValue()), GetCharacterMovement()->MaxWalkSpeed, GetVelocity().Size(),
		Brain ? (Brain->IsRunning() ? TEXT("laeuft") : TEXT("steht")) : TEXT("keins"), Brain && Brain->IsPaused() ? TEXT("+pausiert") : TEXT(""),
		bCarried ? 1 : 0, LandStillTime, IsFrozen() ? 1 : 0, IsStunned() ? 1 : 0, bAttacking ? 1 : 0, bLooting ? 1 : 0, bFusing ? 1 : 0, bEscaped ? 1 : 0, *GetNameSafe(GetController()));
}

void ALADuckBase::UpdateTowerFreeze(float DeltaSeconds)
{
	if (!HasAuthority() || bDyingVisualsApplied || bCarried || !TypeData || TypeData->TowerFreezeRange <= 0.f || IsFrozen())
	{
		return;
	}
	FreezeCastTimer += DeltaSeconds;
	if (FreezeCastTimer < TypeData->TowerFreezeInterval)
	{
		return;
	}
	ALATower* Best = nullptr;
	float BestDistance = FMath::Square(TypeData->TowerFreezeRange);
	for (TActorIterator<ALATower> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (!It->IsFrosted() && Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = *It;
		}
	}
	if (Best)
	{
		FreezeCastTimer = 0.f;
		Best->ApplyFrost(TypeData->TowerFreezeDuration, GetActorLocation() + FVector(0.0, 0.0, 120.0));
	}
	else
	{
		FreezeCastTimer = TypeData->TowerFreezeInterval;   // wartet auf ein Ziel in Reichweite
	}
}

void ALADuckBase::UpdateSummon(float DeltaSeconds)
{
	if (!HasAuthority() || bDyingVisualsApplied || bCarried || !TypeData || !TypeData->SummonType || TypeData->SummonInterval <= 0.f || !Lane)
	{
		return;
	}
	// Erst im Feld, nicht gleich am Start; Frieren und Betäuben unterbrechen das Zaubern
	if (LaneProgress < 500.f || IsFrozen() || IsStunned() || SummonedTotal >= TypeData->SummonLimit)
	{
		return;
	}
	SummonTimer += DeltaSeconds;
	if (SummonTimer < TypeData->SummonInterval)
	{
		return;
	}
	SummonTimer = 0.f;
	const FVector Right(-GetActorForwardVector().Y, GetActorForwardVector().X, 0.f);
	for (int32 i = 0; i < TypeData->SummonCount && SummonedTotal < TypeData->SummonLimit; ++i)
	{
		const float Side = (i % 2 == 0 ? 1.f : -1.f) * (90.f + 40.f * float(i / 2));
		const FVector At = GetActorLocation() + Right * Side - GetActorForwardVector() * 70.f;
		ALADuckBase* Minion = SpawnDuck(GetWorld(), TypeData->SummonType, Lane, SpawnHealthMultiplier * 0.8f, &At, LaneProgress);
		if (!Minion)
		{
			continue;
		}
		++SummonedTotal;
		ALAImpactFx::Spawn(GetWorld(), Minion->GetActorLocation() + FVector(0.0, 0.0, 40.0), FVector::UpVector, LAFx::EKind::Spark, FLinearColor(0.8f, 0.2f, 1.f));
	}
	ULASfxSubsystem::PlayAt(this, ELASfx::FireIgnite, GetActorLocation(), 0.8f, 0.7f);
	UE_LOG(LogLastArrow, Display, TEXT("BALANCE Beschwörer %s ruft Kobolde (insgesamt %d)"), *GetName(), SummonedTotal);
}

void ALADuckBase::UpdateDig(float DeltaSeconds)
{
	if (!HasAuthority() || bDyingVisualsApplied || !TypeData || TypeData->DigStartDistance <= 0.f || !Lane)
	{
		return;
	}
	if (bDigging)
	{
		DigAge += DeltaSeconds;
		if (DigAge >= TypeData->DigTime)
		{
			FinishDig();
		}
		return;
	}
	if (FString(FCommandLine::Get()).Contains(TEXT("LAEnemyDemo")) && FMath::FloorToInt(GetWorld()->GetTimeSeconds()) != DigDebugSecond)
	{
		DigDebugSecond = FMath::FloorToInt(GetWorld()->GetTimeSeconds());
		UE_LOG(LogLastArrow, Display, TEXT("BALANCE Grabprobe %s: Fortschritt %.0f, Abstand zum Tor %.0f, Tor blockiert %d, getragen %d, drüben %d | %s"), *GetName(), LaneProgress,
			FVector::Dist2D(GetActorLocation(), GetGateAttackLocation()), Lane->IsGateBlocking() ? 1 : 0, bCarried ? 1 : 0, bPastGate ? 1 : 0, *DebugState());
	}
	if (bPastGate || bCarried || !Lane->IsGateBlocking() || LaneProgress < 300.f)
	{
		return;
	}
	if (FVector::Dist2D(GetActorLocation(), GetGateAttackLocation()) <= TypeData->DigStartDistance)
	{
		StartDig();
	}
}

void ALADuckBase::StartDig()
{
	bDigging = true;
	DigAge = 0.f;
	ALAImpactFx::Spawn(GetWorld(), GetActorLocation() - FVector(0.0, 0.0, 60.0), FVector::UpVector, LAFx::EKind::Dust, FLinearColor(0.35f, 0.24f, 0.12f));
	ULASfxSubsystem::PlayAt(this, ELASfx::StickGround, GetActorLocation(), 1.f, 0.7f);
	SetCarried(true);              // Verhalten und Bewegung ruhen, nichts schiebt ihn
	SetActorHiddenInGame(true);    // repliziert: unter der Erde
	UE_LOG(LogLastArrow, Display, TEXT("BALANCE Tunnelgräber %s gräbt sich ein bei %s"), *GetName(), *GetActorLocation().ToCompactString());
}

void ALADuckBase::FinishDig()
{
	bDigging = false;
	bPastGate = true;
	const float Target = FMath::Min(Lane->GetGateAttackDistance() + 520.f, Lane->GetLength() - 150.f);
	const FVector Where = Lane->GetLocationAtDistance(Target) + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f);
	SetActorLocation(Where, false, nullptr, ETeleportType::TeleportPhysics);
	SetLaneProgress(Target);
	SetActorHiddenInGame(false);
	SetCarried(false);             // das Verhalten startet neu und läuft weiter zur Schatzkammer
	ALAImpactFx::Spawn(GetWorld(), Where - FVector(0.0, 0.0, 60.0), FVector::UpVector, LAFx::EKind::Dust, FLinearColor(0.35f, 0.24f, 0.12f));
	ULASfxSubsystem::PlayAt(this, ELASfx::StickGround, Where, 1.1f, 0.6f);
	UE_LOG(LogLastArrow, Display, TEXT("BALANCE Tunnelgräber %s taucht hinter dem Tor auf bei %s"), *GetName(), *Where.ToCompactString());
}

void ALADuckBase::UpdateTraits(float DeltaSeconds)
{
	UpdateSummon(DeltaSeconds);
	UpdateDig(DeltaSeconds);
	UpdateTowerFreeze(DeltaSeconds);
	if (HasAuthority() && Affixes != 0 && !bDyingVisualsApplied && Health->IsAlive())
	{
		if (Affixes & LAAffix::Regenerating)
		{
			RegenCarry += Health->GetMaxHealth() * LAAffix::RegenPerSecond * DeltaSeconds;
			if (RegenCarry >= 1.f)
			{
				Health->Heal(RegenCarry);
				RegenCarry = 0.f;
			}
		}
		if (Affixes & LAAffix::Warded)
		{
			AffixHealTimer += DeltaSeconds;
			if (AffixHealTimer >= LAAffix::WardedInterval)
			{
				AffixHealTimer = 0.f;
				if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
				{
					for (ALADuckBase* Other : Registry->GetDucks())
					{
						if (Other && Other != this && Other->IsAlive() && FVector::DistSquared(Other->GetActorLocation(), GetActorLocation()) <= FMath::Square(LAAffix::WardedRadius))
						{
							Other->Health->Heal(LAAffix::WardedHeal);
						}
					}
				}
			}
		}
	}
	if (!HasAuthority() || bDyingVisualsApplied || !TypeData || TypeData->HealAmount <= 0.f)
	{
		return;
	}
	HealTimer += DeltaSeconds;
	if (HealTimer < TypeData->HealInterval)
	{
		return;
	}
	HealTimer = 0.f;
	if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
	{
		for (ALADuckBase* Other : Registry->GetDucks())
		{
			if (Other && Other != this && Other->IsAlive() && FVector::DistSquared(Other->GetActorLocation(), GetActorLocation()) <= FMath::Square(TypeData->HealRadius))
			{
				Other->Health->Heal(TypeData->HealAmount);
			}
		}
	}
}

void ALADuckBase::RewardAndExplode(AController* Killer)
{
	if (!HasAuthority() || !TypeData)
	{
		return;
	}
	if (ALAGameState* State = GetWorld()->GetGameState<ALAGameState>())
	{
		State->AddKill();
	}
	if (bDetonated)
	{
		return;   // hat sich am Tor selbst gezÃ¼ndet: kein Gold, die Explosion ist schon passiert
	}
	// Gold fÃ¼rs TÃ¶ten: Basis aus der Koboldart, Bonus aus den Upgrades des SchÃ¼tzen
	if (TypeData->KillGold > 0)
	{
		float Bonus = 1.f;
		if (const APawn* Pawn = Killer ? Killer->GetPawn() : nullptr)
		{
			if (const ULALoadoutComponent* Loadout = Pawn->FindComponentByClass<ULALoadoutComponent>())
			{
				Bonus = Loadout->ResolveGlobal(ELAStat::GoldFromKills, 1.f);
			}
		}
		if (ALATreasureVault* Treasure = GetVault())
		{
			const ALAGameState* GS = GetWorld()->GetGameState<ALAGameState>();
			Treasure->AddGold(LARun::KillGold(TypeData->KillGold, Bonus * (GS ? GS->GetKillGoldScale() : 1.f) * (Affixes != 0 ? LAAffix::GoldBonus : 1.f)));
		}
	}
	// LegendÃ¤r "Funkenflug": brennende Kobolde explodieren beim Tod und setzen Nachbarn in Brand
	if (IsBurning())
	{
		const APawn* KillerPawn = Killer ? Killer->GetPawn() : nullptr;
		const ULALoadoutComponent* KillerLoadout = KillerPawn ? KillerPawn->FindComponentByClass<ULALoadoutComponent>() : nullptr;
		if (KillerLoadout && KillerLoadout->HasFlag(TEXT("BurningBlast")))
		{
			ALAImpactFx::Spawn(GetWorld(), GetActorLocation() + FVector(0.0, 0.0, 60.0), FVector::UpVector, LAFx::EKind::Fire, FLinearColor(1.f, 0.45f, 0.08f));
			ULASfxSubsystem::PlayAt(this, ELASfx::FireIgnite, GetActorLocation(), 1.f, 0.9f);
			if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
			{
				const TArray<TObjectPtr<ALADuckBase>> Others = Registry->GetDucks();
				for (ALADuckBase* Other : Others)
				{
					if (Other && Other != this && Other->IsAlive() && FVector::Dist(Other->GetActorLocation(), GetActorLocation()) <= 350.f)
					{
						Other->Health->ApplyDamage(40.f, this, Killer);
						Other->ApplyBurn(10.f, 3.f, Killer);
					}
				}
			}
		}
	}

	// Sprenger und explosive Kobolde: verletzen Tore und Mauern im Umkreis
	const bool bVolatile = (Affixes & LAAffix::Volatile) != 0;
	const float BlastRadius = FMath::Max(TypeData->DeathExplosionRadius, bVolatile ? LAAffix::VolatileRadius : 0.f);
	const float BlastDamage = FMath::Max(TypeData->DeathExplosionStructureDamage, bVolatile ? LAAffix::VolatileStructureDamage : 0.f);
	if (BlastRadius > 0.f && BlastDamage > 0.f)
	{
		for (TActorIterator<ALADefenseStructure> It(GetWorld()); It; ++It)
		{
			if (!It->IsDestroyed() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) <= BlastRadius)
			{
				It->DamageStructure(BlastDamage, this);
			}
		}
		ALAImpactFx::Spawn(GetWorld(), GetActorLocation() + FVector(0.0, 0.0, 60.0), FVector::UpVector, LAFx::EKind::Explosion, FLinearColor(1.f, 0.35f, 0.1f));
		ULASfxSubsystem::PlayAt(this, ELASfx::Explode, GetActorLocation(), 1.f, 1.f);
	}
}

bool ALADuckBase::IsRanged() const
{
	return TypeData && TypeData->AttackStandOff > 0.f;
}

void ALADuckBase::StartFuse()
{
	if (!HasAuthority() || bFusing || !TypeData || TypeData->FuseTime <= 0.f)
	{
		return;
	}
	bFusing = true;
	FuseAge = 0.f;
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
	ULASfxSubsystem::PlayAt(this, ELASfx::FireIgnite, GetActorLocation(), 0.8f, 1.3f);
}

void ALADuckBase::Detonate()
{
	if (!HasAuthority() || bDetonated || !TypeData)
	{
		return;
	}
	bDetonated = true;
	UE_LOG(LogLastArrow, Display, TEXT("BALANCE Sprenger zuendet am Tor (%s), Torschaden %.0f"), *GetName(), TypeData->FuseBlastDamage);
	const float Radius = TypeData->DeathExplosionRadius > 0.f ? TypeData->DeathExplosionRadius : 450.f;
	for (TActorIterator<ALADefenseStructure> It(GetWorld()); It; ++It)
	{
		if (!It->IsDestroyed() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) <= Radius)
		{
			It->DamageStructure(TypeData->FuseBlastDamage, this);
		}
	}
	ALAImpactFx::Spawn(GetWorld(), GetActorLocation() + FVector(0.0, 0.0, 60.0), FVector::UpVector, LAFx::EKind::Explosion, FLinearColor(1.f, 0.35f, 0.1f));
	ULASfxSubsystem::PlayAt(this, ELASfx::Explode, GetActorLocation(), 1.2f, 0.85f);
	Health->ApplyDamage(1.0e9f, this, nullptr);
}

void ALADuckBase::HandleDied(ULAHealthComponent*, AController* Killer)
{
	RewardAndExplode(Killer);
	ULASfxSubsystem::PlayAt(this, ELASfx::KoboldDie, GetActorLocation() + FVector(0.0, 0.0, 90.0), 0.9f, FMath::Clamp(1.1f / FMath::Max(BodyScale, 0.5f), 0.7f, 1.5f));
	if (HasAuthority() && bBleedSpreads && BleedPerStack > 0.f)
	{
		if (ULAEnemyRegistry* Reg = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
		{
			TArray<FVector> Points;
			TArray<ALADuckBase*> Candidates;
			for (ALADuckBase* Other : Reg->GetDucks())
			{
				if (Other && Other != this && Other->IsAlive())
				{
					Points.Add(Other->GetActorLocation());
					Candidates.Add(Other);
				}
			}
			const int32 Index = LAArrowFx::NearestTarget(GetActorLocation(), Points, {}, 600.f);
			if (Candidates.IsValidIndex(Index))
			{
				Candidates[Index]->ApplyBleed(BleedPerStack, FMath::Max(BleedTime, 3.f), BleedMaxStacks, BleedInstigator.Get(), true);
			}
		}
	}
	BurnTime = 0.f;
	SlowTime = 0.f;
	BleedTime = 0.f;
	BleedStacks = 0;
	FreezeTime = 0.f;
	StunTime = 0.f;
	StatusFlags = 0;
	bAttacking = false;
	bLooting = false;
	ApplyDyingVisuals();
	if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
	{
		Registry->Unregister(this);   // tote Enten sind keine Ziele mehr, auch wenn der Actor noch kurz existiert
	}
	BP_OnDied();

	if (!HasAuthority())
	{
		return;
	}
	bDying = true;
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		if (UBrainComponent* Brain = AI->GetBrainComponent())
		{
			Brain->StopLogic(TEXT("Ente tot"));
		}
		AI->StopMovement();
	}
	const bool bWasCarried = bCarried;
	if (bWasCarried)
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);   // im Flug erschossen: er stÃ¼rzt ab
		bCarried = false;
		GetCapsuleComponent()->SetCollisionResponseToChannels(SavedResponses);
	}
	GetCharacterMovement()->DisableMovement();
	if (bWasCarried)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
	DropLoot();
	SetLifeSpan(CorpseLifetime);
}

void ALADuckBase::OnRep_Dying()
{
	if (bDying)
	{
		ApplyDyingVisuals();   // fÃ¼r Spieler, die die Ente erst nach dem Tod sehen
	}
}

void ALADuckBase::ApplyDyingVisuals()
{
	if (bDyingVisualsApplied)
	{
		return;
	}
	bDyingVisualsApplied = true;
	if (AffixGem)
	{
		AffixGem->SetVisibility(false);
	}
	// Sturzart: vorerst fallen alle Kobolde nur nach hinten (die Varianten seitlich, nach vorn, brennend und gefroren sind in LAKoboldRig::EDeath
	// vorbereitet und lassen sich hier wieder einschalten)
	DeathKindByte = uint8(LAKoboldRig::EDeath::Back);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SackMesh->SetVisibility(false);

	// Der Kobold fÃ¤llt um und schrumpft danach weg, statt sofort zu verschwinden (ohne Skelett schrumpft er gleich)
	PopAge = -1.f;
	if (bUseRig)
	{
		DeathAge = 0.f;
		bShrinkStarted = false;
	}
	else
	{
		ShrinkAge = 0.f;
	}
}

void ALADuckBase::SetAttacking(bool bNewAttacking)
{
	if (bAttacking == bNewAttacking)
	{
		return;
	}
	bAttacking = bNewAttacking;
	AttackTime = 0.f;
}

void ALADuckBase::SetLooting(bool bNewLooting)
{
	if (bLooting == bNewLooting)
	{
		return;
	}
	bLooting = bNewLooting;
	LootTime = 0.f;
}

void ALADuckBase::OnRep_Attacking()
{
	AttackTime = 0.f;
}

float ALADuckBase::GetAttackPhase() const
{
	return bAttacking ? FMath::Clamp(AttackTime / FMath::Max(AttackPeriod, 0.1f), 0.f, 1.f) : 0.f;
}

FVector ALADuckBase::GetHeadWorldLocation() const
{
	return Head->GetComponentLocation();
}

void ALADuckBase::OnRep_Look()
{
	BuildProps();   // das ZubehÃ¶r kommt manchmal erst nach dem Beginn an
	ApplyLook();
}

void ALADuckBase::ApplyLook()
{
	BodyBaseScale = MeshBaseScale * BodyScale * ((Affixes & LAAffix::Armored) ? LAAffix::ScaleBonus : 1.f);
	if (PopAge < 0.f && ShrinkAge < 0.f)
	{
		BodyMesh->SetRelativeScale3D(BodyBaseScale);
	}
	for (UMaterialInstanceDynamic* Tint : TintMaterials)
	{
		if (Tint)
		{
			Tint->SetVectorParameterValue(TEXT("Color"), Affixes != 0 ? FMath::Lerp(BodyTint, LAAffix::MixedColor(Affixes), 0.4f) : BodyTint);
		}
	}
	UpdateAffixGem();

	// Trefferzonen wachsen mit der Art: Kapsel und Kopfzone sitzen am Modell, nicht an festen MaÃŸen
	// Sehr groÃŸe Arten (Boss) behalten eine schmalere Kapsel: sonst passen sie nicht durch Tore und Wege und bleiben stecken
	GetCapsuleComponent()->SetCapsuleSize(FMath::Min(46.f * BodyScale, 58.f), 80.f * BodyScale);
	Head->SetRelativeLocation(FVector(HeadCenterLocal.X * BodyScale, 0.f, (HeadCenterLocal.Z - 80.f) * BodyScale));
	Head->SetSphereRadius(HeadHitRadius * BodyScale);
	if (BodyMesh->GetStaticMesh() && !bDyingVisualsApplied)
	{
		BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
	}
}

void ALADuckBase::UpdateAffixGem()
{
	if (Affixes == 0 || bDyingVisualsApplied)
	{
		if (AffixGem)
		{
			AffixGem->SetVisibility(false);
		}
		return;
	}
	if (!AffixGem)
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"), nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!Sphere)
		{
			return;
		}
		AffixGem = NewObject<UStaticMeshComponent>(this, TEXT("AffixGem"));
		AffixGem->SetupAttachment(GetCapsuleComponent());
		AffixGem->SetStaticMesh(Sphere);
		AffixGem->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		AffixGem->SetCanEverAffectNavigation(false);
		AffixGem->SetCastShadow(false);
		AffixGem->SetRelativeScale3D(FVector(0.16f));
		AffixGem->RegisterComponent();
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"), nullptr, LOAD_Quiet | LOAD_NoWarn))
		{
			AffixGem->SetMaterial(0, UMaterialInstanceDynamic::Create(Base, AffixGem));
		}
	}
	AffixGem->SetVisibility(true);
	AffixGem->SetRelativeLocation(FVector(0.f, 0.f, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + 34.f));
	if (UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(AffixGem->GetMaterial(0)))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), LAAffix::MixedColor(Affixes) * 1.1f);
	}
}

void ALADuckBase::HandleHealthChanged(ULAHealthComponent*, float NewHealth, float Delta)
{
	// Auf Server und Clients (Health ist repliziert): jeder Treffer poppt sichtbar
	if (Delta < 0.f && NewHealth > 0.f && !bDyingVisualsApplied)
	{
		const float MaxHealth = FMath::Max(Health->GetMaxHealth(), 1.f);
		PopStrength = FMath::Clamp(-Delta / MaxHealth * 4.f, 0.6f, 1.5f);
		PopAge = 0.f;
	}
}

void ALADuckBase::UpdateStuckWatchdog(float DeltaSeconds)
{
	// Nur echte Kobolde mit Verhalten auf einem Weg; stehen sie beim Angriff, PlÃ¼ndern, ZÃ¼nden oder am Tor, ist das gewollt
	if (!HasAuthority() || !Lane || !TypeData || !TypeData->StateTree || DeathAge >= 0.f || bEscaped || bDyingVisualsApplied || bCarried)
	{
		StuckTime = 0.f;
		return;
	}
	if (bAttacking || bLooting || bFusing || IsBlockedByStructure() || IsFrozen())
	{
		StuckTime = 0.f;
		return;
	}
	if (GetVelocity().Size2D() > 12.f)
	{
		StuckTime = 0.f;
		return;
	}
	StuckTime += DeltaSeconds;
	if (StuckTime < 6.f)
	{
		return;
	}
	StuckTime = 0.f;
	// Steht er am Ende des Weges (in der Burg) und tut nichts: nie festsitzen lassen, sonst endet die Welle nie. Er zieht sich zurÃ¼ck und ist weg.
	if (LaneProgress >= Lane->GetLength() - 120.f)
	{
		UE_LOG(LogLastArrow, Warning, TEXT("%s stand untÃ¤tig am Ende des Weges bei %s und zieht sich zurÃ¼ck"), *GetName(), *GetActorLocation().ToCompactString());
		Escape();
		return;
	}
	// HÃ¤ngt seit 6 s: ein StÃ¼ck weiter auf den Weg setzen (auf das NavMesh) und die Bewegung neu anstoÃŸen
	StuckRescues = FMath::IsNearlyEqual(StuckRescueProgress, LaneProgress, 1.f) ? StuckRescues + 1 : 1;
	StuckRescueProgress = LaneProgress;
	// Kommt er an derselben Stelle immer wieder nicht weiter (z. B. LÃ¼cke im NavMesh am Ufer), wird jede Rettung weiter: 220, 600, 1000 ...
	const float Jump = StuckRescues <= 1 ? 220.f : 200.f + 400.f * float(StuckRescues - 1);
	const float Ahead = FMath::Min(LaneProgress + Jump, Lane->GetLength() - 50.f);
	FVector Target = Lane->GetLocationAtDistance(Ahead);
	if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation Projected;
		if (Nav->ProjectPointToNavigation(Target, Projected, FVector(300.f, 300.f, 500.f)))
		{
			Target = Projected.Location;
		}
	}
	// Diagnose: liegt er auf dem NavMesh, gibt es einen Weg zum nÃ¤chsten Punkt, und wie viele andere stehen mit ihm an derselben Stelle?
	{
		FString Info = TEXT("kein NavMesh");
		if (UNavigationSystemV1* DiagNav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
		{
			FNavLocation OnNav;
			const bool bOn = DiagNav->ProjectPointToNavigation(GetActorLocation(), OnNav, FVector(60.f, 60.f, 160.f));
			const FVector Next = Lane->GetLocationAtDistance(FMath::Min(LaneProgress + 600.f, Lane->GetLength() - 50.f));
			UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), GetActorLocation(), Next, this);
			Info = FString::Printf(TEXT("auf NavMesh %d, Weg zum Punkt %s: %s (%d Punkte)"), bOn ? 1 : 0, *Next.ToCompactString(),
				Path && Path->IsValid() ? (Path->IsPartial() ? TEXT("nur teilweise") : TEXT("ok")) : TEXT("keiner"), Path ? Path->PathPoints.Num() : 0);
		}
		int32 Neighbours = 0;
		for (TActorIterator<ALADuckBase> It(GetWorld()); It; ++It)
		{
			Neighbours += (*It != this && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < 120.f) ? 1 : 0;
		}
		UE_LOG(LogLastArrow, Warning, TEXT("%s Diagnose: %s, %d weitere in 120 cm, Rettung %d | %s"), *GetName(), *Info, Neighbours, StuckRescues, *DebugState());
	}
	UE_LOG(LogLastArrow, Warning, TEXT("%s hing bei %s fest (Fortschritt %.0f), wird auf den Weg zurÃ¼ckgesetzt"), *GetName(), *GetActorLocation().ToCompactString(), LaneProgress);
	SetActorLocation(Target + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}
}

void ALADuckBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateStuckWatchdog(DeltaSeconds);

	if (DeathAge >= 0.f)
	{
		DeathAge += DeltaSeconds;
		if (!bShrinkStarted && DeathAge >= LAKoboldRig::DeathFallTime + LAKoboldRig::DeathHoldTime)
		{
			bShrinkStarted = true;
			ShrinkAge = 0.f;
		}
	}
	if (ShrinkAge >= 0.f)
	{
		ShrinkAge += DeltaSeconds;
		const float Scale = LAHitFeedback::ShrinkScale(ShrinkAge, DeathShrinkDuration);
		BodyMesh->SetRelativeScale3D(BodyBaseScale * Scale);
		HeadMesh->SetRelativeScale3D(HeadBaseScale * Scale);
		if (ShrinkAge >= DeathShrinkDuration)
		{
			BodyMesh->SetVisibility(false);
			KoboldMesh->SetVisibility(false);
			HeadMesh->SetVisibility(false);
			ShrinkAge = -1.f;
		}
	}
	else if (PopAge >= 0.f)
	{
		PopAge += DeltaSeconds;
		const FVector Pop = LAHitFeedback::PopScale(PopAge, HitPopDuration, PopStrength);
		BodyMesh->SetRelativeScale3D(BodyBaseScale * Pop);
		HeadMesh->SetRelativeScale3D(HeadBaseScale * Pop);
		if (PopAge >= HitPopDuration)
		{
			PopAge = -1.f;
			BodyMesh->SetRelativeScale3D(BodyBaseScale);
			HeadMesh->SetRelativeScale3D(HeadBaseScale);
		}
	}

	if (bAttacking)
	{
		AttackTime += DeltaSeconds;
		if (AttackTime >= AttackPeriod)
		{
			AttackTime = FMath::Fmod(AttackTime, FMath::Max(AttackPeriod, 0.1f));
		}
	}

	if (bLooting)
	{
		LootTime += DeltaSeconds;
	}
	if (bFusing && TypeData)
	{
		// Lunte: der Kobold blinkt immer schneller rot
		FuseAge += DeltaSeconds;
		const float Progress = FMath::Clamp(FuseAge / FMath::Max(TypeData->FuseTime, 0.1f), 0.f, 1.f);
		const float Flash = 0.5f + 0.5f * FMath::Sin(FuseAge * FMath::Lerp(14.f, 46.f, Progress));
		for (UMaterialInstanceDynamic* Tint : TintMaterials)
		{
			if (Tint)
			{
				Tint->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(BodyTint, FLinearColor(1.f, 0.15f, 0.05f), Flash * (0.4f + 0.6f * Progress)));
			}
		}
		if (HasAuthority() && FuseAge >= TypeData->FuseTime)
		{
			Detonate();
		}
	}
	if (KnockAge >= 0.f)
	{
		KnockAge += DeltaSeconds;
		if (KnockAge >= LAKoboldClips::Get(LAKoboldClips::EClip::HitKnockback).Duration)
		{
			KnockAge = -1.f;
		}
	}
	if (HitReactAge >= 0.f)
	{
		HitReactAge += DeltaSeconds;
		if (HitReactAge >= LADuckAnim::HitReactDuration)
		{
			HitReactAge = -1.f;
		}
	}
	UpdateStatus(DeltaSeconds);
	UpdateTraits(DeltaSeconds);

	// Gehen, Angreifen und PlÃ¼ndern bewegen die einzelnen Glieder (nur sichtbare, lebende Enten)
	if (bUseRig)
	{
		UpdateRig(DeltaSeconds);
	}
	else if (!bDyingVisualsApplied && BodyMesh->GetStaticMesh() && WasRecentlyRendered(0.5f))
	{
		const float WalkSpeed = FMath::Max(GetCharacterMovement()->MaxWalkSpeed, 1.f);
		const float Speed01 = GetVelocity().Size2D() / WalkSpeed;
		WaddleTime += DeltaSeconds * FMath::Max(Speed01, 0.1f);

		LADuckAnim::FPose Pose = bAttacking ? LADuckAnim::Attack(GetAttackPhase())
			: (bLooting ? LADuckAnim::Loot(LootTime) : LADuckAnim::Walk(WaddleTime, Speed01));
		if (HitReactAge >= 0.f)
		{
			Pose = LADuckAnim::Combine(Pose, LADuckAnim::HitReact(HitReactAge, HitReactStrength, bHitReactHead));
		}
		const float BaseZ = -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		BodyMesh->SetRelativeRotation(FRotator(Pose.BodyPitch, 0.f, Pose.BodyRoll));
		BodyMesh->SetRelativeLocation(FVector(Pose.BodyLungeX * BodyScale, 0.f, BaseZ + Pose.BodyBobZ * BodyScale));
		HeadPart->SetRelativeLocationAndRotation(HeadJoint + FVector(Pose.HeadForwardX, 0.f, 0.f), FRotator(Pose.HeadPitch, 0.f, Pose.HeadRoll));
		WingLeftPart->SetRelativeRotation(FRotator(Pose.ArmSwing, 0.f, Pose.WingRoll));
		WingRightPart->SetRelativeRotation(FRotator(-Pose.ArmSwing, 0.f, -Pose.WingRoll));
		LegLeftPart->SetRelativeRotation(FRotator(Pose.LegSwing, 0.f, 0.f));
		LegRightPart->SetRelativeRotation(FRotator(-Pose.LegSwing, 0.f, 0.f));
	}
}

FVector ALADuckBase::GetBodyVisualScale() const
{
	return BodyMesh->GetRelativeScale3D();
}

bool ALADuckBase::IsBodyVisible() const
{
	return bUseRig ? KoboldMesh->IsVisible() : BodyMesh->IsVisible();
}

void ALADuckBase::DropLoot()
{
	ALATreasureVault* Vault = GetVault();
	if (CarriedGold <= 0 || !Vault)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* PileClass = GoldPileClass ? GoldPileClass.Get() : ALAGoldPile::StaticClass();
	if (ALAGoldPile* Pile = GetWorld()->SpawnActor<ALAGoldPile>(PileClass, GetActorLocation(), FRotator::ZeroRotator, Params))
	{
		Pile->InitPile(CarriedGold, Vault);
	}
	CarriedGold = 0;
}

bool ALADuckBase::IsShootable() const
{
	// Solange der Kobold noch in seiner Burg steht, ist er geschÃ¼tzt
	if (bDigging)
	{
		return false;   // unter der Erde
	}
	const FVector Location = GetActorLocation();
	return !LALayout::InEnemyFort(Location.X, Location.Y);
}

void ALADuckBase::BuildProps()
{
	if (!bUseRig)
	{
		return;
	}
	const FString Key = FString::Printf(TEXT("%d|%s"), PropMask, *PropData);
	if (Key == BuiltPropKey)
	{
		return;
	}
	BuiltPropKey = Key;
	for (UStaticMeshComponent* Old : PropComponents)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	PropComponents.Reset();
	const TArray<FLAPropPlacement> Placements = PropData.IsEmpty() ? LAKoboldProps::PlacementsFromMask(PropMask) : LAKoboldProps::Deserialize(PropData);
	for (UStaticMeshComponent* Part : LAKoboldProps::Build(this, KoboldMesh, Placements))
	{
		PropComponents.Add(Part);
	}
}

void ALADuckBase::SetPropPlacements(const TArray<FLAPropPlacement>& Placements)
{
	if (!HasAuthority())
	{
		return;
	}
	PropData = LAKoboldProps::Serialize(Placements);
	PropMask = 0;
	BuildProps();
}

void ALADuckBase::ApplyPreviewType(const ULADuckTypeData* Type)
{
	if (!HasAuthority() || !Type)
	{
		return;
	}
	BodyTint = Type->BodyTint;
	BodyScale = Type->BodyScale;
	PropMask = 0;
	PropData = LAKoboldProps::Serialize(Type->PropOverrides);
	AnimTweaks = Type->AnimTweaks;
	AttackPeriod = FMath::Max(Type->AttackInterval, 0.1f);
	ApplyLook();
	BuildProps();
}

void ALADuckBase::UpdateRig(float DeltaSeconds)
{
	if (!KoboldMesh->WasRecentlyRendered(0.5f))
	{
		return;
	}
	ULAKoboldAnimInstance* Anim = Cast<ULAKoboldAnimInstance>(KoboldMesh->GetAnimInstance());
	if (!Anim)
	{
		return;
	}
	if (bDyingVisualsApplied)
	{
		Anim->Input.bDead = true;
		Anim->Input.DeathAge = FMath::Max(DeathAge, 0.f);
		Anim->Input.DeathKind = LAKoboldRig::EDeath(DeathKindByte);
		Anim->Input.DeathClip = FMath::Frac(AnimOffset * 7.3f) < 0.5f ? 0 : 1;
		return;
	}
	const float WalkSpeed = FMath::Max(GetCharacterMovement()->MaxWalkSpeed, 1.f);
	const float Speed01 = PreviewSpeed >= 0.f ? PreviewSpeed : FMath::Clamp(GetVelocity().Size2D() / WalkSpeed, 0.f, 1.f);
	WaddleTime += DeltaSeconds * FMath::Max(Speed01, 0.1f) * (bRushing ? 1.4f : 1.f);

	FLAKoboldRigInput& Input = Anim->Input;
	Input.WalkPhase = WaddleTime * 1.6f;   // Doppelschritte pro Sekunde bei vollem Tempo
	Input.Speed01 = Speed01;
	Input.bRun = bRushing;
	Input.bAttacking = bAttacking;
	Input.AttackPhase = GetAttackPhase();
	Input.bLooting = bLooting;
	Input.LootTime = LootTime;
	Input.Time = GetWorld()->GetTimeSeconds() + AnimOffset;
	Input.HitAge = HitReactAge;
	Input.KnockAge = KnockAge;
	Input.HitStrength = HitReactStrength;
	Input.bHitHead = bHitReactHead;
	Input.bRanged = IsRanged();
	Input.bThrower = IsRanged() && (PropMask & (1 << int32(ELAKoboldProp::Bow))) == 0;
	Input.bCarried = bCarriedRep;
	// Fall und Landung aus der Bewegung ableiten (Server und Clients): ab etwa einer halben Sekunde Fallzeit gibt es eine Landung
	{
		const bool bFalling = !bCarriedRep && GetCharacterMovement()->IsFalling() && GetVelocity().Z < -150.f;
		if (bFalling)
		{
			AirTimeNow = AirTimeNow < 0.f ? 0.f : AirTimeNow + DeltaSeconds;
			LandAgeNow = -1.f;
		}
		else
		{
			if (AirTimeNow >= 0.5f)
			{
				LandAgeNow = 0.f;   // gerade gelandet
				if (HasAuthority())
				{
					LandStillTime = 0.9f;
					RecomputeSpeed();
				}
			}
			AirTimeNow = -1.f;
			if (LandAgeNow >= 0.f)
			{
				LandAgeNow += DeltaSeconds;
				if (LandAgeNow >= 0.9f)
				{
					LandAgeNow = -1.f;
				}
			}
		}
		if (HasAuthority() && LandStillTime > 0.f)
		{
			LandStillTime = FMath::Max(0.f, LandStillTime - DeltaSeconds);
			if (LandStillTime <= 0.f)
			{
				RecomputeSpeed();
			}
		}
		Input.AirTime = bFalling && AirTimeNow >= 0.2f ? AirTimeNow : -1.f;
		Input.LandAge = LandAgeNow;
	}
	Input.Tweaks = AnimTweaks;
	// Art, Anlauf, Kurve, Beute und Status
	const ULADuckTypeData* StyleType = TypeData;
	Input.Style = !StyleType ? LAKoboldRig::EStyle::Normal
		: (StyleType->Rank >= 2 ? LAKoboldRig::EStyle::King : (StyleType->Rank == 1 ? LAKoboldRig::EStyle::Captain
		: (StyleType->FuseTime > 0.f ? LAKoboldRig::EStyle::Bomber : (StyleType->HealAmount > 0.f ? LAKoboldRig::EStyle::Healer
		: (StyleType->ShieldFrontFactor < 0.99f ? LAKoboldRig::EStyle::Shield : LAKoboldRig::EStyle::Normal)))));
	const float Dt = FMath::Max(DeltaSeconds, 0.001f);
	const float YawNow = GetActorRotation().Yaw;
	const float TurnRate = FMath::FindDeltaAngleDegrees(PrevYaw, YawNow) / Dt;   // Grad pro Sekunde
	SmoothAccel = FMath::FInterpTo(SmoothAccel, FMath::Clamp((Speed01 - PrevSpeed01) / Dt / 2.5f, -1.f, 1.f), Dt, 6.f);
	SmoothTurn = FMath::FInterpTo(SmoothTurn, FMath::Clamp(TurnRate / 140.f, -1.f, 1.f), Dt, 5.f);
	PrevSpeed01 = Speed01;
	PrevYaw = YawNow;
	Input.Accel01 = SmoothAccel;
	Input.Turn01 = SmoothTurn * Speed01;
	Input.bCarrying = CarriedGold > 0;
	Input.bFrozen = IsFrozen();
	Input.bStunned = IsStunned();
	Input.bFusing = IsFusing();
}
