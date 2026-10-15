#include "World/LAShieldDome.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Core/LAGameState.h"
#include "World/LALayout.h"

ALAShieldDome::ALAShieldDome()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ALAShieldDome::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/World/SM_LAShieldDome.SM_LAShieldDome"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Shape)
	{
		return;
	}
	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
	Component->SetStaticMesh(Shape);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetCanEverAffectNavigation(false);
	Component->SetCastShadow(false);
	Component->SetupAttachment(GetRootComponent());
	Component->RegisterComponent();
	Material = Component->CreateDynamicMaterialInstance(0);

	// Unsichtbare Kugel nur für Pfeile: Pfeile (Objekttyp DD_Projectile) prallen an der Kuppel ab, Kobolde, Spieler und Zielstrahlen gehen hindurch
	if (UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"), nullptr, LOAD_Quiet | LOAD_NoWarn))
	{
		Blocker = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Blocker->SetStaticMesh(Ball);
		Blocker->SetVisibility(false);
		Blocker->SetCastShadow(false);
		Blocker->SetCanEverAffectNavigation(false);
		Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Blocker->SetCollisionObjectType(ECC_WorldStatic);
		Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
		Blocker->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);   // DD_Projectile
		Blocker->SetupAttachment(GetRootComponent());
		Blocker->SetWorldLocation(FVector(LALayout::ShieldCenterX, 0.0, 0.0));
		Blocker->SetWorldScale3D(FVector(float(LALayout::ShieldRadius) / 50.f));   // Engine-Kugel hat Radius 50
		Blocker->RegisterComponent();
	}
}

void ALAShieldDome::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Offen in Elite- und Bosswellen: das Schild blendet sich aus, Pfeile gehen hindurch
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	const float Target = State && State->IsShieldOpen() ? 1.f : 0.f;
	if (!FMath::IsNearlyEqual(OpenValue, Target, 0.001f))
	{
		OpenValue = FMath::FInterpConstantTo(OpenValue, Target, DeltaSeconds, 1.2f);
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Open"), OpenValue);
		}
		if (Blocker)
		{
			Blocker->SetCollisionEnabled(OpenValue > 0.5f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
		}
	}
	if (PulseValue > 0.f)
	{
		PulseValue = FMath::Max(0.f, PulseValue - DeltaSeconds * 0.8f);
		if (Material)
		{
			Material->SetScalarParameterValue(TEXT("Pulse"), PulseValue);
		}
	}
}

void ALAShieldDome::Flash(UWorld* World)
{
	for (TActorIterator<ALAShieldDome> It(World); It; ++It)
	{
		It->PulseValue = 1.f;
		return;
	}
}
