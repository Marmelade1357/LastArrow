#include "Weapons/LAImpactFx.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

ALAImpactFx::ALAImpactFx()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	SetLifeSpan(2.f);   // Sicherheitsnetz; Init setzt die echte Dauer
}

ALAImpactFx* ALAImpactFx::Spawn(UWorld* World, const FVector& Location, const FVector& Normal, LAFx::EKind Kind, const FLinearColor& Tint, float Scale)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	ALAImpactFx* Fx = World->SpawnActor<ALAImpactFx>(ALAImpactFx::StaticClass(), Location, FRotator::ZeroRotator, Params);
	if (Fx)
	{
		Fx->SetActorScale3D(FVector(Scale));   // kleine Effekte (Mündungsfeuer) skalieren den ganzen Effekt
		Fx->Init(Normal, Kind, Tint);
	}
	return Fx;
}

void ALAImpactFx::Init(const FVector& Normal, LAFx::EKind Kind, const FLinearColor& Tint)
{
	Style = LAFx::StyleOf(Kind, Tint);
	SetLifeSpan(Style.Lifetime + 0.1f);

	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Bow/SM_LAFxSphere.SM_LAFxSphere"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LastArrow/Art/Bow/M_LAFxBurst.M_LAFxBurst"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Sphere || !Base)
	{
		SetActorTickEnabled(false);   // Assets fehlen (vor LABuildBowFx): kein Effekt
		return;
	}
	Material = UMaterialInstanceDynamic::Create(Base, this);
	Material->SetVectorParameterValue(TEXT("Color"), Style.Color);

	auto MakeSphere = [&](const FName Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this, Name, RF_Transient);
		Component->SetCanEverAffectNavigation(false);
		Component->SetStaticMesh(Sphere);
		Component->SetMaterial(0, Material);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCastShadow(false);
		Component->SetupAttachment(GetRootComponent());
		Component->RegisterComponent();
		return Component;
	};
	Flash = MakeSphere(TEXT("Flash"));
	Flash->SetRelativeScale3D(FVector::ZeroVector);

	FRandomStream Random(FMath::RandHelper(100000));
	for (int32 Index = 0; Index < Style.Particles; ++Index)
	{
		FParticle Particle;
		Particle.Component = MakeSphere(*FString::Printf(TEXT("P%d"), Index));
		// Teilchen fliegen in einem Kegel um die Flächennormale heraus
		const FVector Direction = Random.VRandCone(Normal.GetSafeNormal(), FMath::DegreesToRadians(65.f));
		Particle.Velocity = Direction * Style.ParticleSpeed * Random.FRandRange(0.5f, 1.2f);
		Particle.Component->SetRelativeScale3D(FVector(Style.ParticleSize / 50.f));
		Particles.Add(Particle);
	}
}

void ALAImpactFx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Age01 = Style.Lifetime > 0.f ? Age / Style.Lifetime : 1.f;
	if (Age01 >= 1.f)
	{
		Destroy();
		return;
	}
	if (Material)
	{
		Material->SetScalarParameterValue(TEXT("Opacity"), LAFx::Fade(Age01));
	}
	if (Flash)
	{
		Flash->SetRelativeScale3D(FVector(Style.Radius / 50.f * LAFx::FlashScale(Age01)));
	}
	for (FParticle& Particle : Particles)
	{
		if (!Particle.Component)
		{
			continue;
		}
		Particle.Velocity.Z -= Style.Gravity * DeltaSeconds;
		Particle.Component->AddRelativeLocation(Particle.Velocity * DeltaSeconds);
		Particle.Component->SetRelativeScale3D(FVector(Style.ParticleSize / 50.f * (1.f - Age01 * 0.7f)));
	}
}
