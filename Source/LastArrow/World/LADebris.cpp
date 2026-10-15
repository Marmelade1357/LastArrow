#include "World/LADebris.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

ALADebris::ALADebris()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetMobility(EComponentMobility::Movable);   // sonst bewegt sich das Teil nicht
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCastShadow(false);
	Body->SetCanEverAffectNavigation(false);
	RootComponent = Body;
}

ALADebris* ALADebris::Spawn(UWorld* World, UStaticMesh* Mesh, UMaterialInterface* Material, const FTransform& Where, const FVector& Velocity,
	const FVector& SpinDegPerSecond, float Lifetime, ELASfx BounceSound, float BounceVolume, float BouncePitch, const FVector& ShapeScale)
{
	if (!World || !Mesh)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALADebris* Piece = World->SpawnActor<ALADebris>(ALADebris::StaticClass(), Where, Params);
	if (!Piece)
	{
		return nullptr;
	}
	Piece->Body->SetStaticMesh(Mesh);
	if (Material)
	{
		Piece->Body->SetMaterial(0, Material);
	}
	Piece->StartScale = Where.GetScale3D() * ShapeScale;   // der Körper ist die Wurzel: sein Maß ist zugleich das des Teils
	Piece->SetActorScale3D(Piece->StartScale);
	Piece->Velocity = Velocity;
	Piece->Spin = SpinDegPerSecond;
	Piece->Life = Lifetime;
	Piece->Sound = BounceSound;
	Piece->SoundVolume = BounceVolume;
	Piece->SoundPitch = BouncePitch;
	return Piece;
}

void ALADebris::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= Life)
	{
		Destroy();
		return;
	}
	// Am Ende schrumpft das Teil weg
	const float ShrinkStart = Life - 0.4f;
	if (Age > ShrinkStart)
	{
		SetActorScale3D(StartScale * FMath::Clamp((Life - Age) / 0.4f, 0.f, 1.f));
	}
	if (bResting)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 1.f / 30.f);
	Velocity.Z -= 980.f * Dt;
	const FVector From = GetActorLocation();
	const FVector To = From + Velocity * Dt;
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(LADebris), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_WorldStatic, Query))
	{
		// Vom Boden abspringen: schwächer und langsamer, nach ein paar Sprüngen liegen bleiben
		SetActorLocation(Hit.ImpactPoint + Hit.ImpactNormal * 0.5f);
		Velocity = FMath::GetReflectionVector(Velocity, Hit.ImpactNormal) * 0.35f;
		Spin *= 0.5f;
		++Bounces;
		if (Sound != ELASfx::Count && Bounces <= 2)
		{
			ULASfxSubsystem::PlayAt(this, Sound, Hit.ImpactPoint, SoundVolume, SoundPitch * FMath::RandRange(0.9f, 1.1f));
		}
		if (Velocity.SizeSquared() < 40.f * 40.f || Bounces >= 3)
		{
			bResting = true;
			Velocity = FVector::ZeroVector;
		}
	}
	else
	{
		SetActorLocation(To);
	}
	AddActorLocalRotation(FRotator(Spin.Y, Spin.Z, Spin.X) * Dt);
}
