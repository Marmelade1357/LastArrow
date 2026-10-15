#include "Enemies/LATrainingDummy.h"
#include "LastArrow.h"
#include "Combat/LAHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ALATrainingDummy::ALATrainingDummy()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	// Kapsel etwa 15 % größer als das Mesh: großzügige Trefferzone (Architektur 3.1a)
	Body = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Body"));
	Body->InitCapsuleSize(46.f, 80.f);
	Body->SetCollisionProfileName(TEXT("Pawn"));
	Body->SetCollisionResponseToChannel(ECC_LA_Projectile, ECR_Overlap);
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);   // Ziel-Trace des Bogens trifft die Ente
	Body->SetGenerateOverlapEvents(true);
	RootComponent = Body;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(Body);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.1f));
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -25.f));
	if (CylinderMesh.Succeeded())
	{
		BodyMesh->SetStaticMesh(CylinderMesh.Object);
	}

	// Kopf: nur für den Kopftreffer-Trace, kollidiert mit nichts
	Head = CreateDefaultSubobject<USphereComponent>(TEXT("Head"));
	Head->SetupAttachment(Body);
	Head->InitSphereRadius(22.f);
	Head->SetRelativeLocation(FVector(0.f, 0.f, 55.f));
	Head->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Head->SetCollisionResponseToAllChannels(ECR_Ignore);
	Head->SetGenerateOverlapEvents(false);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(Head);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh->SetRelativeScale3D(FVector(0.4f));
	if (SphereMesh.Succeeded())
	{
		HeadMesh->SetStaticMesh(SphereMesh.Object);
	}

	Health = CreateDefaultSubobject<ULAHealthComponent>(TEXT("Health"));
}

void ALATrainingDummy::BeginPlay()
{
	Super::BeginPlay();
	Health->OnHealthChanged.AddDynamic(this, &ALATrainingDummy::HandleHealthChanged);
	Health->OnDied.AddDynamic(this, &ALATrainingDummy::HandleDied);
}

bool ALATrainingDummy::IsWeakSpotHit(const FVector& Start, const FVector& End) const
{
	FHitResult Hit;
	return Head->LineTraceComponent(Hit, Start, End, FCollisionQueryParams(SCENE_QUERY_STAT(DummyHead), false));
}

void ALATrainingDummy::HandleHealthChanged(ULAHealthComponent*, float NewHealth, float Delta)
{
	if (Delta > 0.f && NewHealth > 0.f)
	{
		SetAliveVisuals(true);   // wiederbelebt (läuft auf Server und Clients)
		BP_OnRespawned();
	}
	else if (Delta < 0.f)
	{
		BP_OnDamaged(NewHealth, Delta);
	}
}

void ALATrainingDummy::HandleDied(ULAHealthComponent*, AController*)
{
	SetAliveVisuals(false);
	BP_OnDied();
	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &ALATrainingDummy::Respawn, RespawnDelay);
	}
}

void ALATrainingDummy::Respawn()
{
	Health->ResetHealth();
}

void ALATrainingDummy::SetAliveVisuals(bool bAlive)
{
	BodyMesh->SetVisibility(bAlive);
	HeadMesh->SetVisibility(bAlive);
	Body->SetCollisionEnabled(bAlive ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}
