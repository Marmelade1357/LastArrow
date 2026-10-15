#include "Castle/LATreasureVault.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "LastArrow.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/LAGoldBarMath.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ALATreasureVault::ALATreasureVault()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.03f;
	bReplicates = true;
	bAlwaysRelevant = true;   // HUD braucht den Goldstand überall

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// Platzhalter: ein goldener Würfel, im Blueprint durch die echte Schatzkammer ersetzen
	GoldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GoldMesh"));
	GoldMesh->SetupAttachment(Root);
	GoldMesh->SetRelativeScale3D(FVector(1.5f, 1.5f, 0.75f));
	GoldMesh->SetRelativeLocation(FVector(0.f, 0.f, 37.5f));
	// Reine Optik: Enten laufen in die LootZone und Pfeile sollen nicht am Würfel abprallen
	GoldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GoldMesh->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		GoldMesh->SetStaticMesh(CubeMesh.Object);
	}

	VaultMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Castle/SM_LAVault.SM_LAVault")));

	LootZone = CreateDefaultSubobject<UBoxComponent>(TEXT("LootZone"));
	LootZone->SetupAttachment(Root);
	LootZone->SetBoxExtent(FVector(250.f, 250.f, 150.f));
	LootZone->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	LootZone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	LootZone->SetCollisionResponseToChannel(ECC_LA_Player, ECR_Overlap);   // der benutzerdefinierte Spieler-Kanal ist im Profil sonst "Block" und hielt die Figur 2,5 m vor der Truhe an

	// Herz des Schlosses: leuchtende Kugel über der Truhe
	HeartMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeartMesh"));
	HeartMesh->SetupAttachment(Root);
	HeartMesh->SetRelativeLocation(FVector(0.f, 0.f, 210.f));
	HeartMesh->SetRelativeScale3D(FVector(0.5f));
	HeartMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeartMesh->SetCanEverAffectNavigation(false);
	HeartMesh->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		HeartMesh->SetStaticMesh(SphereMesh.Object);
	}
	HeartLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeartLight"));
	HeartLight->SetupAttachment(Root);
	HeartLight->SetRelativeLocation(FVector(0.f, 0.f, 210.f));
	HeartLight->SetLightColor(FLinearColor(1.f, 0.15f, 0.2f));
	HeartLight->SetAttenuationRadius(700.f);
	HeartLight->SetCastShadows(false);
	HeartLight->SetIntensity(4000.f);
}

void ALATreasureVault::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Der Herzschlag wird schneller und dunkler, je weniger Leben das Herz hat; ein zerstörtes Herz erlischt
	const float Ratio = FMath::Clamp(GetHeartPercent(), 0.f, 1.f);
	const bool bAlive = Heart > 0.f || MaxHeart <= 0.f;
	HeartTime += DeltaSeconds * (1.6f + 4.f * (1.f - Ratio));
	const float Phase = FMath::Frac(HeartTime);
	// Doppelschlag: zwei kurze Impulse pro Periode
	const float Beat = bAlive ? FMath::Max(FMath::Pow(FMath::Max(0.f, FMath::Sin(Phase * PI * 2.f)), 6.f), 0.6f * FMath::Pow(FMath::Max(0.f, FMath::Sin((Phase - 0.25f) * PI * 2.f)), 6.f)) : 0.f;
	// Das Herz pocht: bei jedem Schlag zieht es sich zusammen und weitet sich, dazu wiegt es sich langsam
	HeartMesh->SetRelativeScale3D(FVector(bAlive ? 1.3f + 0.28f * Beat : 0.6f));
	HeartMesh->SetRelativeLocation(FVector(0.f, 0.f, 260.f + 8.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 1.3f)));
	// Flaches Herz, das sich immer dem Spieler zuwendet (Plakat): von jedem Winkel von vorn zu sehen, nie als Scheibe von der Seite
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			const FVector ToCamera = PC->PlayerCameraManager->GetCameraLocation() - HeartMesh->GetComponentLocation();
			if (!ToCamera.IsNearlyZero())
			{
				HeartMesh->SetWorldRotation(ToCamera.Rotation());
			}
		}
	}
	if (!HeartMaterial)
	{
		if (UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Castle/SM_LAHeart.SM_LAHeart"), nullptr, LOAD_Quiet | LOAD_NoWarn))
		{
			HeartMesh->SetStaticMesh(Shape);
		}
		if (UMaterialInterface* Base = HeartMesh->GetMaterial(0))
		{
			HeartMaterial = UMaterialInstanceDynamic::Create(Base, this);
			HeartMesh->SetMaterial(0, HeartMaterial);
		}
	}
	const FLinearColor Color = bAlive ? LAGoldBar::HeartColor(Ratio) : FLinearColor(0.1f, 0.1f, 0.1f);
	if (HeartMaterial)
	{
		HeartMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.5f, 0.006f, 0.025f) * (bAlive ? 0.6f + 0.4f * Ratio : 0.1f));   // tiefes Muskelrot statt Rosa
		HeartMaterial->SetVectorParameterValue(TEXT("Glow"), FLinearColor(0.9f, 0.03f, 0.06f) * (bAlive ? 0.05f + 0.7f * Beat : 0.f));   // pocht heller beim Schlag
	}
	HeartLight->SetLightColor(bAlive ? FLinearColor(1.f, 0.1f, 0.14f) : Color);   // immer rotes Licht, die Farbe der Leiste gilt nur dem HUD
	HeartLight->SetIntensity(bAlive ? 1500.f + 4000.f * Beat : 0.f);
}

void ALATreasureVault::BeginPlay()
{
	Super::BeginPlay();
	// Das Tripo-Modell (Art/Tripo/Chest) hat Vorrang; ohne es bleibt die selbstgebaute Truhe
	UStaticMesh* VaultMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Chest/Chest.Chest"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	const bool bTripoChest = VaultMesh != nullptr;
	if (!VaultMesh)
	{
		VaultMesh = VaultMeshAsset.LoadSynchronous();
	}
	if (VaultMesh)
	{
		GoldMesh->SetStaticMesh(VaultMesh);
		GoldMesh->SetRelativeLocation(FVector::ZeroVector);
		GoldMesh->SetRelativeScale3D(FVector::OneVector);
	}
	if (bTripoChest)
	{
		// Enge Kollision: die Spielfigur stößt genau an der Kiste an (Box etwas kleiner als das Modell, nur gegen Figuren)
		const FBox Bounds = VaultMesh->GetBoundingBox();
		UBoxComponent* Block = NewObject<UBoxComponent>(this, TEXT("ChestBlock"));
		Block->SetupAttachment(Root);
		Block->SetBoxExtent(FVector(Bounds.GetExtent().X + 40.f, Bounds.GetExtent().Y + 40.f, Bounds.GetExtent().Z));   // Kobolde bleiben davor stehen und greifen von dort an
		Block->SetRelativeLocation(FVector(0.f, 0.f, Bounds.GetExtent().Z));
		Block->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Block->SetCollisionObjectType(ECC_WorldStatic);
		Block->SetCollisionResponseToAllChannels(ECR_Ignore);
		Block->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Block->SetCanEverAffectNavigation(false);
		Block->RegisterComponent();
		// Die Spielfigur darf bis an das Modell selbst heran: eigener, enger Kasten nur gegen den Spieler-Kanal
		UBoxComponent* PlayerBlock = NewObject<UBoxComponent>(this, TEXT("ChestPlayerBlock"));
		PlayerBlock->SetupAttachment(Root);
		PlayerBlock->SetBoxExtent(FVector(Bounds.GetExtent().X * 0.95f, Bounds.GetExtent().Y * 0.95f, Bounds.GetExtent().Z));
		PlayerBlock->SetRelativeLocation(FVector(0.f, 0.f, Bounds.GetExtent().Z));
		PlayerBlock->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		PlayerBlock->SetCollisionObjectType(ECC_WorldStatic);
		PlayerBlock->SetCollisionResponseToAllChannels(ECR_Ignore);
		PlayerBlock->SetCollisionResponseToChannel(ECC_LA_Player, ECR_Block);
		PlayerBlock->SetCanEverAffectNavigation(false);
		PlayerBlock->RegisterComponent();
	}
	if (HasAuthority())
	{
		Gold = StartGold;
		MaxHeart = StartHeart;
		Heart = StartHeart;
	}
}

void ALATreasureVault::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALATreasureVault, Gold);
	DOREPLIFETIME(ALATreasureVault, Heart);
	DOREPLIFETIME(ALATreasureVault, MaxHeart);
}

int32 ALATreasureVault::StealGold(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0 || IsEmpty())
	{
		return 0;
	}
	const int32 Taken = FMath::Min(Amount, Gold);
	SetGold(Gold - Taken);
	return Taken;
}

void ALATreasureVault::AddGold(int32 Amount)
{
	if (HasAuthority() && Amount > 0)
	{
		SetGold(Gold + Amount);
	}
}

bool ALATreasureVault::SpendGold(int32 Amount, int32 Reserve)
{
	if (!HasAuthority() || Amount < 0 || Gold - Amount < Reserve)
	{
		return false;
	}
	SetGold(Gold - Amount);
	return true;
}

void ALATreasureVault::ConfigureStart(int32 InStartGold, float InStartHeart)
{
	if (!HasAuthority())
	{
		return;
	}
	StartGold = FMath::Max(0, InStartGold);
	StartHeart = FMath::Max(1.f, InStartHeart);
	SetGold(StartGold);
	MaxHeart = StartHeart;
	SetHeart(StartHeart);
}

void ALATreasureVault::ResetVault()
{
	if (HasAuthority())
	{
		SetGold(StartGold);
		MaxHeart = StartHeart;
		SetHeart(StartHeart);
	}
}

float ALATreasureVault::DamageHeart(float Amount)
{
	if (!HasAuthority() || Amount <= 0.f || Heart <= 0.f)
	{
		return 0.f;
	}
	const float Taken = FMath::Min(Amount, Heart);
	SetHeart(Heart - Taken);
	return Taken;
}

float ALATreasureVault::HealHeart(float Amount)
{
	if (!HasAuthority() || Amount <= 0.f || Heart <= 0.f)
	{
		return 0.f;
	}
	const float Healed = FMath::Min(Amount, MaxHeart - Heart);
	if (Healed > 0.f)
	{
		SetHeart(Heart + Healed);
	}
	return FMath::Max(Healed, 0.f);
}

void ALATreasureVault::SetMaxHeart(float NewMax, bool bHealDelta)
{
	if (!HasAuthority() || NewMax < 1.f || FMath::IsNearlyEqual(NewMax, MaxHeart))
	{
		return;
	}
	const float Delta = NewMax - MaxHeart;
	MaxHeart = NewMax;
	SetHeart(Heart > 0.f && bHealDelta && Delta > 0.f ? Heart + Delta : Heart);
}

void ALATreasureVault::SetHeart(float NewHeart)
{
	const float OldHeart = Heart;
	Heart = FMath::Clamp(NewHeart, 0.f, MaxHeart);
	if (FMath::IsNearlyEqual(Heart, OldHeart))
	{
		return;
	}
	OnHeartChanged.Broadcast(Heart, Heart - OldHeart);
	if (OldHeart > 0.f && Heart <= 0.f)
	{
		UE_LOG(LogLastArrow, Log, TEXT("Das Herz des Schlosses ist zerstört"));
		OnHeartDestroyed.Broadcast();
	}
}

void ALATreasureVault::OnRep_Heart(float OldHeart)
{
	OnHeartChanged.Broadcast(Heart, Heart - OldHeart);
	if (OldHeart > 0.f && Heart <= 0.f)
	{
		OnHeartDestroyed.Broadcast();
	}
}

void ALATreasureVault::SetGold(int32 NewGold)
{
	const int32 OldGold = Gold;
	Gold = FMath::Max(0, NewGold);
	if (Gold == OldGold)
	{
		return;
	}

	OnGoldChanged.Broadcast(Gold, Gold - OldGold);
	if (OldGold > 0 && Gold == 0)
	{
		UE_LOG(LogLastArrow, Log, TEXT("Schatzkammer leer"));
		OnVaultEmptied.Broadcast();
	}
}

void ALATreasureVault::OnRep_Gold(int32 OldGold)
{
	OnGoldChanged.Broadcast(Gold, Gold - OldGold);
	if (OldGold > 0 && Gold == 0)
	{
		OnVaultEmptied.Broadcast();
	}
}
