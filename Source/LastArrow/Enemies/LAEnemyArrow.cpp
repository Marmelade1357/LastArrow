#include "Enemies/LAEnemyArrow.h"
#include "Castle/LADefenseStructure.h"
#include "Components/StaticMeshComponent.h"
#include "Core/LASfx.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Weapons/LAImpactFx.h"

ALAEnemyArrow::ALAEnemyArrow()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);
	SetLifeSpan(6.f);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	if (UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Bow/SM_LAArrowNocked.SM_LAArrowNocked"), nullptr, LOAD_Quiet | LOAD_NoWarn))
	{
		Mesh->SetStaticMesh(Shape);
	}

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->bRotationFollowsVelocity = true;
	Movement->ProjectileGravityScale = 1.f;
	Movement->InitialSpeed = 0.f;
	Movement->MaxSpeed = 0.f;
}

FVector ALAEnemyArrow::LaunchVelocity(const FVector& From, const FVector& To, float FlightTime, float Gravity)
{
	const float T = FMath::Max(FlightTime, 0.05f);
	return (To - From) / T + FVector(0.f, 0.f, 0.5f * Gravity * T);
}

float ALAEnemyArrow::FlightTimeFor(float Distance)
{
	return FMath::Clamp(Distance / 1500.f, 0.45f, 1.8f);
}

ALAEnemyArrow* ALAEnemyArrow::Fire(UWorld* World, const FVector& From, ALADefenseStructure* Structure, float InDamage, AActor* InShooter)
{
	if (!World || !Structure)
	{
		return nullptr;
	}
	// Ziel: Vorderseite des Tors, leicht gestreut
	const FVector Toward = (From - Structure->GetActorLocation()).GetSafeNormal2D();
	const FVector Aim = Structure->GetActorLocation() + Toward * 60.f + FVector(0.f, FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(40.f, 220.f));
	const float Flight = FlightTimeFor(FVector::Dist(From, Aim));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Velocity = LaunchVelocity(From, Aim, Flight);
	ALAEnemyArrow* Arrow = World->SpawnActor<ALAEnemyArrow>(From, Velocity.Rotation(), Params);
	if (!Arrow)
	{
		return nullptr;
	}
	UE_LOG(LogTemp, Display, TEXT("BALANCE Bogenkobold schiesst (Schaden %.1f, Flugzeit %.2f s)"), InDamage, Flight);
	Arrow->Target = Structure;
	Arrow->Shooter = InShooter;
	Arrow->Damage = InDamage;
	Arrow->FlightLeft = Flight;
	Arrow->Movement->Velocity = Velocity;
	Arrow->Movement->UpdateComponentVelocity();
	ULASfxSubsystem::PlayAt(World, ELASfx::Whoosh, From, 0.6f, 0.9f);
	return Arrow;
}

void ALAEnemyArrow::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}
	FlightLeft -= DeltaSeconds;
	if (FlightLeft > 0.f)
	{
		return;
	}
	if (ALADefenseStructure* Structure = Target.Get())
	{
		if (!Structure->IsDestroyed())
		{
			Structure->DamageStructure(Damage, Shooter.Get());
		}
	}
	ALAImpactFx::Spawn(GetWorld(), GetActorLocation(), FVector::UpVector, LAFx::EKind::Dust, FLinearColor(0.7f, 0.55f, 0.35f));
	ULASfxSubsystem::PlayAt(this, ELASfx::HitWood, GetActorLocation(), 0.6f, 1.1f);
	Destroy();
}
