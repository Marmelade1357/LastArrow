#include "World/LAExpansion.h"
#include "NavigationSystem.h"
#include "Enemies/LAEnemyLane.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "World/LACastleFlags.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/StaticMeshComponent.h"
#include "Core/LAGameState.h"
#include "LastArrow.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "World/LAAmbience.h"
#include "World/LAAreaDressing.h"
#include "World/LALayout.h"

namespace
{
	UStaticMesh* LoadMesh(const FString& Folder, const FString& Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Art/%s/%s.%s"), *Folder, *Name, *Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
	}

	bool IsCastleMesh(const UStaticMesh* Mesh)
	{
		return Mesh && Mesh->GetName().StartsWith(TEXT("SM_LACastle"));
	}
}

ALAExpansion::ALAExpansion()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;   // jeder Rechner liest die Stufe aus dem GameState
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ALAExpansion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
#if !UE_BUILD_SHIPPING
	// Entwicklung ohne Bildschirmfoto-Programm: -LAShotTimes=10,20 macht zu diesen Spielzeiten ein Bild (Saved/Screenshots), -LAQuitAfter=<s> beendet das Spiel
	static TArray<float> ShotTimes = []()
	{
		TArray<float> Out;
		FString Text;
		if (FParse::Value(FCommandLine::Get(), TEXT("LAShotTimes="), Text, false))
		{
			TArray<FString> Parts;
			Text.ParseIntoArray(Parts, TEXT(","));
			for (const FString& Part : Parts)
			{
				Out.Add(FCString::Atof(*Part));
			}
		}
		return Out;
	}();
	static float QuitAfter = []() { float V = 0.f; FParse::Value(FCommandLine::Get(), TEXT("LAQuitAfter="), V); return V; }();
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = ShotTimes.Num() - 1; Index >= 0; --Index)
	{
		if (Now >= ShotTimes[Index])
		{
			ShotTimes.RemoveAt(Index);
			static int32 ShotIndex = 0;
				UE_LOG(LogTemp, Display, TEXT("LAShot %d bei %.1f s"), ShotIndex, Now);
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Screenshots/dd_%d.png"), ShotIndex++), true, false);
		}
	}
	// Entwicklung: -LAGateDemo spielt Torschaden und Reparatur durch (4 s Schaden, 8 s Reparatur, 14 s Zerstörung, 18 s Wiederaufbau)
	if (FParse::Param(FCommandLine::Get(), TEXT("LAGateDemo")))
	{
		static const TArray<TPair<float, const TCHAR*>> Script = { {2.f, TEXT("LAGold 2000")}, {4.f, TEXT("LAGateTest 2 40")}, {8.f, TEXT("LARepairGate 2")}, {14.f, TEXT("LAGateTest 2 0")}, {18.f, TEXT("LARepairGate 2")} };
		static int32 Next = 0;
		if (Script.IsValidIndex(Next) && Now >= Script[Next].Key)
		{
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				PC->ConsoleCommand(Script[Next].Value);
			}
			++Next;
		}
	}
	// Entwicklung: -LANavProbe zeigt nach 25 s, wo die Wege der Kobolde auf dem NavMesh liegen (# = Navmesh, . = Loch)
	static bool bProbed = !FParse::Param(FCommandLine::Get(), TEXT("LANavProbe"));
	if (!bProbed && Now >= 45.f)
	{
		bProbed = true;
		if (UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
		{
			for (const TCHAR* Name : { TEXT("SM_LATerrain"), TEXT("SM_LARoads"), TEXT("SM_LABridge"), TEXT("SM_LAEnemyFort"), TEXT("SM_LARiver") })
			{
				if (const UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Art/World/%s.%s"), Name, Name)))
				{
					UE_LOG(LogTemp, Display, TEXT("LANavProbe Mesh %s: Kollision=%s TraceFlag=%d"), Name, Mesh->GetBodySetup() ? TEXT("ja") : TEXT("nein"), Mesh->GetBodySetup() ? int32(Mesh->GetBodySetup()->CollisionTraceFlag) : -1);
				}
			}
			UE_LOG(LogTemp, Display, TEXT("LANavProbe Grenzen %s, Bau laeuft %d"), *Nav->GetNavigableWorldBounds().ToString(), Nav->IsNavigationBuildInProgress() ? 1 : 0);
			for (TActorIterator<ANavMeshBoundsVolume> Volume(GetWorld()); Volume; ++Volume)
			{
				UE_LOG(LogTemp, Display, TEXT("LANavProbe Volumen %s Box %s"), *Volume->GetName(), *Volume->GetComponentsBoundingBox(true).ToString());
			}
			for (TActorIterator<ALAEnemyLane> It(GetWorld()); It; ++It)
			{
				FString Line;
				for (float D = 0.f; D < It->GetLength(); D += 300.f)
				{
					FNavLocation Out;
					Line += Nav->ProjectPointToNavigation(It->GetLocationAtDistance(D), Out, FVector(80.f, 80.f, 250.f)) ? TEXT("#") : TEXT(".");
				}
				UE_LOG(LogTemp, Display, TEXT("LANavProbe %s (X0=%.0f Y0=%.0f): %s"), *It->GetName(), It->GetPointLocation(0).X, It->GetPointLocation(0).Y, *Line);
			}
		}
	}
	if (QuitAfter > 0.f && Now >= QuitAfter)
	{
		QuitAfter = 0.f;
		FPlatformMisc::RequestExit(false);
	}
#endif
	PollTime += DeltaSeconds;
	if (PollTime < 0.25f)
	{
		return;
	}
	PollTime = 0.f;
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	if (State && State->GetStage() != Applied)
	{
		ApplyStage(State->GetStage());
	}
}

void ALAExpansion::ApplyStage(int32 Stage)
{
	Stage = FMath::Clamp(Stage, 0, LALayout::MaxStage);
	// Wege der neuen Stufen
	for (int32 S = Applied + 1; S <= Stage; ++S)
	{
		if (UStaticMesh* RoadMesh = LoadMesh(TEXT("World"), FString::Printf(TEXT("SM_LARoadsS%d"), S)))
		{
			UStaticMeshComponent* Road = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
			Road->SetStaticMesh(RoadMesh);
			Road->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Road->SetCanEverAffectNavigation(false);
			Road->SetCastShadow(false);
			Road->SetupAttachment(GetRootComponent());
			Road->RegisterComponent();
			Roads.Add(Road);
		}
	}
	// Burg austauschen
	if (UStaticMesh* CastleMesh = Stage == 0 ? LoadMesh(TEXT("Castle"), TEXT("SM_LACastle")) : LoadMesh(TEXT("Castle"), FString::Printf(TEXT("SM_LACastleS%d"), Stage)))
	{
		int32 Swapped = 0;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			TArray<UStaticMeshComponent*> Components;
			It->GetComponents(Components);
			for (UStaticMeshComponent* Component : Components)
			{
				if (Component != nullptr && IsCastleMesh(Component->GetStaticMesh()) && Component->GetStaticMesh() != CastleMesh)
				{
					Component->SetMobility(EComponentMobility::Movable);   // sonst verweigert die Engine den Tausch zur Laufzeit
					Component->SetStaticMesh(CastleMesh);
					++Swapped;
				}
			}
		}
		UE_LOG(LogLastArrow, Log, TEXT("Burg wächst: Stufe %d, %d Bauteile getauscht"), Stage, Swapped);
	}
	Applied = Stage;
	for (TActorIterator<ALACastleFlags> It(GetWorld()); It; ++It)
	{
		It->Rebuild(Stage);   // die Fahnen wandern mit den neuen Ecktürmen
	}
	// Gebietsoptik auf die neuen Meshes legen (Sumpf) und Zaun nach außen rücken
	for (TActorIterator<ALAAreaDressing> It(GetWorld()); It; ++It)
	{
		It->Refresh();
	}
	for (TActorIterator<ALAAmbience> It(GetWorld()); It; ++It)
	{
		It->RebuildFence(Stage);
	}
}
