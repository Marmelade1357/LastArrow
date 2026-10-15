#include "Castle/LADefenseStructure.h"
#include "LastArrow.h"
#include "Castle/LAGateFxMath.h"
#include "Combat/LAHealthComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Core/LASfx.h"
#include "Weapons/LAImpactFx.h"
#include "Weapons/LAImpactFxMath.h"
#include "NavigationSystem.h"
#include "NavAreas/NavArea_Null.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ALADefenseStructure::ALADefenseStructure()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // läuft nur beim Treffer-Wackeln und beim Sturz
	bReplicates = true;
	bAlwaysRelevant = true;   // Den Zustand des Tors brauchen alle Spieler, egal wie weit weg

	// Als Dynamic Obstacle wird die Box nicht ins NavMesh gebacken, sondern als Modifier eingetragen.
	// Nur so kann sie bei "Dynamic Modifiers Only" zur Laufzeit wieder verschwinden (Architektur 6.1).
	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetBoxExtent(FVector(50.f, 300.f, 250.f));
	Blocker->SetCollisionProfileName(TEXT("BlockAll"));
	// Das geschlossene Tor hält Enten und Pfeile auf, aber nicht den Spieler (sonst wäre er im Schloss gefangen)
	Blocker->SetCollisionResponseToChannel(ECC_LA_Player, ECR_Ignore);
	Blocker->bDynamicObstacle = true;
	Blocker->SetAreaClassOverride(UNavArea_Null::StaticClass());
	RootComponent = Blocker;

	// Platzhalter: Würfel in Größe der Box, im Blueprint durch das echte Tor ersetzen
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Blocker);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetRelativeScale3D(FVector(1.f, 6.f, 5.f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}

	GateMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Castle/SM_LAGate.SM_LAGate")));
	for (int32 Stage = 1; Stage <= 3; ++Stage)
	{
		DamagedMeshAssets.Add(TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(
			FString::Printf(TEXT("/Game/LastArrow/Art/Castle/SM_LAGateDamaged%d.SM_LAGateDamaged%d"), Stage, Stage))));
	}

	Health = CreateDefaultSubobject<ULAHealthComponent>(TEXT("Health"));
}

void ALADefenseStructure::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* GateMesh = GateMeshAsset.LoadSynchronous())
	{
		Mesh->SetStaticMesh(GateMesh);
		Mesh->SetRelativeLocation(FVector::ZeroVector);
		Mesh->SetRelativeScale3D(FVector::OneVector);
	}
	// Modelle je Schadensstufe: Stufe 0 ist das heile Tor, danach die beschädigten Varianten
	StageMeshes.Reset();
	StageMeshes.Add(Mesh->GetStaticMesh());
	for (const TSoftObjectPtr<UStaticMesh>& Damaged : DamagedMeshAssets)
	{
		StageMeshes.Add(Damaged.LoadSynchronous());
	}
	BlockerCollision = Blocker->GetCollisionEnabled();
	Health->OnHealthChanged.AddDynamic(this, &ALADefenseStructure::HandleHealthChanged);
	Health->OnDied.AddDynamic(this, &ALADefenseStructure::HandleDied);
	if (HasAuthority())
	{
		Health->SetMaxHealth(StructureHealth, true);
	}
}

void ALADefenseStructure::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALADefenseStructure, bDestroyed);
	DOREPLIFETIME(ALADefenseStructure, RepairCount);
}

float ALADefenseStructure::DamageStructure(float Amount, AActor* Attacker)
{
	if (!HasAuthority() || bDestroyed)
	{
		return 0.f;
	}
	return Health->ApplyDamage(Amount, Attacker, nullptr);
}

void ALADefenseStructure::HandleHealthChanged(ULAHealthComponent* HealthComp, float NewHealth, float Delta)
{
	// Schadensstufe aus den (replizierten) Lebenspunkten: Server und Clients sehen dieselben Risse
	const int32 NewStage = LAGateFx::DamageStage(HealthComp->GetHealthPercent());
	if (NewStage != DamageStage)
	{
		DamageStage = NewStage;
		if (StageMeshes.IsValidIndex(DamageStage) && StageMeshes[DamageStage])
		{
			Mesh->SetStaticMesh(StageMeshes[DamageStage]);
		}
	}

	if (Delta < 0.f && !bDestroyedStateApplied)
	{
		LastDamageTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		// Schlag aufs Tor: dumpfer Holzton an jedem Rechner, der die Lebenspunkte sieht
		ULASfxSubsystem::PlayAt(this, ELASfx::HitWood, GetActorLocation() + FVector(0.0, 0.0, 120.0), 0.9f, FMath::RandRange(0.82f, 0.95f));
		ShakeAge = 0.f;   // Treffer-Wackeln
		SetActorTickEnabled(true);
		BP_OnDamaged(NewHealth, Delta);
	}
}

int32 ALADefenseStructure::GetRepairCost() const
{
	if (bDestroyed)
	{
		return 400;
	}
	const float Missing = 1.f - Health->GetHealthPercent();
	if (Missing < 0.001f)
	{
		return 0;
	}
	return FMath::Max(15, FMath::RoundToInt(300.f * Missing / 5.f) * 5);
}

bool ALADefenseStructure::Repair()
{
	if (!HasAuthority() || GetRepairCost() <= 0)
	{
		return false;
	}
	const bool bWasDestroyed = bDestroyed;
	bRepairRebuild = bWasDestroyed;
	if (bWasDestroyed)
	{
		bDestroyed = false;
		ApplyRebuiltState();
	}
	Health->ResetHealth();
	++RepairCount;
	OnRep_Repair();   // auch auf dem Server (und im Einzelspiel) abspielen
	return true;
}

void ALADefenseStructure::OnRep_Repair()
{
	if (RepairCount == LastRepairCount)
	{
		return;
	}
	LastRepairCount = RepairCount;
	StartRepairAnimation(bRepairRebuild || bDestroyedStateApplied);
}

void ALADefenseStructure::ApplyRebuiltState()
{
	if (!bDestroyedStateApplied)
	{
		return;
	}
	bDestroyedStateApplied = false;
	CollapseAge = -1.f;
	DamageStage = 0;
	if (StageMeshes.IsValidIndex(0) && StageMeshes[0])
	{
		Mesh->SetStaticMesh(StageMeshes[0]);
	}
	Blocker->SetCollisionEnabled(BlockerCollision);
	Blocker->SetCanEverAffectNavigation(true);
	FNavigationSystem::UpdateComponentData(*Blocker);
	UE_LOG(LogLastArrow, Log, TEXT("%s wurde wieder aufgebaut"), *GetName());
}

void ALADefenseStructure::StartRepairAnimation(bool bRise)
{
	bRepairRebuild = bRise;
	RepairAge = 0.f;
	KnocksDone = 0;
	ShakeAge = -1.f;
	if (bRise)
	{
		Mesh->SetRelativeTransform(LAGateFx::CollapseTransform(LAGateFx::CollapseDuration));   // liegt noch als Trümmer, dann richtet es sich auf
	}
	SetActorTickEnabled(true);
}

void ALADefenseStructure::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (RepairAge >= 0.f)
	{
		constexpr float KnockGap = 0.34f;
		const float Duration = bRepairRebuild ? 1.7f : 1.15f;
		RepairAge += DeltaSeconds;
		// Hammerschläge: Ton, Staub und ein kurzes Wackeln des Tors
		const int32 KnocksDue = FMath::Min(int32(RepairAge / KnockGap) + 1, bRepairRebuild ? 5 : 3);
		while (KnocksDone < KnocksDue)
		{
			const FVector At = GetActorLocation() + FVector(40.0, FMath::FRandRange(-180.0, 180.0), 40.0 + FMath::FRandRange(0.0, 120.0));
			ULASfxSubsystem::PlayAt(this, ELASfx::HitWood, At, 0.9f, KnocksDone % 2 ? 1.55f : 1.75f);
			ALAImpactFx::Spawn(GetWorld(), At, FVector::UpVector, LAFx::EKind::Dust, FLinearColor(0.85f, 0.75f, 0.55f));
			++KnocksDone;
		}
		const float SinceKnock = FMath::Fmod(RepairAge, KnockGap);
		if (bRepairRebuild)
		{
			const float T = FMath::Clamp(RepairAge / (Duration - 0.2f), 0.f, 1.f);
			const float Ease = T * T * (3.f - 2.f * T);
			FTransform Rise = LAGateFx::CollapseTransform(LAGateFx::CollapseDuration * (1.f - Ease));
			Rise.AddToTranslation(FVector(0.f, T < 1.f ? LAGateFx::HitShakeOffset(SinceKnock * 0.5f) * 0.8f : 0.f, 0.f));
			Mesh->SetRelativeTransform(Rise);
		}
		else
		{
			Mesh->SetRelativeLocation(FVector(0.0, RepairAge < Duration - 0.1f ? LAGateFx::HitShakeOffset(SinceKnock * 0.5f) * 0.8f : 0.f, 0.0));
		}
		if (RepairAge >= Duration)
		{
			RepairAge = -1.f;
			Mesh->SetRelativeTransform(FTransform::Identity);
			ULASfxSubsystem::PlayAt(this, ELASfx::StageFull, GetActorLocation() + FVector(0.0, 0.0, 150.0), 0.7f, 1.3f);   // fertig
			SetActorTickEnabled(false);
		}
		return;
	}

	if (CollapseAge >= 0.f)
	{
		CollapseAge += DeltaSeconds;
		const bool bLanded = CollapseAge >= LAGateFx::CollapseDuration;
		Mesh->SetRelativeTransform(LAGateFx::CollapseTransform(bLanded ? LAGateFx::CollapseDuration : CollapseAge));
		if (bLanded)
		{
			CollapseAge = -1.f;   // liegt als Trümmer am Boden
			SetActorTickEnabled(false);
		}
		return;
	}

	if (ShakeAge >= 0.f)
	{
		ShakeAge += DeltaSeconds;
		const bool bDone = ShakeAge >= LAGateFx::HitShakeDuration;
		Mesh->SetRelativeLocation(FVector(0.0, bDone ? 0.f : LAGateFx::HitShakeOffset(ShakeAge), 0.0));
		if (bDone)
		{
			ShakeAge = -1.f;
			SetActorTickEnabled(false);
		}
	}
}

FTransform ALADefenseStructure::GetMeshTransform() const
{
	return Mesh->GetRelativeTransform();
}

void ALADefenseStructure::HandleDied(ULAHealthComponent*, AController*)
{
	if (HasAuthority())
	{
		bDestroyed = true;
	}
	ApplyDestroyedState();
}

void ALADefenseStructure::OnRep_Destroyed()
{
	if (bDestroyed)
	{
		ApplyDestroyedState();   // Spieler, die später dazukommen, sehen das Tor schon offen
	}
	else if (bDestroyedStateApplied)
	{
		bRepairRebuild = true;
		ApplyRebuiltState();   // wieder aufgebaut
	}
}

void ALADefenseStructure::ApplyDestroyedState()
{
	if (bDestroyedStateApplied)
	{
		return;
	}
	bDestroyedStateApplied = true;

	Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blocker->SetCanEverAffectNavigation(false);   // nimmt den NavArea_Null-Modifier aus dem NavMesh
	// Das Tor fällt wirklich um (nach innen) und bleibt als Trümmer liegen
	ShakeAge = -1.f;
	CollapseAge = 0.f;
	SetActorTickEnabled(true);

	UE_LOG(LogLastArrow, Log, TEXT("%s ist gefallen"), *GetName());
	BP_OnDestroyed();
	OnStructureDestroyed.Broadcast();
}
