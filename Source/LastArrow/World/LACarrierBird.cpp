#include "World/LACarrierBird.h"
#include "Combat/LAHealthComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "LastArrow.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyLane.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "World/LATerrainMath.h"

namespace
{
	UStaticMesh* LoadBirdMesh(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Art/World/%s.%s"), Name, Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
	}
}

ALACarrierBird::ALACarrierBird()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetUpdateFrequency(20.f);
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	auto MakePart = [this](const TCHAR* Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
		return Part;
	};
	Body = MakePart(TEXT("Body"), Root);
	Body->SetRelativeScale3D(FVector(3.2f));
	// Trefferzone für Pfeile (wie bei den Kobolden: Projektil-Kanal überlappt, Sichtlinie des Bogens blockiert)
	HitSphere = CreateDefaultSubobject<USphereComponent>(TEXT("Hit"));
	HitSphere->SetupAttachment(Body);
	HitSphere->InitSphereRadius(34.f);
	HitSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitSphere->SetCollisionResponseToChannel(ECC_LA_Projectile, ECR_Overlap);
	HitSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitSphere->SetGenerateOverlapEvents(true);
	HitSphere->SetCanEverAffectNavigation(false);
	Health = CreateDefaultSubobject<ULAHealthComponent>(TEXT("Health"));
	RootLeft = CreateDefaultSubobject<USceneComponent>(TEXT("RootLeft"));
	RootLeft->SetupAttachment(Body);
	RootLeft->SetRelativeLocation(FVector(2.f, 0.f, 3.f));
	RootRight = CreateDefaultSubobject<USceneComponent>(TEXT("RootRight"));
	RootRight->SetupAttachment(Body);
	RootRight->SetRelativeLocation(FVector(2.f, 0.f, 3.f));
	RootRight->SetRelativeScale3D(FVector(1.f, -1.f, 1.f));
	WingLeft = MakePart(TEXT("WingLeft"), RootLeft);
	WingRight = MakePart(TEXT("WingRight"), RootRight);
	WingLeft->SetRelativeLocation(FVector(0.f, 4.f, 0.f));
	WingRight->SetRelativeLocation(FVector(0.f, 4.f, 0.f));
	TipLeft = MakePart(TEXT("TipLeft"), WingLeft);
	TipRight = MakePart(TEXT("TipRight"), WingRight);
	TipLeft->SetRelativeLocation(FVector(-0.4f, 22.f, 0.f));
	TipRight->SetRelativeLocation(FVector(-0.4f, 22.f, 0.f));
}

ALACarrierBird* ALACarrierBird::Deliver(UWorld* World, ALADuckBase* Cargo, ALAEnemyLane* Lane)
{
	if (!World || !Cargo || !Lane || Lane->GetNumPoints() < 2)
	{
		return nullptr;
	}
	// Absetzpunkt: ein Stück vor dem Angriffspunkt am Tor, aber mindestens im hinteren Drittel des Wegs
	const float Gate = Lane->GetGateDistance() > 0.f ? Lane->GetGateAttackDistance() : Lane->GetLength();
	const float Drop = FMath::Clamp(Gate - 700.f, Lane->GetLength() * 0.35f, Lane->GetLength());
	const FVector Start = Lane->GetPointLocation(0);
	const FVector End = Lane->GetLocationAtDistance(Drop);
	ALACarrierBird* Bird = World->SpawnActor<ALACarrierBird>(ALACarrierBird::StaticClass(), FTransform(FRotator::ZeroRotator, Start + FVector(0.0, 0.0, FlightHeight)));
	if (!Bird)
	{
		return nullptr;
	}
	Bird->Cargo = Cargo;
	Bird->Lane = Lane;
	Bird->From = Start + FVector(0.0, 0.0, FlightHeight);
	Bird->To = End + FVector(0.0, 0.0, FlightHeight);
	Bird->DropDistance = Drop;
	Bird->Length = FMath::Max((Bird->To - Bird->From).Size(), 1.f);
	UE_LOG(LogTemp, Display, TEXT("Traegervogel: %s fliegt zu Weg-Distanz %.0f"), *GetNameSafe(Cargo), Drop);
	Cargo->SetCarried(true);
	Cargo->AttachToActor(Bird, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Cargo->SetActorRelativeLocation(FVector(0.0, 0.0, -200.0));
	return Bird;
}

void ALACarrierBird::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		Health->SetMaxHealth(BirdHealth, true);
		Health->OnDied.AddDynamic(this, &ALACarrierBird::HandleDied);
	}
}

void ALACarrierBird::ReleaseCargo(bool bFall)
{
	ALADuckBase* Duck = Cargo.Get();
	Cargo.Reset();
	if (!Duck || !Duck->IsAlive())
	{
		return;
	}
	Duck->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	if (const ALAEnemyLane* LaneActor = Lane.Get())
	{
		// Fortschritt auf dem Weg dort, wo er jetzt über dem Boden hängt
		const USplineComponent* Spline = LaneActor->GetSpline();
		const float Key = Spline->FindInputKeyClosestToWorldLocation(Duck->GetActorLocation());
		Duck->SetLaneProgress(Spline->GetDistanceAlongSplineAtSplineInputKey(Key));
	}
	Duck->SetCarried(false);
	{
		// Entwicklung: eine Sekunde nach dem Loslassen steht im Log, ob der Kobold wirklich fällt
		const TWeakObjectPtr<ALADuckBase> Weak(Duck);
		FTimerHandle Handle;
		GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Weak]()
		{
			if (const ALADuckBase* Dropped = Weak.Get())
			{
				UE_LOG(LogTemp, Display, TEXT("Traegervogel-Probe: %s 1 s nach dem Loslassen bei Z=%.0f | %s"), *Dropped->GetName(), Dropped->GetActorLocation().Z, *Dropped->DebugState());
			}
		}), 1.f, false);
	}
	if (bFall && Duck->GetHealthComponent())
	{
		Duck->GetHealthComponent()->ApplyDamage(Duck->GetHealthComponent()->GetMaxHealth() * 0.2f, this, nullptr);   // Sturz
	}
}

void ALACarrierBird::HandleDied(ULAHealthComponent* HealthComp, AController* Killer)
{
	if (bDying)
	{
		return;
	}
	bDying = true;
	UE_LOG(LogTemp, Display, TEXT("Traegervogel: abgeschossen, Kobold %s faellt"), *GetNameSafe(Cargo.Get()));
	LeaveTime = Age + 2.5f;
	bDropped = true;
	HitSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ReleaseCargo(true);
}

void ALACarrierBird::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (!Body->GetStaticMesh())
	{
		Body->SetStaticMesh(LoadBirdMesh(TEXT("SM_LABirdBody")));
		WingLeft->SetStaticMesh(LoadBirdMesh(TEXT("SM_LABirdWing")));
		WingRight->SetStaticMesh(LoadBirdMesh(TEXT("SM_LABirdWing")));
		TipLeft->SetStaticMesh(LoadBirdMesh(TEXT("SM_LABirdWingTip")));
		TipRight->SetStaticMesh(LoadBirdMesh(TEXT("SM_LABirdWingTip")));
	}
	// Flügelschlag (schwer, weil er etwas trägt)
	const float Beat = Age * 6.f;
	const float Arm = 10.f + 38.f * FMath::Sin(Beat);
	const float Hand = Arm * 0.4f + 30.f * FMath::Sin(Beat - 1.0f);
	WingLeft->SetRelativeRotation(FRotator(0.f, 0.f, Arm));
	WingRight->SetRelativeRotation(FRotator(0.f, 0.f, Arm));
	TipLeft->SetRelativeRotation(FRotator(0.f, 0.f, Hand));
	TipRight->SetRelativeRotation(FRotator(0.f, 0.f, Hand));

	if (!HasAuthority())
	{
		return;
	}
	if (bDying)
	{
		// Abgeschossen: der Vogel trudelt zu Boden und verschwindet
		FallSpeed += 1400.f * DeltaSeconds;
		AddActorWorldOffset(FVector(0.f, 0.f, -FallSpeed * DeltaSeconds));
		AddActorLocalRotation(FRotator(0.f, 240.f * DeltaSeconds, 160.f * DeltaSeconds));
		if (Age >= LeaveTime)
		{
			Destroy();
		}
		return;
	}
	Flown += FlightSpeed * DeltaSeconds;
	const FVector Direction = (To - From).GetSafeNormal();
	AirVelocity = Direction * FlightSpeed;
	const float Alpha = Flown / Length;
	if (!bDropped)
	{
		FVector Position = FMath::Lerp(From, To, FMath::Min(Alpha, 1.f));
		Position.Z += 50.f * FMath::Sin(Age * 2.1f);
		SetActorLocationAndRotation(Position, Direction.Rotation());
		if (Alpha >= 1.f)
		{
			bDropped = true;
			LeaveTime = Age + 6.f;
			// Der Vogel lässt den Kobold in der Luft los: er fällt aus Flughöhe (Fall-Animation) und landet vor dem Tor, ohne Sturzschaden
			UE_LOG(LogTemp, Display, TEXT("Traegervogel: laesst %s fallen"), *GetNameSafe(Cargo.Get()));
			ReleaseCargo(false);
		}
	}
	else
	{
		// Nach dem Absetzen steigt der Vogel weiter und verschwindet
		AddActorWorldOffset(Direction * FlightSpeed * DeltaSeconds + FVector(0.0, 0.0, 120.0 * DeltaSeconds));
		if (Age >= LeaveTime)
		{
			Destroy();
		}
	}
}
