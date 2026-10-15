#include "Weapons/LAArrowProjectile.h"
#include "World/LAShieldDome.h"
#include "Core/LASfx.h"
#include "Weapons/LABallisticsMath.h"
#include "Weapons/LABowFeelMath.h"
#include "Weapons/LABowTypes.h"
#include "Weapons/LAImpactFx.h"
#include "Weapons/LAProjectilePool.h"
#include "Weapons/LABowComponent.h"
#include "Castle/LADefenseStructure.h"
#include "Combat/LACombatTarget.h"
#include "Combat/LACombatLibrary.h"
#include "Combat/LAHealthComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyRegistry.h"
#include "Arrows/LAArrowEffectMath.h"
#include "EngineUtils.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ALAArrowProjectile::ALAArrowProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // nur zum Nachwippen und Ausblenden eines steckenden Pfeils
	bReplicates = false;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(5.f);
	Collision->SetCollisionProfileName(TEXT("DD_Arrow"));
	Collision->SetGenerateOverlapEvents(true);
	Collision->SetCanEverAffectNavigation(false);   // fliegende und steckende Pfeile dürfen das NavMesh nie neu berechnen lassen
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Collision;

	// Platzhalter-Optik, im Blueprint durch ein echtes Pfeil-Mesh ersetzen
	ArrowMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArrowMesh"));
	ArrowMesh->SetupAttachment(Collision);
	ArrowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ArrowMesh->SetCastShadow(false);
	ArrowMesh->SetCanEverAffectNavigation(false);
	ArrowMesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	ArrowMesh->SetRelativeLocation(FVector(-30.f, 0.f, 0.f));
	ArrowMesh->SetRelativeScale3D(FVector(0.02f, 0.02f, 0.6f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		ArrowMesh->SetStaticMesh(CylinderMesh.Object);
	}

	// Leuchtspur: ein spitz zulaufender Kegel hinter dem Pfeil, nur sichtbar, wenn die Assets (LABuildBowFx) da sind
	TrailMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TrailMesh"));
	TrailMesh->SetupAttachment(Collision);
	TrailMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TrailMesh->SetCastShadow(false);
	TrailMesh->SetCanEverAffectNavigation(false);
	TrailMesh->SetRelativeLocation(FVector(-70.f, 0.f, 0.f));
	TrailMesh->SetVisibility(false);

	ArrowMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Bow/SM_LAArrowNocked.SM_LAArrowNocked")));
	TrailMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Bow/SM_LAArrowTrail.SM_LAArrowTrail")));

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->bRotationFollowsVelocity = true;
	Movement->bShouldBounce = false;
	Movement->bAutoActivate = false;
	Movement->InitialSpeed = 0.f;
	Movement->MaxSpeed = 0.f;   // unbegrenzt
}

void ALAArrowProjectile::BeginPlay()
{
	Super::BeginPlay();
	// Echtes Pfeil-Modell (Schwanz im Ursprung, Spitze bei +X 70); fehlt es, bleibt der Platzhalter-Zylinder
	ArrowShape = ArrowMeshAsset.LoadSynchronous();
	SphereShape = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (UStaticMesh* Mesh = ArrowShape.Get())
	{
		ArrowMesh->SetStaticMesh(Mesh);
		ArrowMesh->SetRelativeRotation(FRotator::ZeroRotator);
		ArrowMesh->SetRelativeLocation(FVector(-70.f, 0.f, 0.f));
		ArrowMesh->SetRelativeScale3D(FVector::OneVector);
	}
	if (UStaticMesh* Trail = TrailMeshAsset.LoadSynchronous())
	{
		TrailMesh->SetStaticMesh(Trail);
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LastArrow/Art/Bow/M_LAArrowTrail.M_LAArrowTrail"), nullptr, LOAD_Quiet | LOAD_NoWarn))
		{
			TrailMaterial = UMaterialInstanceDynamic::Create(Base, this);
			TrailMesh->SetMaterial(0, TrailMaterial);
			BulletMaterial = UMaterialInstanceDynamic::Create(Base, this);   // leuchtende Kugel: der Schweif-Stoff, dicht und golden
			BulletMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.82f, 0.3f));
			BulletMaterial->SetScalarParameterValue(TEXT("Opacity"), 1.f);
		}
	}
	if (UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"), nullptr, LOAD_Quiet | LOAD_NoWarn))
	{
		CannonballMaterial = UMaterialInstanceDynamic::Create(Plain, this);
		CannonballMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.03f, 0.03f, 0.04f));
	}
	Collision->OnComponentBeginOverlap.AddDynamic(this, &ALAArrowProjectile::HandleOverlap);
	Movement->OnProjectileStop.AddDynamic(this, &ALAArrowProjectile::HandleStop);
}

void ALAArrowProjectile::ApplyLook()
{
	ArrowMesh->SetRelativeRotation(FRotator::ZeroRotator);
	switch (Payload.ProjectileKind)
	{
	case 1:   // Kugel: kleiner, leuchtender Strich
		if (SphereShape)
		{
			ArrowMesh->SetStaticMesh(SphereShape);
			ArrowMesh->SetRelativeLocation(FVector::ZeroVector);
			ArrowMesh->SetRelativeScale3D(FVector(0.32f, 0.035f, 0.035f));
			ArrowMesh->SetMaterial(0, BulletMaterial);
		}
		break;
	case 3:   // Musketenkugel: kleine dunkle Bleikugel
		if (SphereShape)
		{
			ArrowMesh->SetStaticMesh(SphereShape);
			ArrowMesh->SetRelativeLocation(FVector::ZeroVector);
			ArrowMesh->SetRelativeScale3D(FVector(0.11f));
			ArrowMesh->SetMaterial(0, CannonballMaterial);
		}
		break;
	case 2:   // Kanonenkugel: dunkle Eisenkugel
		if (SphereShape)
		{
			ArrowMesh->SetStaticMesh(SphereShape);
			ArrowMesh->SetRelativeLocation(FVector::ZeroVector);
			ArrowMesh->SetRelativeScale3D(FVector(0.32f));
			ArrowMesh->SetMaterial(0, CannonballMaterial);
		}
		break;
	default:
		if (ArrowShape)
		{
			ArrowMesh->SetStaticMesh(ArrowShape);
			ArrowMesh->SetRelativeLocation(FVector(-70.f, 0.f, 0.f));
		}
		ArrowMesh->SetRelativeScale3D(FVector::OneVector);
		ArrowMesh->SetMaterial(0, nullptr);
		break;
	}
}

void ALAArrowProjectile::FinishWithoutSticking()
{
	bInFlight = false;
	GetWorldTimerManager().ClearTimer(RangeTimer);
	Movement->StopMovementImmediately();
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TrailMesh->SetVisibility(false);
	ReturnToPool();
}

void ALAArrowProjectile::SetupTrail(float Speed)
{
	if (!TrailMaterial || !TrailMesh->GetStaticMesh())
	{
		return;
	}
	const FLABowStats Defaults;
	const float Charge01 = FMath::Clamp((Speed - Defaults.MinSpeed) / FMath::Max(Defaults.MaxSpeed - Defaults.MinSpeed, 1.f), 0.f, 1.f);
	const LABowFeel::FKindEffect Effect = LABowFeel::EffectOf(LABowFeel::EArrowKind(Payload.ArrowKind));
	// Schnellschuss: kurzer, blasser Schweif; voller Zug: langer, heller; Spezialpfeile leuchten in ihrer Farbe
	const float Length = FMath::Lerp(0.35f, 1.f, Charge01);
	TrailMesh->SetRelativeScale3D(FVector(Length, 1.f + Charge01 * 0.6f, 1.f + Charge01 * 0.6f));
	TrailMaterial->SetVectorParameterValue(TEXT("Color"), Payload.bHasDefinition ? Payload.Color : Effect.Color);
	TrailMaterial->SetScalarParameterValue(TEXT("Opacity"), FMath::Lerp(0.22f, 0.7f, Charge01));
	if (Payload.ProjectileKind == 1)
	{
		TrailMesh->SetRelativeScale3D(FVector(0.6f, 0.45f, 0.45f));
		TrailMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.7f, 0.25f));
		TrailMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.45f);
	}
	else if (Payload.ProjectileKind == 3)
	{
		TrailMesh->SetRelativeScale3D(FVector(0.7f, 0.35f, 0.35f));
		TrailMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.7f, 0.7f, 0.72f));
		TrailMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.35f);
	}
	else if (Payload.ProjectileKind == 2)
	{
		TrailMesh->SetRelativeScale3D(FVector(0.55f, 1.6f, 1.6f));
		TrailMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 0.35f, 0.38f));
		TrailMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.3f);
	}
	TrailMesh->SetVisibility(true);
}

void ALAArrowProjectile::Launch(const FVector& Origin, const FVector& Direction, float Speed,
                                const FLAArrowPayload& InPayload, bool bInCosmetic)
{
	Payload = InPayload;
	bCosmetic = bInCosmetic;
	bInPool = false;
	bInFlight = true;
	bStuck = false;
	HitActors.Reset();
	SetActorTickEnabled(false);
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	ApplyLook();

	// Den Schützen nie treffen
	Collision->ClearMoveIgnoreActors();
	if (AActor* Shooter = GetOwner())
	{
		Collision->IgnoreActorWhenMoving(Shooter, true);
	}

	SetActorLocationAndRotation(Origin, Direction.Rotation(), false, nullptr, ETeleportType::ResetPhysics);
	SetActorHiddenInGame(false);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

	// Nach StopSimulating() muss die UpdatedComponent neu gesetzt werden (Pool-Wiederverwendung)
	Movement->SetUpdatedComponent(Collision);
	Movement->ProjectileGravityScale = Payload.GravityScale;
	Movement->Velocity = Direction * Speed;
	Movement->Activate(true);

	LaunchLocation = Origin;
	SetupTrail(Speed);
	GetWorldTimerManager().SetTimer(LifetimeTimer, this, &ALAArrowProjectile::ReturnToPool, MaxFlightTime);
	GetWorldTimerManager().SetTimer(RangeTimer, this, &ALAArrowProjectile::CheckRange, 0.05f, true);
	ULASfxSubsystem::PlayAt(this, ELASfx::Whoosh, Origin + Direction * 150.f, 0.5f + 0.4f * FMath::Clamp(Speed / 6500.f, 0.f, 1.f), FMath::RandRange(0.92f, 1.08f));
	BP_OnLaunched(bCosmetic);
}

void ALAArrowProjectile::PlayImpact(const FVector& Location, const FVector& Normal, bool bEnemy, bool bWeakSpot)
{
	using LABowFeel::EArrowKind;
	const EArrowKind Kind = EArrowKind(Payload.ArrowKind);
	const LABowFeel::FKindEffect Effect = LABowFeel::EffectOf(Kind);
	LAFx::EKind FxKind = bEnemy ? LAFx::EKind::Spark : LAFx::EKind::Dust;
	ELASfx Sound = bEnemy ? ELASfx::HitFlesh : ELASfx::StickGround;
	float Volume = 0.9f;
	switch (Kind)
	{
	case EArrowKind::Fire: FxKind = LAFx::EKind::Fire; Sound = ELASfx::FireIgnite; break;
	case EArrowKind::Ice: FxKind = LAFx::EKind::Ice; Sound = ELASfx::IceHit; break;
	case EArrowKind::Explosive: FxKind = LAFx::EKind::Explosion; Sound = ELASfx::Explode; Volume = 1.f; break;
	default: break;
	}
	FLinearColor Tint = Kind == EArrowKind::Normal && bEnemy ? FLinearColor(1.f, 0.95f, 0.8f) : Effect.Color;
	if (Payload.bHasDefinition)
	{
		Tint = Payload.Color;
		if (bEnemy)
		{
			FxKind = LAFx::EKind(FMath::Min<uint8>(Payload.FxKind, uint8(LAFx::EKind::Count) - 1));
			switch (FxKind)
			{
			case LAFx::EKind::Fire: Sound = ELASfx::FireIgnite; break;
			case LAFx::EKind::Ice: Sound = ELASfx::IceHit; break;
			case LAFx::EKind::Explosion: Sound = ELASfx::Explode; Volume = 1.f; break;
			default: break;
			}
		}
	}
	ALAImpactFx::Spawn(GetWorld(), Location, Normal, FxKind, Tint);
	ULASfxSubsystem::PlayAt(this, Sound, Location, Volume, bWeakSpot ? 1.25f : FMath::RandRange(0.92f, 1.08f));
}

void ALAArrowProjectile::Explode(const FVector& Location)
{
	ExplodeWith(Location, Payload);
}

void ALAArrowProjectile::ExplodeWith(const FVector& Location, const FLAArrowPayload& P)
{
	if (P.ExplosionRadius <= 0.f || P.ExplosionDamage <= 0.f || bCosmetic)
	{
		return;
	}
	ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>();
	if (!Registry)
	{
		return;
	}
	TArray<FVector> KillLocations;
	const TArray<TObjectPtr<ALADuckBase>> Ducks = Registry->GetDucks();   // Kopie: Abschüsse tragen sich aus der Registry aus
	for (ALADuckBase* Duck : Ducks)
	{
		if (!IsValid(Duck) || !Duck->IsAlive() || !Duck->IsShootable())
		{
			continue;
		}
		const float Distance = FVector::Dist(Duck->GetActorLocation(), Location);
		const float Falloff = LABowFeel::ExplosionFalloff(Distance, P.ExplosionRadius);
		if (Falloff <= 0.f)
		{
			continue;
		}
		ULAHealthComponent* Health = Duck->GetHealthComponent();
		FLAHitInfo Info;
		Info.Damage = Health->ApplyDamage(P.ExplosionDamage * Falloff, this, P.InstigatorController.Get());
		Info.bKilled = !Health->IsAlive();
		Info.HitLocation = Duck->GetActorLocation() + FVector(0.0, 0.0, 90.0);
		if (Info.Damage > 0.f)
		{
			Duck->OnArrowHit(P, false, Info.HitLocation);
			if (P.ExplosionKnockback > 0.f && !Info.bKilled)
			{
				const FVector Away = (Duck->GetActorLocation() - Location).GetSafeNormal2D();
				Duck->Pull(Away * P.ExplosionKnockback * Falloff);
			}
			if (P.ExplosionBurnDps > 0.f && !Info.bKilled)
			{
				Duck->ApplyBurn(P.ExplosionBurnDps, 3.f, P.InstigatorController.Get());
			}
			if (Info.bKilled)
			{
				KillLocations.Add(Duck->GetActorLocation() + FVector(0.0, 0.0, 60.0));
			}
			if (ULABowComponent* Bow = P.SourceBow.Get())
			{
				Bow->NotifyHitConfirmed(Info);
			}
		}
	}

	// Legendär: Kettenreaktion
	if (P.bChainReaction && P.ChainReactionDepth < 3)
	{
		for (const FVector& Where : KillLocations)
		{
			FLAArrowPayload Next = P;
			Next.ChainReactionDepth = P.ChainReactionDepth + 1;
			Next.ExplosionDamage *= 0.6f;
			Next.ExplosionRadius *= 0.85f;
			ALAImpactFx::Spawn(GetWorld(), Where, FVector::UpVector, LAFx::EKind::Explosion, FLinearColor(1.f, 0.35f, 0.7f));
			ULASfxSubsystem::PlayAt(this, ELASfx::Explode, Where, 0.8f, 1.2f);
			ExplodeWith(Where, Next);
		}
	}
}

void ALAArrowProjectile::HandleOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*,
                                       int32, bool, const FHitResult&)
{
	if (!bInFlight || !Other || Other == GetOwner() || HitActors.Contains(Other))
	{
		return;
	}

	ILACombatTarget* Target = Cast<ILACombatTarget>(Other);
	if (!Target || !Target->IsAlive() || !Target->IsShootable())
	{
		return;
	}
	HitActors.Add(Other);

	// Kopftreffer: die große Kapsel überlappt zuerst, deshalb ein kurzer Trace entlang der Flugrichtung
	const FVector Dir = Movement->Velocity.GetSafeNormal();
	const FVector Loc = GetActorLocation();
	const bool bWeakSpot = Target->IsWeakSpotHit(Loc - Dir * 150.f, Loc + Dir * 150.f);

	if (!bCosmetic)
	{
		FLAArrowPayload Hit = Payload;
		Hit.Damage *= Payload.DirectDamageFactor;
		FLAHitInfo Info = ULACombatLibrary::ApplyArrowHit(this, Other, Hit, bWeakSpot, Dir);
		Info.HitLocation = Loc;
		if (ULABowComponent* Bow = Payload.SourceBow.Get())
		{
			Bow->NotifyHitConfirmed(Info);
		}
		if (Payload.HitKnockback > 0.f && !Info.bKilled)
		{
			if (ALADuckBase* Duck = Cast<ALADuckBase>(Other))
			{
				Duck->KnockBack(Dir, Payload.HitKnockback);
			}
		}
		Explode(Loc);
		DoChain(Other, Loc);
		DoMagnet(Loc);
		DoSplit(Loc, Dir, Other);
	}
	BP_OnEnemyHit(Other, bWeakSpot);
	PlayImpact(Loc, -Dir, /*bEnemy*/ true, bWeakSpot);

	if (ContinueAfterHit(Other, Loc))
	{
		return;   // durchgeschlagen oder abgeprallt: der Pfeil fliegt weiter
	}
	StickInto(Other, StuckInTargetLifetime);
}

bool ALAArrowProjectile::ContinueAfterHit(AActor* HitActor, const FVector& Location)
{
	if (Payload.PierceLeft > 0)
	{
		--Payload.PierceLeft;
		Payload.Damage *= Payload.PierceDamageFalloff;
		return true;
	}
	return !bCosmetic && Payload.RicochetsLeft > 0 && TryRicochet(Location);
}

bool ALAArrowProjectile::TryRicochet(const FVector& Location)
{
	ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>();
	if (!Registry)
	{
		return false;
	}
	TArray<FVector> Points;
	TArray<bool> Excluded;
	TArray<ALADuckBase*> Ducks;
	for (ALADuckBase* Duck : Registry->GetDucks())
	{
		if (!IsValid(Duck) || !Duck->IsAlive() || !Duck->IsShootable())
		{
			continue;
		}
		Ducks.Add(Duck);
		Points.Add(Duck->GetHeadWorldLocation());
		Excluded.Add(HitActors.Contains(Duck));
	}
	const int32 Index = LAArrowFx::NearestTarget(Location, Points, Excluded, Payload.RicochetRadius);
	if (!Ducks.IsValidIndex(Index))
	{
		return false;
	}
	--Payload.RicochetsLeft;
	Payload.Damage *= Payload.RicochetDamageFalloff;
	const FVector Dir = (Points[Index] - Location).GetSafeNormal();
	const float Speed = FMath::Max(Movement->Velocity.Size(), 3000.f);
	Movement->Velocity = Dir * Speed;
	LaunchLocation = Location;   // neue Reichweite ab dem Abpraller
	ALAImpactFx::Spawn(GetWorld(), Location, -Dir, LAFx::EKind::Spark, FLinearColor(1.f, 0.95f, 0.5f));
	ULASfxSubsystem::PlayAt(this, ELASfx::HitWood, Location, 0.6f, 1.6f);
	return true;
}

void ALAArrowProjectile::DoChain(AActor* First, const FVector& Location)
{
	if (Payload.ChainJumps <= 0 || Payload.ChainDamage <= 0.f)
	{
		return;
	}
	ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>();
	if (!Registry)
	{
		return;
	}
	TArray<ALADuckBase*> Ducks;
	TArray<FVector> Points;
	int32 StartIndex = INDEX_NONE;
	for (ALADuckBase* Duck : Registry->GetDucks())
	{
		if (!IsValid(Duck) || !Duck->IsAlive() || !Duck->IsShootable())
		{
			continue;
		}
		if (Duck == First)
		{
			StartIndex = Ducks.Num();
		}
		Ducks.Add(Duck);
		Points.Add(Duck->GetActorLocation() + FVector(0.0, 0.0, 90.0));
	}
	const TArray<int32> Order = LAArrowFx::ChainOrder(Points, StartIndex, Payload.ChainJumps, Payload.ChainRadius);
	FVector Previous = Location;
	int32 Step = 0;
	for (const int32 Index : Order)
	{
		ALADuckBase* Target = Ducks[Index];
		FLAHitInfo Info;
		ULAHealthComponent* Health = Target->GetHealthComponent();
		Info.Damage = Health->ApplyDamage(LAArrowFx::AfterSteps(Payload.ChainDamage, 0.9f, Step), this, Payload.InstigatorController.Get());
		Info.bKilled = !Health->IsAlive();
		Info.HitLocation = Points[Index];
		if (Info.Damage > 0.f)
		{
			Target->OnArrowHit(Payload, false, Points[Index]);
			if (ULABowComponent* Bow = Payload.SourceBow.Get())
			{
				Bow->NotifyHitConfirmed(Info);
			}
		}
		// Blitz als Funkenlinie zwischen den Zielen
		for (int32 i = 0; i <= 3; ++i)
		{
			ALAImpactFx::Spawn(GetWorld(), FMath::Lerp(Previous, Points[Index], float(i) / 3.f), FVector::UpVector, LAFx::EKind::Spark, FLinearColor(0.6f, 0.8f, 1.f));
		}
		if (Payload.StunChance > 0.f && FMath::FRand() < Payload.StunChance)
		{
			Target->ApplyStun(Payload.StunDuration);
		}
		Previous = Points[Index];
		++Step;
	}
}

void ALAArrowProjectile::DoMagnet(const FVector& Location)
{
	if (Payload.MagnetRadius <= 0.f)
	{
		return;
	}
	if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
	{
		for (ALADuckBase* Duck : Registry->GetDucks())
		{
			if (IsValid(Duck) && Duck->IsAlive())
			{
				Duck->Pull(LAArrowFx::PullVelocity(Duck->GetActorLocation(), Location, Payload.MagnetStrength, Payload.MagnetRadius));
			}
		}
	}
}

void ALAArrowProjectile::DoSplit(const FVector& Location, const FVector& Dir, AActor* HitActor)
{
	if (Payload.SplitCount <= 0 || Payload.SplitGenerations <= 0)
	{
		return;
	}
	ULAProjectilePool* Pool = GetWorld()->GetSubsystem<ULAProjectilePool>();
	if (!Pool)
	{
		return;
	}
	FLAArrowPayload Child = Payload;
	Child.Damage = Payload.Damage * Payload.SplitDamageFactor;
	Child.SplitGenerations = Payload.SplitGenerations - 1;
	Child.PierceLeft = 0;
	Child.RicochetsLeft = 0;
	Child.ChainJumps = 0;
	Child.ExplosionRadius = 0.f;
	Child.MagnetRadius = 0.f;
	Child.GravityScale = 0.6f;
	for (const FVector& ChildDir : LAArrowFx::SplitDirections(Dir, Payload.SplitCount, Payload.SplitConeDeg))
	{
		if (ALAArrowProjectile* Arrow = Pool->Acquire(GetClass(), GetOwner()))
		{
			Arrow->Launch(Location + ChildDir * 40.f, ChildDir, FMath::Max(Movement->Velocity.Size() * 0.6f, 2500.f), Child, false);
			Arrow->HitActors.Add(HitActor);
		}
	}
}

void ALAArrowProjectile::HandleStop(const FHitResult& Hit)
{
	// Schild des Feindes: der Pfeil prallt mit grünem Funken ab und geht sofort zurück in den Pool
	if (Cast<ALAShieldDome>(Hit.GetActor()))
	{
		bInFlight = false;
		GetWorldTimerManager().ClearTimer(RangeTimer);
		Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TrailMesh->SetVisibility(false);
		ALAShieldDome::Flash(GetWorld());
		ALAImpactFx::Spawn(GetWorld(), Hit.ImpactPoint, Hit.ImpactNormal, LAFx::EKind::Spark, FLinearColor(0.35f, 1.f, 0.55f));
		ULASfxSubsystem::PlayAt(this, ELASfx::IceHit, Hit.ImpactPoint, 0.8f, 1.4f);
		ReturnToPool();
		return;
	}
	// Wand, Boden, Mauer: Pfeil bleibt stecken und geht danach zurück in den Pool
	bInFlight = false;
	GetWorldTimerManager().ClearTimer(RangeTimer);
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TrailMesh->SetVisibility(false);
	if (!bCosmetic)
	{
		Explode(Hit.ImpactPoint);
	}
	PlayImpact(Hit.ImpactPoint, Hit.ImpactNormal, /*bEnemy*/ false, false);
	if (Cast<ALADefenseStructure>(Hit.GetActor()))
	{
		ULASfxSubsystem::PlayAt(this, ELASfx::HitWood, Hit.ImpactPoint, 0.9f, FMath::RandRange(0.92f, 1.08f));   // Tor: dumpfer Holzton
	}
	BP_OnStuck(Hit);
	if (Payload.ProjectileKind != 0)
	{
		ReturnToPool();
		return;
	}
	BeginStuck(StuckLifetime);
}

void ALAArrowProjectile::StickInto(AActor* Target, float Lifetime)
{
	if (Payload.ProjectileKind != 0)
	{
		FinishWithoutSticking();
		return;
	}
	bInFlight = false;
	GetWorldTimerManager().ClearTimer(RangeTimer);
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TrailMesh->SetVisibility(false);
	if (Target && Target->GetRootComponent())
	{
		AttachToComponent(Target->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
	}
	BeginStuck(Lifetime);
}

void ALAArrowProjectile::BeginStuck(float Lifetime)
{
	bStuck = true;
	StuckAge = 0.f;
	StuckDuration = Lifetime;
	SetActorTickEnabled(true);
	GetWorldTimerManager().SetTimer(LifetimeTimer, this, &ALAArrowProjectile::ReturnToPool, Lifetime);
}

void ALAArrowProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bStuck)
	{
		return;
	}
	StuckAge += DeltaSeconds;
	// Nachwippen kurz nach dem Einschlag, in der letzten Drittelsekunde schrumpft der Pfeil weg
	const float Wobble = FMath::Sin(StuckAge * 60.f) * 7.f * FMath::Exp(-StuckAge * 8.f);
	ArrowMesh->SetRelativeRotation(FRotator(Wobble, Wobble * 0.6f, 0.f));
	const float Remaining = StuckDuration - StuckAge;
	const float Fade = FMath::Clamp(Remaining / 0.35f, 0.f, 1.f);
	ArrowMesh->SetRelativeScale3D(FVector(Fade));
}

void ALAArrowProjectile::CheckRange()
{
	if (bInFlight && FVector::Dist(GetActorLocation(), LaunchLocation) > LABallistics::MaxRange * Payload.RangeMultiplier)
	{
		ReturnToPool();   // verliert die Kraft und verschwindet
	}
}

void ALAArrowProjectile::ReturnToPool()
{
	if (bInPool)
	{
		return;
	}
	bInFlight = false;
	bStuck = false;
	SetActorTickEnabled(false);
	GetWorldTimerManager().ClearTimer(LifetimeTimer);
	GetWorldTimerManager().ClearTimer(RangeTimer);
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TrailMesh->SetVisibility(false);
	SetActorHiddenInGame(true);

	if (ULAProjectilePool* Pool = GetWorld()->GetSubsystem<ULAProjectilePool>())
	{
		Pool->Release(this);
	}
	else
	{
		Destroy();
	}
}
