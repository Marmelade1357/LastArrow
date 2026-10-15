#include "Castle/LAGoldPile.h"
#include "LastArrow.h"
#include "Castle/LATreasureVault.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ALAGoldPile::ALAGoldPile()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);   // wenige Actors, einfache Lösung (Architektur 6.3)

	// Platzhalter: gelbe Kugel, im Blueprint durch einen echten Goldhaufen ersetzen
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetRelativeScale3D(FVector(0.4f));
	RootComponent = Mesh;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		Mesh->SetStaticMesh(SphereMesh.Object);
	}
}

void ALAGoldPile::InitPile(int32 InAmount, ALATreasureVault* InVault)
{
	if (HasAuthority())
	{
		Amount = InAmount;
		Vault = InVault;
	}
}

void ALAGoldPile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}
	if (!Vault)
	{
		Destroy();
		return;
	}

	Age += DeltaSeconds;
	if (Age < LaunchDelay)
	{
		return;
	}

	const FVector Target = Vault->GetActorLocation() + FVector(0.f, 0.f, 100.f);
	const FVector NewLocation = FMath::VInterpConstantTo(GetActorLocation(), Target, DeltaSeconds, FlySpeed);
	SetActorLocation(NewLocation);
	if (FVector::Dist(NewLocation, Target) <= ArriveDistance)
	{
		Vault->AddGold(Amount);   // leere Kammer ignoriert das: Der Run ist dann vorbei
		UE_LOG(LogLastArrow, Log, TEXT("%d Gold zurück in der Schatzkammer"), Amount);
		BP_OnArrived();
		Destroy();
	}
}
