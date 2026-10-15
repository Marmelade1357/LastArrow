#include "Core/LAGameMode.h"
#include "Core/LAGameState.h"
#include "LastArrow.h"
#include "Castle/LATreasureVault.h"
#include "Player/LAPlayerCharacter.h"
#include "UI/LAHUD.h"
#include "EngineUtils.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Run/LARunDirector.h"
#include "World/LACastleFlags.h"
#include "World/LAShopBuilding.h"
#include "World/LAShieldDome.h"
#include "World/LAAmbience.h"
#include "World/LAAreaDressing.h"
#include "World/LAExpansion.h"
#include "World/LAWeather.h"

ALAGameMode::ALAGameMode()
{
	DefaultPawnClass = ALAPlayerCharacter::StaticClass();
	GameStateClass = ALAGameState::StaticClass();
	HUDClass = ALAHUD::StaticClass();
}

void ALAGameMode::BeginPlay()
{
	Super::BeginPlay();
	// Riesige Meshes ohne Nanite (die Himmelskugel misst über 3 Mio. cm) dürfen keine Schatten werfen: sie decken in jeder Stufe der
	// Schattenkarte alles ab und lassen die Warteschlange der virtuellen Schattenkarten überlaufen ("Non-Nanite Marking Job Queue overflow")
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
	{
		UStaticMeshComponent* Component = *It;
		if (Component->GetWorld() == GetWorld() && Component->CastShadow && Component->Bounds.SphereRadius > 200000.0
			&& Component->GetStaticMesh() && !Component->GetStaticMesh()->HasValidNaniteData())
		{
			Component->SetCastShadow(false);
		}
	}
#if !UE_BUILD_SHIPPING
	// Entwicklung: -LADumpShadow listet nach 8 s alle Schatten werfenden Komponenten, die nicht über Nanite laufen (VSM-Warnung suchen)
	if (FParse::Param(FCommandLine::Get(), TEXT("LADumpShadow")))
	{
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			int32 Skeletal = 0;
			int32 NonNaniteStatic = 0;
			for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
			{
				const UPrimitiveComponent* Component = *It;
				if (Component->GetWorld() != GetWorld() || !Component->IsRegistered() || !Component->CastShadow || !Component->IsVisible())
				{
					continue;
				}
				if (Component->IsA<USkeletalMeshComponent>())
				{
					++Skeletal;
					continue;
				}
				const UStaticMeshComponent* StaticComponent = Cast<UStaticMeshComponent>(Component);
				const UStaticMesh* Mesh = StaticComponent ? StaticComponent->GetStaticMesh() : nullptr;
				if (!Mesh || Mesh->HasValidNaniteData())
				{
					continue;
				}
				++NonNaniteStatic;
				const FVector Size = Component->Bounds.BoxExtent * 2.0;
				UE_LOG(LogLastArrow, Display, TEXT("SHADOWDUMP %s / %s | %s | Groesse %.0f x %.0f x %.0f"), *Component->GetOwner()->GetName(), *Component->GetName(), *Mesh->GetName(), Size.X, Size.Y, Size.Z);
			}
			UE_LOG(LogLastArrow, Display, TEXT("SHADOWDUMP Summe: %d geskinnte, %d statische Komponenten ohne Nanite werfen Schatten"), Skeletal, NonNaniteStatic);
		}), 8.f, false);
	}
#endif
	GetWorld()->SpawnActor<ALACastleFlags>(FVector::ZeroVector, FRotator::ZeroRotator);   // wehende Fahnen auf den Türmen
	GetWorld()->SpawnActor<ALAShieldDome>(FVector::ZeroVector, FRotator::ZeroRotator);
	GetWorld()->SpawnActor<ALAAmbience>(FVector::ZeroVector, FRotator::ZeroRotator);
	GetWorld()->SpawnActor<ALAAreaDressing>(FVector::ZeroVector, FRotator::ZeroRotator);
	GetWorld()->SpawnActor<ALAExpansion>(FVector::ZeroVector, FRotator::ZeroRotator);   // wachsende Burg   // Gebiet (Wald, Sumpf): tauscht Meshes und Materialien   // Blumen, Pilzringe, Vögel
	GetWorld()->SpawnActor<ALAWeather>(FVector::ZeroVector, FRotator::ZeroRotator);   // Wetter je Welle   // Schild des Feindes um die Koboldburg
	// Händlerstand im Burghof; die Front zeigt zur Hofmitte (+Y)
	GetWorld()->SpawnActor<ALAShopBuilding>(ALAShopBuilding::ShopLocation(), FRotator(0.0, 0.0, 0.0));

	// Einmalige Suche beim Start ist in Ordnung, im laufenden Spiel nie (Architektur 3.5)
	TActorIterator<ALATreasureVault> It(GetWorld());
	ALATreasureVault* Vault = It ? *It : nullptr;
	if (!Vault)
	{
		UE_LOG(LogLastArrow, Warning, TEXT("Keine ALATreasureVault im Level: Der Run kann nicht enden."));
		return;
	}

	GetGameState<ALAGameState>()->SetVault(Vault);
	Vault->OnHeartDestroyed.AddDynamic(this, &ALAGameMode::HandleVaultEmptied);

	// Der RunDirector führt Wellen, Belohnungen und Shops (Architektur 8). Ein Director, den der Level schon enthält, wird genutzt.
	TActorIterator<ALARunDirector> DirectorIt(GetWorld());
	if (!DirectorIt)
	{
		GetWorld()->SpawnActor<ALARunDirector>(FVector::ZeroVector, FRotator::ZeroRotator);
	}
}

void ALAGameMode::HandleVaultEmptied()
{
	ALAGameState* LAGameState = GetGameState<ALAGameState>();
	UE_LOG(LogLastArrow, Log, TEXT("Run vorbei in Welle %d"), LAGameState->GetCurrentWave());
	LAGameState->SetRunOver();
	BP_OnRunOver();
}
