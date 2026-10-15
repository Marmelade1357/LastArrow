# Schritt 3 – Enten, Lanes und Plündern: Umsetzungsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Enten laufen über Lanes zur Burg, hacken das Tor auf, plündern die Schatzkammer und fliehen; abgeschossene Träger lassen das Gold als GoldPile zurückfliegen; bei 0 Gold endet der Run.

**Architecture:** C++-Modul `LastArrow`. `ALADuckBase` (ACharacter) hält Zustand und Werte, `ALADuckAIController` (nur Server) führt einen flachen StateTree `ST_Duck` aus, dessen C++-Tasks per `MoveToLocation` die Lane-Punkte ablaufen. Lanes sind Splines aus `LanePoints`, das Tor ist eine Kollisionsbox als Dynamic Obstacle mit `NavArea_Null`. Alles Gameplay läuft hinter `HasAuthority()`, Effekte und Anzeige über replizierte Variablen mit `OnRep_`.

**Tech Stack:** Unreal Engine 5.8 (C++), AIModule (Detour Crowd), NavigationSystem, StateTree/GameplayStateTree, Unreal Automation Tests, unreal-mcp für Editor-Assets.

**Spec:** `Docs/Architektur.md`, Abschnitt 6 „Schritt 3 im Detail“ (dazu 3.3, 3.5, 5.1, 5.5).

## Global Constraints

- UE 5.8, Projekt `C:\Unreal Projects\DuckDefense`, Modul `LastArrow`, Plugin `GameplayStateTree` ist aktiv.
- Kein eigenes Backend, kein HTTP, kein Json, kein LLM.
- Gameplay-Änderungen nur hinter `HasAuthority()`. Kein `GetPlayerController(0)` / `GetPlayerCharacter(0)` in Spiellogik.
- Kein `GetAllActorsOfClass` im Hot Path; lebende Enten nur über `ULAEnemyRegistry`.
- Enten: `NetUpdateFrequency` 15; Actor-Tick aus; Overlap-Events nur an der Kapsel, nicht am Mesh.
- NavMesh: `RuntimeGeneration=DynamicModifiersOnly`.
- Werte der Entenarten stehen in `ULADuckTypeData`-Assets, nicht hart im Blueprint.
- Code-Stil wie im Bestand: Bezeichner englisch mit Präfix `DD`, Kommentare deutsch, Klammern auch bei einzeiligen `if`-Blöcken.
- Endgültige Abnahme im PIE mit **Net Mode: Play As Listen Server, 2 Spieler**.

## Review Focus

1. **Stau vor dem Tor:** Enten hinten im Gedränge erreichen den Angriffspunkt nie genau; sie müssen innerhalb von `GateReachRadius` (400 uu) als angekommen gelten. → Test in Task 6 (`Poll` meldet `Reached` im Radius).
2. **Tor fällt, während Enten noch anlaufen oder angreifen:** Sie dürfen nicht weiter auf das Tor zulaufen oder hängen bleiben, sondern laufen weiter. → Tests in Task 4 (`IsBlockedByStructure` wird false) und Task 6 (`PickForwardTarget` überspringt das gefallene Tor).
3. **Kammer leer beim Plündern:** Die Ente bekommt 0 Gold, flieht trotzdem, trägt keinen Sack und lässt beim Tod keinen GoldPile fallen. → Tests in Task 4 und Task 5.
4. **Schaden nach dem Tod / doppelter Tod eines Trägers:** Es entsteht genau ein GoldPile. → Test in Task 5.
5. **GoldPile kommt an, nachdem die Kammer leer ist:** Das Gold bleibt 0 (der Run ist vorbei), der Pile verschwindet trotzdem. → Test in Task 5.

---

## Arbeitsumgebung (gilt für alle Tasks)

**Kein Git:** Das Projekt ist kein Git-Repository. Statt „Commit“ endet jede Task mit einem **Checkpoint**: Build grün, Tests grün, kurze Notiz, was fertig ist.

**Bauen (Editor muss geschlossen sein, sonst blockiert Live Coding):**

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" LastArrowEditor Win64 Development -Project="C:\Unreal Projects\DuckDefense\LastArrow.uproject" -WaitMutex
```
Erwartet: `Result: Succeeded` am Ende der Ausgabe.

**Tests ausführen (headless, Editor geschlossen):**

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "C:\Unreal Projects\DuckDefense\LastArrow.uproject" -ExecCmds="Automation RunTests LastArrow" -TestExit="Automation Test Queue Empty" -unattended -nullrhi -nosplash -nosound -log=LATests.log
Select-String -Path "C:\Unreal Projects\DuckDefense\Saved\Logs\LATests.log" -Pattern "Test Completed"
```
Erwartet: je Test eine Zeile `Test Completed. Result={Success} ... Path={LastArrow....}`. Für einen Teil der Tests den Filter anpassen, z. B. `Automation RunTests LastArrow.Lane`.

Warnungen wie `kein StateTree in den Typdaten` sind in Tests erwartet (die Test-Typdaten haben keinen StateTree) und lassen Tests nicht scheitern.

**Editor-Arbeit (Tasks 8–11):** Editor öffnen mit
```powershell
Start-Process "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList '"C:\Unreal Projects\DuckDefense\LastArrow.uproject"'
```
und warten, bis `mcp__unreal-mcp__list_toolsets` antwortet. Werkzeuge werden über `mcp__unreal-mcp__call_tool` mit `toolset_name` + kurzem `tool_name` aufgerufen. Neue World-Partition-Actors speichert nur `AssetTools.save_assets` mit leerer Liste (`save_actor` scheitert bei ihnen). `StartPIE` meldet manchmal „PIE ended before warmup“, obwohl PIE läuft → mit `IsPIERunning` prüfen.

## Dateiübersicht

| Datei | Verantwortung |
|---|---|
| `Source/LastArrow/LastArrow.Build.cs` (ändern) | Modul-Abhängigkeiten |
| `Config/DefaultEngine.ini` (ändern) | NavMesh nur dynamische Modifier |
| `Source/LastArrow/Tests/LATestWorld.h` | Spielwelt für Automation-Tests |
| `Source/LastArrow/Tests/LADuckTestUtils.h` | Test-Hilfen: Typdaten, gerade Lane, Ente ohne KI |
| `Source/LastArrow/Tests/LAVaultTests.cpp` | Schatzkammer (Bestand, Charakterisierung) |
| `Source/LastArrow/Castle/LADefenseStructure.h/.cpp` | Tor mit HP, sperrt Weg und NavMesh |
| `Source/LastArrow/Enemies/LAEnemyLane.h/.cpp` | Route als Spline, Tor-Distanz, Punktsuche |
| `Source/LastArrow/Tests/LALaneTests.cpp` | Tor und Lane |
| `Source/LastArrow/Data/LADuckTypeData.h` | Werte einer Entenart |
| `Source/LastArrow/Enemies/LAEnemyRegistry.h/.cpp` | Liste lebender Enten |
| `Source/LastArrow/Enemies/LADuckAIController.h/.cpp` | Crowd + StateTree, nur Server |
| `Source/LastArrow/Enemies/LADuckBase.h/.cpp` | Ente: Werte, Fortschritt, Beute, Tod |
| `Source/LastArrow/Tests/LADuckTests.cpp` | Registry, Spawn, Ente-Abfragen, Tod |
| `Source/LastArrow/Castle/LAGoldPile.h/.cpp` | zurückfliegende Beute |
| `Source/LastArrow/Tests/LAGoldPileTests.cpp` | GoldPile und Beute-Drop |
| `Source/LastArrow/Enemies/StateTree/LADuckMovement.h/.cpp` | Zielwahl auf der Lane, MoveTo starten/prüfen |
| `Source/LastArrow/Enemies/StateTree/LADuckConditions.h/.cpp` | 4 StateTree-Conditions |
| `Source/LastArrow/Enemies/StateTree/LADuckTasks.h/.cpp` | 5 StateTree-Tasks |
| `Source/LastArrow/Tests/LAMovementTests.cpp` | Zielwahl und Ankunftsprüfung |
| `Source/LastArrow/Debug/LATestSpawner.h/.cpp` | Test-Spawner bis Schritt 4 |
| `Source/LastArrow/Tests/LASpawnerTests.cpp` | Spawner |
| Content `/Game/LastArrow/Data/Ducks/DA_Duck_*`, `/Game/LastArrow/AI/ST_Duck`, `Lvl_LATest` | Editor-Assets (per unreal-mcp) |

---

### Task 1: Abhängigkeiten, NavMesh-Einstellung, Test-Welt und erste Tests

**Files:**
- Modify: `Source/LastArrow/LastArrow.Build.cs`
- Modify: `Config/DefaultEngine.ini` (Abschnitt anhängen)
- Create: `Source/LastArrow/Tests/LATestWorld.h`
- Test: `Source/LastArrow/Tests/LAVaultTests.cpp`

**Interfaces:**
- Produces: `struct FLATestWorld { UWorld* World; template<T> T* Spawn(const FVector& = 0, UClass* = T::StaticClass()); ALAGameState* MakeGameState(); void Tick(float Seconds, float Step = 0.05f); }`

- [ ] **Step 1: Editor schließen** (den Nutzer bitten, falls er offen ist; ungespeicherte Arbeit nicht verwerfen).

- [ ] **Step 2: Build.cs erweitern**

In `Source/LastArrow/LastArrow.Build.cs` die Modulliste ersetzen:

```csharp
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"AIModule", "GameplayTasks", "NavigationSystem", "StateTreeModule", "GameplayStateTreeModule"
		});
```

- [ ] **Step 3: NavMesh-Einstellung**

Ans Ende von `Config/DefaultEngine.ini` anhängen (der Abschnitt existiert noch nicht):

```ini

[/Script/NavigationSystem.RecastNavMesh]
RuntimeGeneration=DynamicModifiersOnly
```

- [ ] **Step 4: Test-Welt anlegen**

`Source/LastArrow/Tests/LATestWorld.h`:

```cpp
#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Core/LAGameState.h"

/**
 * Spielwelt für Automation-Tests. Ohne GameMode löst UWorld::BeginPlay kein Actor-BeginPlay aus,
 * deshalb ruft der Konstruktor NotifyBeginPlay selbst auf. Aufgeräumt wird im Destruktor.
 */
struct FLATestWorld
{
	UWorld* World = nullptr;

	FLATestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		Context.SetCurrentWorld(World);
		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
		World->GetWorldSettings()->NotifyBeginPlay();
	}

	~FLATestWorld()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}

	template <typename T>
	T* Spawn(const FVector& Location = FVector::ZeroVector, UClass* Class = T::StaticClass())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<T>(Class, Location, FRotator::ZeroRotator, Params);
	}

	/** Legt einen LAGameState an, damit GetGameState<ALAGameState>() im Spielcode etwas findet. */
	ALAGameState* MakeGameState()
	{
		ALAGameState* GameState = Spawn<ALAGameState>();
		World->SetGameState(GameState);
		return GameState;
	}

	void Tick(float Seconds, float Step = 0.05f)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += Step)
		{
			World->Tick(LEVELTICK_All, Step);
		}
	}
};

#endif
```

- [ ] **Step 5: Tests für die bestehende Schatzkammer schreiben** (Charakterisierung: der Code existiert schon, die Tests sichern ihn für Schritt 3 ab und prüfen die Test-Pipeline)

`Source/LastArrow/Tests/LAVaultTests.cpp`:

```cpp
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LATestWorld.h"
#include "Castle/LATreasureVault.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAVaultStealClampedTest, "LastArrow.Vault.StealIsClampedToStock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAVaultStealClampedTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	TestEqual(TEXT("Startgold"), Vault->GetGold(), 1000);
	TestEqual(TEXT("normaler Diebstahl"), Vault->StealGold(25), 25);
	TestEqual(TEXT("Bestand danach"), Vault->GetGold(), 975);
	TestEqual(TEXT("Diebstahl über Bestand"), Vault->StealGold(5000), 975);
	TestTrue(TEXT("leer"), Vault->IsEmpty());
	TestEqual(TEXT("aus leerer Kammer"), Vault->StealGold(10), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAVaultAddGoldTest, "LastArrow.Vault.AddGoldOnlyWhileNotEmpty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAVaultAddGoldTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	Vault->StealGold(100);
	Vault->AddGold(40);
	TestEqual(TEXT("zurückgebracht"), Vault->GetGold(), 940);
	Vault->StealGold(5000);
	Vault->AddGold(40);
	TestEqual(TEXT("leere Kammer bleibt leer"), Vault->GetGold(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAVaultEmptiedStateTest, "LastArrow.Vault.EmptyAfterLastGold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAVaultEmptiedStateTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	Vault->StealGold(999);
	TestFalse(TEXT("1 Gold übrig"), Vault->IsEmpty());
	Vault->StealGold(1);
	TestTrue(TEXT("jetzt leer"), Vault->IsEmpty());
	return true;
}

#endif
```

Die Datei enthält genau drei Tests: `StealIsClampedToStock`, `AddGoldOnlyWhileNotEmpty`, `EmptyAfterLastGold`. (Dynamische Delegates wie `OnVaultEmptied` lassen sich im Test nicht mit Lambdas binden, deshalb prüft der dritte Test den Zustand.)

- [ ] **Step 6: Bauen** (Befehl oben). Erwartet: `Result: Succeeded`.

- [ ] **Step 7: Tests ausführen** mit Filter `LastArrow.Vault`. Erwartet: 3 × `Result={Success}`. Erscheinen 0 Testzeilen, ist die Pipeline kaputt: Log nach `Automation` durchsuchen und das zuerst beheben – alle weiteren Tasks hängen davon ab.

- [ ] **Step 8: Checkpoint.**

---

### Task 2: Tor (`ALADefenseStructure`) und Lane (`ALAEnemyLane`)

**Files:**
- Create: `Source/LastArrow/Castle/LADefenseStructure.h`, `.cpp`
- Create: `Source/LastArrow/Enemies/LAEnemyLane.h`, `.cpp`
- Test: `Source/LastArrow/Tests/LALaneTests.cpp`

**Interfaces:**
- Consumes: `ULAHealthComponent` (`ApplyDamage`, `SetMaxHealth`, `OnHealthChanged`, `OnDied`), `FLATestWorld`.
- Produces:
  - `ALADefenseStructure`: `float DamageStructure(float Amount, AActor* Attacker)`, `bool IsDestroyed() const`, `ULAHealthComponent* GetHealth() const`, `UBoxComponent* GetBlocker() const`, Delegate `OnStructureDestroyed`.
  - `ALAEnemyLane`: `void SetLanePoints(const TArray<FVector>& WorldPoints)`, `void SetBlockingStructure(ALADefenseStructure*)`, `ALADefenseStructure* GetBlockingStructure() const`, `float GetLength() const`, `int32 GetNumPoints() const`, `float GetPointDistance(int32) const`, `FVector GetPointLocation(int32) const`, `FVector GetLocationAtDistance(float) const`, `int32 FindNextPointIndex(float) const`, `int32 FindPrevPointIndex(float) const`, `bool IsGateBlocking() const`, `float GetGateDistance() const`, `float GetGateAttackDistance() const`, `FVector GetGateAttackLocation() const`, `float GetGateReachRadius() const`.

- [ ] **Step 1: Tests schreiben**

`Source/LastArrow/Tests/LALaneTests.cpp`:

```cpp
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LATestWorld.h"
#include "Castle/LADefenseStructure.h"
#include "Combat/LACombatTarget.h"
#include "Combat/LAHealthComponent.h"
#include "Components/BoxComponent.h"
#include "Enemies/LAEnemyLane.h"

namespace
{
	/** Gerade Lane entlang X: Punkte bei 0, 1000, 2000, 3000. */
	ALAEnemyLane* MakeLane(FLATestWorld& W)
	{
		ALAEnemyLane* Lane = W.Spawn<ALAEnemyLane>();
		Lane->SetLanePoints({ FVector(0, 0, 0), FVector(1000, 0, 0), FVector(2000, 0, 0), FVector(3000, 0, 0) });
		return Lane;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAStructureDamageTest, "LastArrow.Structure.DestroyedAtZeroHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAStructureDamageTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>();
	TestEqual(TEXT("Start-HP"), Gate->GetHealth()->GetHealth(), 1000.f);
	TestEqual(TEXT("Teilschaden"), Gate->DamageStructure(400.f, nullptr), 400.f);
	TestFalse(TEXT("steht noch"), Gate->IsDestroyed());
	Gate->DamageStructure(5000.f, nullptr);
	TestTrue(TEXT("zerstört"), Gate->IsDestroyed());
	TestTrue(TEXT("keine Kollision mehr"), Gate->GetBlocker()->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	TestFalse(TEXT("nicht mehr navigationsrelevant"), Gate->GetBlocker()->CanEverAffectNavigation());
	TestEqual(TEXT("kein Schaden nach Zerstörung"), Gate->DamageStructure(10.f, nullptr), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAStructureNoArrowTargetTest, "LastArrow.Structure.IsNotACombatTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAStructureNoArrowTargetTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>();
	TestNull(TEXT("Pfeile dürfen das Tor nicht verletzen"), Cast<ILACombatTarget>(Gate));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALanePointsTest, "LastArrow.Lane.PointSearch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALanePointsTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = MakeLane(W);
	TestEqual(TEXT("Länge"), Lane->GetLength(), 3000.f, 1.f);
	TestEqual(TEXT("Punkte"), Lane->GetNumPoints(), 4);
	TestEqual(TEXT("next(0)"), Lane->FindNextPointIndex(0.f), 1);
	TestEqual(TEXT("next(1000)"), Lane->FindNextPointIndex(1000.f), 2);
	TestEqual(TEXT("next(1500)"), Lane->FindNextPointIndex(1500.f), 2);
	TestEqual(TEXT("next(Ende)"), Lane->FindNextPointIndex(3000.f), INDEX_NONE);
	TestEqual(TEXT("prev(Ende)"), Lane->FindPrevPointIndex(3000.f), 2);
	TestEqual(TEXT("prev(1000)"), Lane->FindPrevPointIndex(1000.f), 0);
	TestEqual(TEXT("prev(0)"), Lane->FindPrevPointIndex(0.f), INDEX_NONE);
	TestTrue(TEXT("Punkt 2"), Lane->GetPointLocation(2).Equals(FVector(2000, 0, 0), 1.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALaneGateTest, "LastArrow.Lane.GateDistanceAndBlocking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALaneGateTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = MakeLane(W);
	TestEqual(TEXT("ohne Tor"), Lane->GetGateDistance(), -1.f);
	TestFalse(TEXT("ohne Tor blockiert nichts"), Lane->IsGateBlocking());

	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>(FVector(1500, 0, 250));
	Lane->SetBlockingStructure(Gate);
	TestEqual(TEXT("Tor-Distanz"), Lane->GetGateDistance(), 1500.f, 1.f);
	TestEqual(TEXT("Angriffspunkt 150 davor"), Lane->GetGateAttackDistance(), 1350.f, 1.f);
	TestTrue(TEXT("Angriffsort"), Lane->GetGateAttackLocation().Equals(FVector(1350, 0, 0), 1.f));
	TestEqual(TEXT("Reichweite im Gedränge"), Lane->GetGateReachRadius(), 400.f);
	TestTrue(TEXT("blockiert"), Lane->IsGateBlocking());

	Gate->DamageStructure(99999.f, nullptr);
	TestFalse(TEXT("gefallenes Tor blockiert nicht"), Lane->IsGateBlocking());
	return true;
}

#endif
```

- [ ] **Step 2: Bauen, Fehlschlag prüfen.** Erwartet: Build scheitert mit `cannot open include file 'Castle/LADefenseStructure.h'` (bzw. `Enemies/LAEnemyLane.h`).

- [ ] **Step 3: `ALADefenseStructure` schreiben**

`Source/LastArrow/Castle/LADefenseStructure.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LADefenseStructure.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class ULAHealthComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FLAOnStructureDestroyed);

/**
 * Tor oder Mauerstück mit Lebenspunkten. Solange es steht, sperrt die Kollisionsbox den Weg für Spieler
 * und NavMesh (Dynamic Obstacle mit NavArea_Null). Fällt es, verschwinden beide.
 * Bewusst kein ILACombatTarget: Eigene Pfeile beschädigen das Tor nicht, nur Enten über DamageStructure.
 */
UCLASS()
class LASTARROW_API ALADefenseStructure : public AActor
{
	GENERATED_BODY()

public:
	ALADefenseStructure();

	/** Nur Server. Gibt den tatsächlich verursachten Schaden zurück. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Structure")
	float DamageStructure(float Amount, AActor* Attacker);

	UFUNCTION(BlueprintPure, Category = "Structure") bool IsDestroyed() const { return bDestroyed; }
	UFUNCTION(BlueprintPure, Category = "Structure") ULAHealthComponent* GetHealth() const { return Health; }
	UBoxComponent* GetBlocker() const { return Blocker; }

	UPROPERTY(BlueprintAssignable, Category = "Structure") FLAOnStructureDestroyed OnStructureDestroyed;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, Category = "Structure") TObjectPtr<UBoxComponent> Blocker;
	UPROPERTY(VisibleAnywhere, Category = "Structure") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Structure") TObjectPtr<ULAHealthComponent> Health;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "1"))
	float StructureHealth = 1000.f;

	UPROPERTY(ReplicatedUsing = OnRep_Destroyed, BlueprintReadOnly, Category = "Structure")
	bool bDestroyed = false;

	UFUNCTION(BlueprintImplementableEvent, Category = "Structure") void BP_OnDamaged(float NewHealth, float Delta);
	UFUNCTION(BlueprintImplementableEvent, Category = "Structure") void BP_OnDestroyed();

private:
	UFUNCTION() void HandleHealthChanged(ULAHealthComponent* HealthComp, float NewHealth, float Delta);
	UFUNCTION() void HandleDied(ULAHealthComponent* HealthComp, AController* Killer);
	UFUNCTION() void OnRep_Destroyed();

	/** Kollision, Navigation und Optik abschalten. Läuft auf Server und Clients, mehrfacher Aufruf ist harmlos. */
	void ApplyDestroyedState();

	bool bDestroyedStateApplied = false;
};
```

`Source/LastArrow/Castle/LADefenseStructure.cpp`:

```cpp
#include "Castle/LADefenseStructure.h"
#include "LastArrow.h"
#include "Combat/LAHealthComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "NavAreas/NavArea_Null.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ALADefenseStructure::ALADefenseStructure()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;   // Den Zustand des Tors brauchen alle Spieler, egal wie weit weg

	// Als Dynamic Obstacle wird die Box nicht ins NavMesh gebacken, sondern als Modifier eingetragen.
	// Nur so kann sie bei "Dynamic Modifiers Only" zur Laufzeit wieder verschwinden (Architektur 6.1).
	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetBoxExtent(FVector(50.f, 300.f, 250.f));
	Blocker->SetCollisionProfileName(TEXT("BlockAll"));
	Blocker->bDynamicObstacle = true;
	Blocker->SetAreaClassOverride(UNavArea_Null::StaticClass());
	RootComponent = Blocker;

	// Platzhalter: Würfel in Größe der Box, im Blueprint durch das echte Tor ersetzen
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Blocker);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetRelativeScale3D(FVector(1.f, 6.f, 5.f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}

	Health = CreateDefaultSubobject<ULAHealthComponent>(TEXT("Health"));
}

void ALADefenseStructure::BeginPlay()
{
	Super::BeginPlay();
	Health->OnHealthChanged.AddDynamic(this, &ALADefenseStructure::HandleHealthChanged);
	Health->OnDied.AddDynamic(this, &ALADefenseStructure::HandleDied);
	if (HasAuthority())
	{
		Health->SetMaxHealth(StructureHealth, true);
	}
}

void ALADefenseStructure::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALADefenseStructure, bDestroyed);
}

float ALADefenseStructure::DamageStructure(float Amount, AActor* Attacker)
{
	if (!HasAuthority() || bDestroyed)
	{
		return 0.f;
	}
	return Health->ApplyDamage(Amount, Attacker, nullptr);
}

void ALADefenseStructure::HandleHealthChanged(ULAHealthComponent*, float NewHealth, float Delta)
{
	if (Delta < 0.f)
	{
		BP_OnDamaged(NewHealth, Delta);
	}
}

void ALADefenseStructure::HandleDied(ULAHealthComponent*, AController*)
{
	if (HasAuthority())
	{
		bDestroyed = true;
	}
	ApplyDestroyedState();
}

void ALADefenseStructure::OnRep_Destroyed()
{
	if (bDestroyed)
	{
		ApplyDestroyedState();   // Spieler, die später dazukommen, sehen das Tor schon offen
	}
}

void ALADefenseStructure::ApplyDestroyedState()
{
	if (bDestroyedStateApplied)
	{
		return;
	}
	bDestroyedStateApplied = true;

	Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blocker->SetCanEverAffectNavigation(false);   // nimmt den NavArea_Null-Modifier aus dem NavMesh
	Mesh->SetVisibility(false);

	UE_LOG(LogLastArrow, Log, TEXT("%s ist gefallen"), *GetName());
	BP_OnDestroyed();
	OnStructureDestroyed.Broadcast();
}
```

- [ ] **Step 4: `ALAEnemyLane` schreiben**

`Source/LastArrow/Enemies/LAEnemyLane.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAEnemyLane.generated.h"

class USplineComponent;
class ALADefenseStructure;

/**
 * Angriffsroute vom Spawn (Punkt 0) bis in die LootZone der Schatzkammer (letzter Punkt).
 * Punkt 0 ist zugleich der Fluchtpunkt. Die Punkte werden als LanePoints gesetzt (mit Widget im Editor),
 * daraus entsteht ein linearer Spline. Alle Distanzen sind Spline-Distanzen ab Punkt 0.
 */
UCLASS()
class LASTARROW_API ALAEnemyLane : public AActor
{
	GENERATED_BODY()

public:
	ALAEnemyLane();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** Setzt die Punkte in Weltkoordinaten (Tests, Werkzeuge) und baut Spline und Tor-Distanz neu. */
	void SetLanePoints(const TArray<FVector>& WorldPoints);
	void SetBlockingStructure(ALADefenseStructure* Structure);

	USplineComponent* GetSpline() const { return Spline; }
	ALADefenseStructure* GetBlockingStructure() const { return BlockingStructure; }

	float GetLength() const;
	int32 GetNumPoints() const;
	float GetPointDistance(int32 Index) const;
	FVector GetPointLocation(int32 Index) const;
	FVector GetLocationAtDistance(float Distance) const;

	/** Erster Punkt hinter Distance, sonst INDEX_NONE. */
	int32 FindNextPointIndex(float Distance) const;
	/** Letzter Punkt vor Distance, sonst INDEX_NONE. */
	int32 FindPrevPointIndex(float Distance) const;

	/** Steht das Tor dieser Lane noch? */
	bool IsGateBlocking() const;
	/** Spline-Distanz des Tors, -1 ohne Tor. */
	float GetGateDistance() const { return GateDistance; }
	/** Hier bleiben die Enten vor dem Tor stehen und greifen an. */
	float GetGateAttackDistance() const;
	FVector GetGateAttackLocation() const;
	/** So nah am Angriffspunkt gilt eine Ente als "am Tor", damit auch hintere Enten im Gedränge angreifen. */
	float GetGateReachRadius() const { return GateReachRadius; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Lane") TObjectPtr<USplineComponent> Spline;

	/** Lokale Punkte relativ zum Actor. Punkt 0 = Spawn und Fluchtpunkt, letzter Punkt in der LootZone. */
	UPROPERTY(EditAnywhere, Category = "Lane", meta = (MakeEditWidget))
	TArray<FVector> LanePoints;

	UPROPERTY(EditAnywhere, Category = "Lane") TObjectPtr<ALADefenseStructure> BlockingStructure;
	UPROPERTY(EditAnywhere, Category = "Lane", meta = (ClampMin = "0")) float GateStandOff = 150.f;
	UPROPERTY(EditAnywhere, Category = "Lane", meta = (ClampMin = "0")) float GateReachRadius = 400.f;

private:
	void RebuildSpline();
	void RecomputeGateDistance();

	float GateDistance = -1.f;
};
```

`Source/LastArrow/Enemies/LAEnemyLane.cpp`:

```cpp
#include "Enemies/LAEnemyLane.h"
#include "Castle/LADefenseStructure.h"
#include "Components/SplineComponent.h"

ALAEnemyLane::ALAEnemyLane()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;   // steht im Level; Server und Clients haben dieselbe Lane

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	RootComponent = Spline;
	LanePoints = { FVector::ZeroVector, FVector(1000.f, 0.f, 0.f) };
}

void ALAEnemyLane::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RebuildSpline();
}

void ALAEnemyLane::BeginPlay()
{
	Super::BeginPlay();
	RebuildSpline();   // falls LanePoints ohne erneutes Construction Script geändert wurden (z. B. per Werkzeug)
	RecomputeGateDistance();
}

void ALAEnemyLane::SetLanePoints(const TArray<FVector>& WorldPoints)
{
	LanePoints.Reset(WorldPoints.Num());
	for (const FVector& Point : WorldPoints)
	{
		LanePoints.Add(GetActorTransform().InverseTransformPosition(Point));
	}
	RebuildSpline();
	RecomputeGateDistance();
}

void ALAEnemyLane::SetBlockingStructure(ALADefenseStructure* Structure)
{
	BlockingStructure = Structure;
	RecomputeGateDistance();
}

void ALAEnemyLane::RebuildSpline()
{
	Spline->ClearSplinePoints(false);
	for (int32 Index = 0; Index < LanePoints.Num(); ++Index)
	{
		Spline->AddSplinePoint(LanePoints[Index], ESplineCoordinateSpace::Local, false);
		Spline->SetSplinePointType(Index, ESplinePointType::Linear, false);
	}
	Spline->UpdateSpline();
}

void ALAEnemyLane::RecomputeGateDistance()
{
	GateDistance = -1.f;
	if (BlockingStructure && GetNumPoints() >= 2)
	{
		const float Key = Spline->FindInputKeyClosestToWorldLocation(BlockingStructure->GetActorLocation());
		GateDistance = Spline->GetDistanceAlongSplineAtSplineInputKey(Key);
	}
}

float ALAEnemyLane::GetLength() const
{
	return Spline->GetSplineLength();
}

int32 ALAEnemyLane::GetNumPoints() const
{
	return Spline->GetNumberOfSplinePoints();
}

float ALAEnemyLane::GetPointDistance(int32 Index) const
{
	return Spline->GetDistanceAlongSplineAtSplinePoint(Index);
}

FVector ALAEnemyLane::GetPointLocation(int32 Index) const
{
	return Spline->GetLocationAtSplinePoint(Index, ESplineCoordinateSpace::World);
}

FVector ALAEnemyLane::GetLocationAtDistance(float Distance) const
{
	return Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
}

int32 ALAEnemyLane::FindNextPointIndex(float Distance) const
{
	for (int32 Index = 0; Index < GetNumPoints(); ++Index)
	{
		if (GetPointDistance(Index) > Distance + 1.f)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 ALAEnemyLane::FindPrevPointIndex(float Distance) const
{
	for (int32 Index = GetNumPoints() - 1; Index >= 0; --Index)
	{
		if (GetPointDistance(Index) < Distance - 1.f)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool ALAEnemyLane::IsGateBlocking() const
{
	return BlockingStructure && !BlockingStructure->IsDestroyed() && GateDistance >= 0.f;
}

float ALAEnemyLane::GetGateAttackDistance() const
{
	return FMath::Max(0.f, GateDistance - GateStandOff);
}

FVector ALAEnemyLane::GetGateAttackLocation() const
{
	return GetLocationAtDistance(GetGateAttackDistance());
}
```

- [ ] **Step 5: Bauen.** Erwartet: `Result: Succeeded`.

- [ ] **Step 6: Tests ausführen** mit Filter `LastArrow.Structure` und `LastArrow.Lane` (zwei Läufe oder Filter `LastArrow`). Erwartet: 4 neue Tests `Result={Success}`, die 3 Vault-Tests weiterhin grün.

- [ ] **Step 7: Checkpoint.**

---

### Task 3: Typdaten, Registry, AIController und Enten-Grundgerüst

**Files:**
- Create: `Source/LastArrow/Data/LADuckTypeData.h`
- Create: `Source/LastArrow/Enemies/LAEnemyRegistry.h`, `.cpp`
- Create: `Source/LastArrow/Enemies/LADuckAIController.h`, `.cpp`
- Create: `Source/LastArrow/Enemies/LADuckBase.h`, `.cpp`
- Create: `Source/LastArrow/Tests/LADuckTestUtils.h`
- Test: `Source/LastArrow/Tests/LADuckTests.cpp`

**Interfaces:**
- Consumes: `ALAEnemyLane` (`GetPointLocation`, `GetNumPoints`), `ULAHealthComponent::SetMaxHealth`, `FLATestWorld`, `ECC_LA_Projectile` aus `LastArrow.h`.
- Produces:
  - `ULADuckTypeData`: `DuckClass`, `StateTree`, `MaxHealth`, `WalkSpeed`, `StealAmount` (int32), `StructureDamage`, `AttackInterval`, `StructureDamageMultiplier`, `RushDistance`.
  - `ULAEnemyRegistry`: `void Register(ALADuckBase*)`, `void Unregister(ALADuckBase*)`, `const TArray<TObjectPtr<ALADuckBase>>& GetDucks() const`, `int32 GetNumDucks() const`, `FLAOnDuckCountChanged OnDuckCountChanged` (nicht-dynamisch, Parameter `int32`).
  - `ALADuckAIController`: `UStateTreeAIComponent* GetStateTreeComponent() const`.
  - `ALADuckBase`: `static ALADuckBase* SpawnDuck(UWorld*, const ULADuckTypeData*, ALAEnemyLane*, float HealthMultiplier)`, `void InitDuck(const ULADuckTypeData*, ALAEnemyLane*, float HealthMultiplier)`, `const ULADuckTypeData* GetTypeData() const`, `ALAEnemyLane* GetLane() const`, `ULAHealthComponent* GetHealthComponent() const`.
  - Test-Hilfen: `ULADuckTypeData* LATest::MakeDuckType()`, `ALAEnemyLane* LATest::MakeStraightLane(FLATestWorld&)` (Punkte 0/1000/2000/3000 auf X), `ALADuckBase* LATest::SpawnIdleDuck(FLATestWorld&, const ULADuckTypeData*, ALAEnemyLane*, const FVector&)` (ohne KI).

- [ ] **Step 1: Test-Hilfen schreiben**

`Source/LastArrow/Tests/LADuckTestUtils.h`:

```cpp
#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Tests/LATestWorld.h"
#include "Data/LADuckTypeData.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyLane.h"
#include "UObject/Package.h"

namespace LATest
{
	/** Typdaten ohne StateTree; DuckClass ist die C++-Ente mit Platzhalter-Optik. */
	inline ULADuckTypeData* MakeDuckType()
	{
		ULADuckTypeData* Type = NewObject<ULADuckTypeData>(GetTransientPackage());
		Type->DuckClass = ALADuckBase::StaticClass();
		return Type;
	}

	/** Gerade Lane entlang X: Punkte bei 0, 1000, 2000, 3000. */
	inline ALAEnemyLane* MakeStraightLane(FLATestWorld& W)
	{
		ALAEnemyLane* Lane = W.Spawn<ALAEnemyLane>();
		Lane->SetLanePoints({ FVector(0, 0, 0), FVector(1000, 0, 0), FVector(2000, 0, 0), FVector(3000, 0, 0) });
		return Lane;
	}

	/** Ente ohne AIController, damit Tests nur den Zustand der Ente prüfen. */
	inline ALADuckBase* SpawnIdleDuck(FLATestWorld& W, const ULADuckTypeData* Type, ALAEnemyLane* Lane, const FVector& Location)
	{
		const FTransform Transform(Location);
		ALADuckBase* Duck = W.World->SpawnActorDeferred<ALADuckBase>(ALADuckBase::StaticClass(), Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Duck->AutoPossessAI = EAutoPossessAI::Disabled;
		Duck->InitDuck(Type, Lane, 1.f);
		Duck->FinishSpawning(Transform);
		return Duck;
	}
}

#endif
```

- [ ] **Step 2: Tests schreiben**

`Source/LastArrow/Tests/LADuckTests.cpp`:

```cpp
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Combat/LAHealthComponent.h"
#include "Enemies/LAEnemyRegistry.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARegistryTest, "LastArrow.Registry.RegisterAndUnregister",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARegistryTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ULAEnemyRegistry* Registry = W.World->GetSubsystem<ULAEnemyRegistry>();
	TestNotNull(TEXT("Registry existiert"), Registry);
	if (!Registry)
	{
		return false;
	}

	int32 Broadcasts = 0;
	int32 LastCount = -1;
	Registry->OnDuckCountChanged.AddLambda([&](int32 Num) { ++Broadcasts; LastCount = Num; });

	ULADuckTypeData* Type = LATest::MakeDuckType();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* A = LATest::SpawnIdleDuck(W, Type, Lane, FVector(0, 0, 100));
	ALADuckBase* B = LATest::SpawnIdleDuck(W, Type, Lane, FVector(300, 0, 100));
	TestEqual(TEXT("zwei Enten angemeldet"), Registry->GetNumDucks(), 2);
	TestEqual(TEXT("zwei Meldungen"), Broadcasts, 2);

	Registry->Register(A);
	TestEqual(TEXT("keine Doppelten"), Registry->GetNumDucks(), 2);
	TestEqual(TEXT("keine Meldung bei Doppeltem"), Broadcasts, 2);

	B->Destroy();
	TestEqual(TEXT("abgemeldet beim Entfernen"), Registry->GetNumDucks(), 1);
	TestEqual(TEXT("letzte Anzahl"), LastCount, 1);
	TestTrue(TEXT("A ist noch drin"), Registry->GetDucks().Contains(A));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASpawnDuckTest, "LastArrow.Duck.SpawnAppliesTypeData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASpawnDuckTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ULADuckTypeData* Type = LATest::MakeDuckType();
	Type->MaxHealth = 200.f;
	Type->WalkSpeed = 500.f;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);

	ALADuckBase* Duck = ALADuckBase::SpawnDuck(W.World, Type, Lane, 1.5f);
	TestNotNull(TEXT("Ente gespawnt"), Duck);
	if (!Duck)
	{
		return false;
	}
	TestEqual(TEXT("MaxHealth × HealthMultiplier"), Duck->GetHealthComponent()->GetMaxHealth(), 300.f);
	TestEqual(TEXT("voll geheilt"), Duck->GetHealthComponent()->GetHealth(), 300.f);
	TestEqual(TEXT("Tempo"), Duck->GetCharacterMovement()->MaxWalkSpeed, 500.f);
	TestTrue(TEXT("Typdaten"), Duck->GetTypeData() == Type);
	TestTrue(TEXT("Lane"), Duck->GetLane() == Lane);
	TestTrue(TEXT("am Lane-Anfang"), FVector::Dist2D(Duck->GetActorLocation(), FVector::ZeroVector) < 100.f);
	TestEqual(TEXT("in der Registry"), W.World->GetSubsystem<ULAEnemyRegistry>()->GetNumDucks(), 1);

	TestNull(TEXT("ohne Lane kein Spawn"), ALADuckBase::SpawnDuck(W.World, Type, nullptr, 1.f));
	return true;
}

#endif
```

- [ ] **Step 3: Bauen, Fehlschlag prüfen.** Erwartet: fehlende Header `Data/LADuckTypeData.h`, `Enemies/LADuckBase.h`, `Enemies/LAEnemyRegistry.h`.

- [ ] **Step 4: Typdaten schreiben**

`Source/LastArrow/Data/LADuckTypeData.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "LADuckTypeData.generated.h"

class ALADuckBase;
class UStateTree;

/** Werte und Klasse einer Entenart. Eine neue Art braucht nur ein neues Asset (Architektur 2.4, 6.1). */
UCLASS(BlueprintType)
class LASTARROW_API ULADuckTypeData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("DuckType"), GetFName()); }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Duck") TSubclassOf<ALADuckBase> DuckClass;

	/** Verhalten der Ente; Schema "StateTree AI Component". */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Duck") TObjectPtr<UStateTree> StateTree;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1")) float MaxHealth = 100.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "50")) float WalkSpeed = 350.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0")) int32 StealAmount = 25;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0")) float StructureDamage = 10.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.1")) float AttackInterval = 1.f;

	/** Berserker: 4 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0")) float StructureDamageMultiplier = 1.f;

	/** Ab diesem Abstand zum Ziel (Tor oder Kammer) stürmt die Ente los; 0 = nie. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0")) float RushDistance = 0.f;
};
```

- [ ] **Step 5: Registry schreiben**

`Source/LastArrow/Enemies/LAEnemyRegistry.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LAEnemyRegistry.generated.h"

class ALADuckBase;

DECLARE_MULTICAST_DELEGATE_OneParam(FLAOnDuckCountChanged, int32 /*NumDucks*/);

/**
 * Liste der lebenden Enten (Architektur 3.5), ersetzt GetAllActorsOfClass im Hot Path.
 * Enten melden sich auf Server und Clients an: Türme (Server) und HUD (Client) nutzen dieselbe Quelle.
 */
UCLASS()
class LASTARROW_API ULAEnemyRegistry : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(ALADuckBase* Duck);
	void Unregister(ALADuckBase* Duck);

	const TArray<TObjectPtr<ALADuckBase>>& GetDucks() const { return Ducks; }

	UFUNCTION(BlueprintPure, Category = "Enemies") int32 GetNumDucks() const { return Ducks.Num(); }

	FLAOnDuckCountChanged OnDuckCountChanged;

private:
	UPROPERTY(Transient) TArray<TObjectPtr<ALADuckBase>> Ducks;
};
```

`Source/LastArrow/Enemies/LAEnemyRegistry.cpp`:

```cpp
#include "Enemies/LAEnemyRegistry.h"
#include "Enemies/LADuckBase.h"

void ULAEnemyRegistry::Register(ALADuckBase* Duck)
{
	if (Duck && !Ducks.Contains(Duck))
	{
		Ducks.Add(Duck);
		OnDuckCountChanged.Broadcast(Ducks.Num());
	}
}

void ULAEnemyRegistry::Unregister(ALADuckBase* Duck)
{
	if (Ducks.Remove(Duck) > 0)
	{
		OnDuckCountChanged.Broadcast(Ducks.Num());
	}
}
```

- [ ] **Step 6: AIController schreiben**

`Source/LastArrow/Enemies/LADuckAIController.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "LADuckAIController.generated.h"

class UStateTreeAIComponent;

/**
 * Steuert eine Ente, existiert nur auf dem Server. Detour Crowd verteilt die Enten,
 * der StateTree kommt aus den Typdaten der Ente und startet beim Possess.
 */
UCLASS()
class LASTARROW_API ALADuckAIController : public AAIController
{
	GENERATED_BODY()

public:
	ALADuckAIController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UStateTreeAIComponent* GetStateTreeComponent() const { return StateTreeComponent; }

protected:
	virtual void OnPossess(APawn* InPawn) override;

	UPROPERTY(VisibleAnywhere, Category = "AI") TObjectPtr<UStateTreeAIComponent> StateTreeComponent;
};
```

`Source/LastArrow/Enemies/LADuckAIController.cpp`:

```cpp
#include "Enemies/LADuckAIController.h"
#include "LastArrow.h"
#include "Components/StateTreeAIComponent.h"
#include "Data/LADuckTypeData.h"
#include "Enemies/LADuckBase.h"
#include "Navigation/CrowdFollowingComponent.h"
#include "StateTree.h"

ALADuckAIController::ALADuckAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UCrowdFollowingComponent>(TEXT("PathFollowingComponent")))
{
	StateTreeComponent = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTree"));
	StateTreeComponent->SetStartLogicAutomatically(false);   // erst starten, wenn die Ente besessen ist
	BrainComponent = StateTreeComponent;
}

void ALADuckAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	const ALADuckBase* Duck = Cast<ALADuckBase>(InPawn);
	UStateTree* Tree = (Duck && Duck->GetTypeData()) ? Duck->GetTypeData()->StateTree.Get() : nullptr;
	if (!Tree)
	{
		UE_LOG(LogLastArrow, Warning, TEXT("%s: kein StateTree in den Typdaten, Ente bleibt stehen"), *GetNameSafe(InPawn));
		return;
	}
	StateTreeComponent->SetStateTree(Tree);
	StateTreeComponent->StartLogic();
}
```

- [ ] **Step 7: Enten-Grundgerüst schreiben**

`Source/LastArrow/Enemies/LADuckBase.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/LACombatTarget.h"
#include "LADuckBase.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class ULAHealthComponent;
class ULADuckTypeData;
class ALAEnemyLane;

/**
 * Eine Ente. Werte kommen aus ULADuckTypeData, das Verhalten aus dem StateTree des ALADuckAIController (nur Server).
 * Meldet sich auf allen Maschinen in der ULAEnemyRegistry an.
 */
UCLASS()
class LASTARROW_API ALADuckBase : public ACharacter, public ILACombatTarget
{
	GENERATED_BODY()

public:
	ALADuckBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** Nur Server. Spawnt eine Ente am Anfang der Lane und initialisiert sie vor BeginPlay und Possess. */
	static ALADuckBase* SpawnDuck(UWorld* World, const ULADuckTypeData* Type, ALAEnemyLane* InLane, float HealthMultiplier);

	/** Nur Server, vor FinishSpawning. Übernimmt Typwerte, Lane und den HealthMultiplier der Welle. */
	void InitDuck(const ULADuckTypeData* Type, ALAEnemyLane* InLane, float HealthMultiplier);

	// ILACombatTarget
	virtual ULAHealthComponent* GetHealthComponent() const override { return Health; }
	virtual bool IsWeakSpotHit(const FVector& Start, const FVector& End) const override;

	const ULADuckTypeData* GetTypeData() const { return TypeData; }
	ALAEnemyLane* GetLane() const { return Lane; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<UStaticMeshComponent> BodyMesh;
	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<USphereComponent> Head;
	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<UStaticMeshComponent> HeadMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Duck") TObjectPtr<ULAHealthComponent> Health;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Duck") TObjectPtr<const ULADuckTypeData> TypeData;
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Duck") TObjectPtr<ALAEnemyLane> Lane;
};
```

`Source/LastArrow/Enemies/LADuckBase.cpp`:

```cpp
#include "Enemies/LADuckBase.h"
#include "LastArrow.h"
#include "Combat/LAHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/LADuckTypeData.h"
#include "Enemies/LADuckAIController.h"
#include "Enemies/LAEnemyLane.h"
#include "Enemies/LAEnemyRegistry.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

ALADuckBase::ALADuckBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetUpdateFrequency(15.f);   // Architektur 5.5
	AIControllerClass = ALADuckAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Kapsel etwas größer als das Modell: großzügige Trefferzone (Architektur 3.1a)
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(46.f, 80.f);
	Capsule->SetCollisionResponseToChannel(ECC_LA_Projectile, ECR_Overlap);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);   // Ziel-Trace des Bogens trifft die Ente
	Capsule->SetGenerateOverlapEvents(true);
	GetMesh()->SetGenerateOverlapEvents(false);   // Overlaps nur an der Kapsel (Architektur 3.5)

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 540.f, 0.f);
	Movement->MaxWalkSpeed = 350.f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	// Platzhalter wie beim Trainings-Dummy; im Blueprint durch das echte Entenmodell ersetzen
	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(Capsule);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetGenerateOverlapEvents(false);
	BodyMesh->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.1f));
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -25.f));
	if (CylinderMesh.Succeeded())
	{
		BodyMesh->SetStaticMesh(CylinderMesh.Object);
	}

	// Kopf: nur für den Kopftreffer-Trace, kollidiert mit nichts
	Head = CreateDefaultSubobject<USphereComponent>(TEXT("Head"));
	Head->SetupAttachment(Capsule);
	Head->InitSphereRadius(22.f);
	Head->SetRelativeLocation(FVector(0.f, 0.f, 55.f));
	Head->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Head->SetCollisionResponseToAllChannels(ECR_Ignore);
	Head->SetGenerateOverlapEvents(false);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(Head);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh->SetGenerateOverlapEvents(false);
	HeadMesh->SetRelativeScale3D(FVector(0.4f));
	if (SphereMesh.Succeeded())
	{
		HeadMesh->SetStaticMesh(SphereMesh.Object);
	}

	Health = CreateDefaultSubobject<ULAHealthComponent>(TEXT("Health"));
}

ALADuckBase* ALADuckBase::SpawnDuck(UWorld* World, const ULADuckTypeData* Type, ALAEnemyLane* InLane, float HealthMultiplier)
{
	if (!World || !Type || !Type->DuckClass || !InLane || InLane->GetNumPoints() < 2)
	{
		UE_LOG(LogLastArrow, Warning, TEXT("SpawnDuck: Welt, Typdaten, DuckClass oder Lane fehlt"));
		return nullptr;
	}

	const FVector Start = InLane->GetPointLocation(0);
	const FVector Direction = (InLane->GetPointLocation(1) - Start).GetSafeNormal2D();
	const FTransform SpawnTransform(Direction.Rotation(), Start + FVector(0.f, 0.f, 100.f));

	ALADuckBase* Duck = World->SpawnActorDeferred<ALADuckBase>(Type->DuckClass, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Duck)
	{
		return nullptr;
	}
	Duck->InitDuck(Type, InLane, HealthMultiplier);
	Duck->FinishSpawning(SpawnTransform);
	return Duck;
}

void ALADuckBase::InitDuck(const ULADuckTypeData* Type, ALAEnemyLane* InLane, float HealthMultiplier)
{
	if (!HasAuthority() || !Type)
	{
		return;
	}
	TypeData = Type;
	Lane = InLane;
	Health->SetMaxHealth(Type->MaxHealth * FMath::Max(HealthMultiplier, 0.01f), true);
	GetCharacterMovement()->MaxWalkSpeed = Type->WalkSpeed;
}

void ALADuckBase::BeginPlay()
{
	Super::BeginPlay();
	if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
	{
		Registry->Register(this);
	}
}

void ALADuckBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
	{
		Registry->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

bool ALADuckBase::IsWeakSpotHit(const FVector& Start, const FVector& End) const
{
	FHitResult Hit;
	return Head->LineTraceComponent(Hit, Start, End, FCollisionQueryParams(SCENE_QUERY_STAT(DuckHead), false));
}
```

- [ ] **Step 8: Bauen.** Erwartet: `Result: Succeeded`.

- [ ] **Step 9: Tests ausführen** (Filter `LastArrow`). Erwartet: `Registry.RegisterAndUnregister` und `Duck.SpawnAppliesTypeData` grün, alle früheren weiterhin grün. Die Warnung `kein StateTree in den Typdaten` aus dem Spawn-Test ist erwartet.

- [ ] **Step 10: Checkpoint.**

---

### Task 4: Enten-Zustand für die KI – Fortschritt, Tor, Kammer, Beute, Ansturm, Flucht

**Files:**
- Modify: `Source/LastArrow/Enemies/LADuckBase.h`, `.cpp`
- Test: `Source/LastArrow/Tests/LADuckTests.cpp` (Tests anhängen)

**Interfaces:**
- Consumes: `ALAEnemyLane::IsGateBlocking/GetGateAttackDistance/GetLength/GetBlockingStructure`, `ALAGameState::GetVault`, `ALATreasureVault::GetLootZone`, `FLATestWorld::MakeGameState`.
- Produces (alle an `ALADuckBase`): `float GetLaneProgress() const`, `void SetLaneProgress(float)`, `bool IsAtLaneEnd() const`, `bool IsBlockedByStructure() const`, `ALADefenseStructure* GetBlockingStructure() const`, `ALATreasureVault* GetVault() const`, `bool IsInLootZone() const`, `int32 GetStealAmount() const`, `float GetStructureDamagePerHit() const`, `float GetAttackInterval() const`, `void StartLooting()`, `void SetLoot(int32)`, `bool HasLooted() const`, `int32 GetCarriedGold() const`, `void UpdateRush(const FVector& Target)`, `void SetRushing(bool)`, `bool IsRushing() const`, `void Escape()`, `bool HasEscaped() const`.

- [ ] **Step 1: Tests anhängen** (vor dem abschließenden `#endif` in `LADuckTests.cpp`; zusätzlich oben `#include "Castle/LADefenseStructure.h"` und `#include "Castle/LATreasureVault.h"` ergänzen)

```cpp
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckGateQueryTest, "LastArrow.Duck.BlockedByStructure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckGateQueryTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>(FVector(1500, 0, 250));
	Lane->SetBlockingStructure(Gate);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));

	TestFalse(TEXT("am Start nicht blockiert"), Duck->IsBlockedByStructure());
	Duck->SetLaneProgress(1350.f);
	TestTrue(TEXT("am Angriffspunkt blockiert"), Duck->IsBlockedByStructure());
	TestTrue(TEXT("blockierendes Tor"), Duck->GetBlockingStructure() == Gate);
	Gate->DamageStructure(99999.f, nullptr);
	TestFalse(TEXT("nach dem Fall nicht mehr blockiert"), Duck->IsBlockedByStructure());

	TestFalse(TEXT("nicht am Ende"), Duck->IsAtLaneEnd());
	Duck->SetLaneProgress(3000.f);
	TestTrue(TEXT("am Ende"), Duck->IsAtLaneEnd());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckLootZoneTest, "LastArrow.Duck.LootZoneAndLoot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckLootZoneTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* GameState = W.MakeGameState();
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>(FVector(5000, 0, 0));
	GameState->SetVault(Vault);
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));

	TestTrue(TEXT("Kammer über GameState"), Duck->GetVault() == Vault);
	TestFalse(TEXT("weit weg"), Duck->IsInLootZone());
	Duck->SetActorLocation(FVector(5000, 100, 100));
	TestTrue(TEXT("in der LootZone"), Duck->IsInLootZone());

	TestFalse(TEXT("noch nicht geplündert"), Duck->HasLooted());
	Duck->SetLoot(25);
	TestTrue(TEXT("geplündert"), Duck->HasLooted());
	TestEqual(TEXT("trägt 25"), Duck->GetCarriedGold(), 25);

	// Review Focus 3: leere Kammer → 0 Beute, trotzdem geplündert (flieht)
	ALADuckBase* Unlucky = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 300, 100));
	Unlucky->SetLoot(0);
	TestTrue(TEXT("leer geplündert zählt"), Unlucky->HasLooted());
	TestEqual(TEXT("trägt nichts"), Unlucky->GetCarriedGold(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckStatsAndRushTest, "LastArrow.Duck.StatsAndRush",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckStatsAndRushTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);

	ULADuckTypeData* Berserker = LATest::MakeDuckType();
	Berserker->WalkSpeed = 300.f;
	Berserker->RushDistance = 600.f;
	Berserker->StructureDamage = 10.f;
	Berserker->StructureDamageMultiplier = 4.f;
	Berserker->StealAmount = 25;
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, Berserker, Lane, FVector(0, 0, 100));

	TestEqual(TEXT("Schaden je Schlag"), Duck->GetStructureDamagePerHit(), 40.f);
	TestEqual(TEXT("Beute"), Duck->GetStealAmount(), 25);
	TestEqual(TEXT("Intervall"), Duck->GetAttackInterval(), 1.f);

	Duck->UpdateRush(FVector(1000, 0, 100));
	TestFalse(TEXT("weit weg: kein Ansturm"), Duck->IsRushing());
	TestEqual(TEXT("normales Tempo"), Duck->GetCharacterMovement()->MaxWalkSpeed, 300.f);
	Duck->UpdateRush(FVector(500, 0, 100));
	TestTrue(TEXT("nah: Ansturm"), Duck->IsRushing());
	TestEqual(TEXT("1,8-faches Tempo"), Duck->GetCharacterMovement()->MaxWalkSpeed, 540.f, 0.1f);
	Duck->SetRushing(false);
	TestEqual(TEXT("zurück auf normal"), Duck->GetCharacterMovement()->MaxWalkSpeed, 300.f);

	ALADuckBase* Standard = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 300, 100));
	Standard->UpdateRush(FVector(10, 300, 100));
	TestFalse(TEXT("ohne RushDistance nie"), Standard->IsRushing());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckEscapeTest, "LastArrow.Duck.EscapeRemovesDuck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckEscapeTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));
	Duck->SetLoot(25);
	Duck->Escape();
	TestTrue(TEXT("entkommen"), Duck->HasEscaped());
	W.Tick(0.3f);
	TestFalse(TEXT("danach entfernt"), IsValid(Duck));
	TestEqual(TEXT("aus der Registry"), W.World->GetSubsystem<ULAEnemyRegistry>()->GetNumDucks(), 0);
	return true;
}
```

- [ ] **Step 2: Bauen, Fehlschlag prüfen.** Erwartet: Compilerfehler `'IsBlockedByStructure': is not a member of 'ALADuckBase'` (und weitere).

- [ ] **Step 3: Header erweitern**

In `LADuckBase.h` die Forward-Deklarationen ergänzen:

```cpp
class ALADefenseStructure;
class ALATreasureVault;
```

Im `public`-Abschnitt nach `ALAEnemyLane* GetLane() const { return Lane; }` einfügen:

```cpp
	// Zustand für den StateTree; die Conditions lesen nur, die Tasks schreiben

	float GetLaneProgress() const { return LaneProgress; }
	void SetLaneProgress(float Distance) { LaneProgress = Distance; }
	bool IsAtLaneEnd() const;

	/** Steht die Ente am Angriffspunkt vor dem Tor ihrer Lane, und steht das Tor noch? */
	bool IsBlockedByStructure() const;
	ALADefenseStructure* GetBlockingStructure() const;

	ALATreasureVault* GetVault() const;
	bool IsInLootZone() const;

	int32 GetStealAmount() const;
	float GetStructureDamagePerHit() const;
	float GetAttackInterval() const;

	/** Nur Server. Startet das Plündern; die Animation läuft über BP_OnStartLooting auf allen Maschinen. */
	void StartLooting();

	/** Nur Server. Beute nach dem Plündern, auch 0, wenn die Kammer leer war. Danach flieht die Ente. */
	void SetLoot(int32 Gold);
	bool HasLooted() const { return bHasLooted; }
	UFUNCTION(BlueprintPure, Category = "Duck") int32 GetCarriedGold() const { return CarriedGold; }

	/** Ansturm (Berserker): schneller, solange das Ziel näher als RushDistance ist. */
	void UpdateRush(const FVector& Target);
	void SetRushing(bool bNewRushing);
	bool IsRushing() const { return bRushing; }

	/** Nur Server. Die Ente hat mit der Beute den Rand erreicht: Sie verschwindet, das Gold ist verloren. */
	void Escape();
	bool HasEscaped() const { return bEscaped; }
```

Im `protected`-Abschnitt nach `virtual void EndPlay(...) override;` einfügen:

```cpp
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
```

und nach der Zeile mit `Health` einfügen:

```cpp
	/** Goldsack als Markierung für Beuteträger (Architektur 3.3). */
	UPROPERTY(VisibleAnywhere, Category = "Duck") TObjectPtr<UStaticMeshComponent> SackMesh;

	UPROPERTY(EditDefaultsOnly, Category = "Duck", meta = (ClampMin = "1")) float RushSpeedMultiplier = 1.8f;

	UPROPERTY(ReplicatedUsing = OnRep_CarriedGold, BlueprintReadOnly, Category = "Duck") int32 CarriedGold = 0;

	UFUNCTION(BlueprintImplementableEvent, Category = "Duck") void BP_OnStartLooting();
	UFUNCTION(BlueprintImplementableEvent, Category = "Duck") void BP_OnCarryingChanged(int32 NewCarriedGold);
```

Am Klassenende einen `private`-Abschnitt anfügen:

```cpp
private:
	UFUNCTION() void OnRep_CarriedGold();
	UFUNCTION(NetMulticast, Unreliable) void Multicast_StartLooting();
	void UpdateSackVisuals();

	float LaneProgress = 0.f;
	bool bHasLooted = false;
	bool bRushing = false;
	bool bEscaped = false;
```

- [ ] **Step 4: Implementierung ergänzen**

In `LADuckBase.cpp` diese Includes ergänzen:

```cpp
#include "Castle/LADefenseStructure.h"
#include "Castle/LATreasureVault.h"
#include "Components/BoxComponent.h"
#include "Core/LAGameState.h"
#include "Net/UnrealNetwork.h"
```

Im Konstruktor nach dem `HeadMesh`-Block einfügen:

```cpp
	SackMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SackMesh"));
	SackMesh->SetupAttachment(Capsule);
	SackMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SackMesh->SetGenerateOverlapEvents(false);
	SackMesh->SetRelativeLocation(FVector(-35.f, 0.f, 30.f));
	SackMesh->SetRelativeScale3D(FVector(0.35f));
	SackMesh->SetVisibility(false);
	if (SphereMesh.Succeeded())
	{
		SackMesh->SetStaticMesh(SphereMesh.Object);
	}
```

Am Dateiende anfügen:

```cpp
void ALADuckBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALADuckBase, CarriedGold);
}

bool ALADuckBase::IsAtLaneEnd() const
{
	return Lane && LaneProgress >= Lane->GetLength() - 1.f;
}

bool ALADuckBase::IsBlockedByStructure() const
{
	return Lane && Lane->IsGateBlocking() && LaneProgress >= Lane->GetGateAttackDistance() - 1.f;
}

ALADefenseStructure* ALADuckBase::GetBlockingStructure() const
{
	return Lane ? Lane->GetBlockingStructure() : nullptr;
}

ALATreasureVault* ALADuckBase::GetVault() const
{
	const ALAGameState* GameState = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	return GameState ? GameState->GetVault() : nullptr;
}

bool ALADuckBase::IsInLootZone() const
{
	const ALATreasureVault* Vault = GetVault();
	const UBoxComponent* Zone = Vault ? Vault->GetLootZone() : nullptr;
	if (!Zone)
	{
		return false;
	}
	const FVector Local = Zone->GetComponentTransform().InverseTransformPosition(GetActorLocation());
	const FVector Extent = Zone->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

int32 ALADuckBase::GetStealAmount() const
{
	return TypeData ? TypeData->StealAmount : 0;
}

float ALADuckBase::GetStructureDamagePerHit() const
{
	return TypeData ? TypeData->StructureDamage * TypeData->StructureDamageMultiplier : 0.f;
}

float ALADuckBase::GetAttackInterval() const
{
	return TypeData ? TypeData->AttackInterval : 1.f;
}

void ALADuckBase::StartLooting()
{
	if (HasAuthority())
	{
		Multicast_StartLooting();
	}
}

void ALADuckBase::Multicast_StartLooting_Implementation()
{
	BP_OnStartLooting();
}

void ALADuckBase::SetLoot(int32 Gold)
{
	if (!HasAuthority())
	{
		return;
	}
	bHasLooted = true;
	CarriedGold = FMath::Max(0, Gold);
	UpdateSackVisuals();
	BP_OnCarryingChanged(CarriedGold);
}

void ALADuckBase::OnRep_CarriedGold()
{
	UpdateSackVisuals();
	BP_OnCarryingChanged(CarriedGold);
}

void ALADuckBase::UpdateSackVisuals()
{
	SackMesh->SetVisibility(CarriedGold > 0);
}

void ALADuckBase::UpdateRush(const FVector& Target)
{
	const float RushDistance = TypeData ? TypeData->RushDistance : 0.f;
	SetRushing(RushDistance > 0.f && FVector::Dist2D(GetActorLocation(), Target) < RushDistance);
}

void ALADuckBase::SetRushing(bool bNewRushing)
{
	if (bRushing == bNewRushing)
	{
		return;
	}
	bRushing = bNewRushing;
	const float BaseSpeed = TypeData ? TypeData->WalkSpeed : 350.f;
	GetCharacterMovement()->MaxWalkSpeed = bRushing ? BaseSpeed * RushSpeedMultiplier : BaseSpeed;
}

void ALADuckBase::Escape()
{
	if (!HasAuthority() || bEscaped)
	{
		return;
	}
	bEscaped = true;
	UE_LOG(LogLastArrow, Log, TEXT("%s entkommt mit %d Gold"), *GetName(), CarriedGold);

	// Nicht sofort zerstören: Escape läuft mitten im StateTree-Tick des eigenen Controllers
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetLifeSpan(0.1f);
}
```

- [ ] **Step 5: Bauen.** Erwartet: `Result: Succeeded`.

- [ ] **Step 6: Tests ausführen** (Filter `LastArrow`). Erwartet: 4 neue Duck-Tests grün, alle früheren grün.

- [ ] **Step 7: Checkpoint.**

---

### Task 5: GoldPile und Tod der Ente

**Files:**
- Create: `Source/LastArrow/Castle/LAGoldPile.h`, `.cpp`
- Modify: `Source/LastArrow/Enemies/LADuckBase.h`, `.cpp`
- Test: `Source/LastArrow/Tests/LAGoldPileTests.cpp`

**Interfaces:**
- Consumes: `ALATreasureVault::AddGold/StealGold/GetGold`, `ALADuckBase::GetVault/SetLoot/GetCarriedGold`, `ULAEnemyRegistry`.
- Produces: `ALAGoldPile`: `void InitPile(int32 InAmount, ALATreasureVault* InVault)`, `int32 GetAmount() const`. `ALADuckBase`: `bool IsDying() const`; beim Tod (Server) GoldPile mit der Beute, StateTree gestoppt, `SetLifeSpan(CorpseLifetime)`.

- [ ] **Step 1: Tests schreiben**

`Source/LastArrow/Tests/LAGoldPileTests.cpp`:

```cpp
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Castle/LAGoldPile.h"
#include "Castle/LATreasureVault.h"
#include "Combat/LAHealthComponent.h"
#include "Enemies/LAEnemyRegistry.h"
#include "EngineUtils.h"

namespace
{
	int32 CountPiles(UWorld* World, int32* OutAmount = nullptr)
	{
		int32 Count = 0;
		for (TActorIterator<ALAGoldPile> It(World); It; ++It)
		{
			if (IsValid(*It))
			{
				++Count;
				if (OutAmount)
				{
					*OutAmount = It->GetAmount();
				}
			}
		}
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGoldPileReturnTest, "LastArrow.GoldPile.ReturnsGoldToVault",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGoldPileReturnTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	Vault->StealGold(100);
	ALAGoldPile* Pile = W.Spawn<ALAGoldPile>(FVector(600, 0, 100));
	Pile->InitPile(100, Vault);
	const TWeakObjectPtr<ALAGoldPile> WeakPile = Pile;

	W.Tick(0.5f);
	TestTrue(TEXT("wartet erst"), Pile->GetActorLocation().Equals(FVector(600, 0, 100), 1.f));
	TestEqual(TEXT("noch nicht zurück"), Vault->GetGold(), 900);

	W.Tick(2.5f);
	TestEqual(TEXT("Gold zurück"), Vault->GetGold(), 1000);
	TestFalse(TEXT("Pile verschwunden"), WeakPile.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGoldPileEmptyVaultTest, "LastArrow.GoldPile.EmptyVaultStaysEmpty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGoldPileEmptyVaultTest::RunTest(const FString& Parameters)
{
	// Review Focus 5: Der Run ist vorbei, zurückgeholte Beute ändert nichts mehr
	FLATestWorld W;
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>();
	Vault->StealGold(5000);
	ALAGoldPile* Pile = W.Spawn<ALAGoldPile>(FVector(300, 0, 100));
	Pile->InitPile(50, Vault);
	const TWeakObjectPtr<ALAGoldPile> WeakPile = Pile;
	W.Tick(3.f);
	TestEqual(TEXT("bleibt leer"), Vault->GetGold(), 0);
	TestFalse(TEXT("Pile trotzdem weg"), WeakPile.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLACarrierDropTest, "LastArrow.GoldPile.DeadCarrierDropsOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLACarrierDropTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* GameState = W.MakeGameState();
	ALATreasureVault* Vault = W.Spawn<ALATreasureVault>(FVector(5000, 0, 0));
	GameState->SetVault(Vault);
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));
	Duck->SetLoot(25);

	Duck->GetHealthComponent()->ApplyDamage(9999.f, nullptr, nullptr);
	TestTrue(TEXT("stirbt"), Duck->IsDying());
	int32 Amount = 0;
	TestEqual(TEXT("ein Pile"), CountPiles(W.World, &Amount), 1);
	TestEqual(TEXT("mit der Beute"), Amount, 25);
	TestEqual(TEXT("Sack ist leer"), Duck->GetCarriedGold(), 0);
	TestEqual(TEXT("aus der Registry"), W.World->GetSubsystem<ULAEnemyRegistry>()->GetNumDucks(), 0);

	// Review Focus 4: Schaden nach dem Tod erzeugt keinen zweiten Pile
	Duck->GetHealthComponent()->ApplyDamage(9999.f, nullptr, nullptr);
	TestEqual(TEXT("immer noch ein Pile"), CountPiles(W.World), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAEmptyHandedDropTest, "LastArrow.GoldPile.EmptyHandedDropsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAEmptyHandedDropTest::RunTest(const FString& Parameters)
{
	// Review Focus 3: Ente aus leerer Kammer lässt nichts fallen
	FLATestWorld W;
	ALAGameState* GameState = W.MakeGameState();
	GameState->SetVault(W.Spawn<ALATreasureVault>(FVector(5000, 0, 0)));
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));
	Duck->SetLoot(0);
	Duck->GetHealthComponent()->ApplyDamage(9999.f, nullptr, nullptr);
	TestEqual(TEXT("kein Pile"), CountPiles(W.World), 0);
	return true;
}

#endif
```

- [ ] **Step 2: Bauen, Fehlschlag prüfen.** Erwartet: fehlender Header `Castle/LAGoldPile.h`.

- [ ] **Step 3: GoldPile schreiben**

`Source/LastArrow/Castle/LAGoldPile.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAGoldPile.generated.h"

class UStaticMeshComponent;
class ALATreasureVault;

/**
 * Beute eines getöteten Trägers. Liegt kurz, fliegt dann zur Schatzkammer und bringt das Gold zurück (Architektur 3.3).
 * Bewegt sich nur auf dem Server; Clients sehen die Bewegung über die Replikation.
 */
UCLASS()
class LASTARROW_API ALAGoldPile : public AActor
{
	GENERATED_BODY()

public:
	ALAGoldPile();

	virtual void Tick(float DeltaSeconds) override;

	/** Nur Server, direkt nach dem Spawn. */
	void InitPile(int32 InAmount, ALATreasureVault* InVault);

	UFUNCTION(BlueprintPure, Category = "GoldPile") int32 GetAmount() const { return Amount; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "GoldPile") TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditDefaultsOnly, Category = "GoldPile", meta = (ClampMin = "0")) float LaunchDelay = 1.f;
	UPROPERTY(EditDefaultsOnly, Category = "GoldPile", meta = (ClampMin = "1")) float FlySpeed = 900.f;
	UPROPERTY(EditDefaultsOnly, Category = "GoldPile", meta = (ClampMin = "1")) float ArriveDistance = 60.f;

	UFUNCTION(BlueprintImplementableEvent, Category = "GoldPile") void BP_OnArrived();

private:
	UPROPERTY() TObjectPtr<ALATreasureVault> Vault;

	int32 Amount = 0;
	float Age = 0.f;
};
```

`Source/LastArrow/Castle/LAGoldPile.cpp`:

```cpp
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
```

- [ ] **Step 4: Tod in `ALADuckBase` ergänzen**

`LADuckBase.h`: Forward-Deklaration `class ALAGoldPile;` ergänzen. Im `public`-Abschnitt nach `HasEscaped()`:

```cpp
	UFUNCTION(BlueprintPure, Category = "Duck") bool IsDying() const { return bDying; }
```

Im `protected`-Abschnitt nach `BP_OnCarryingChanged`:

```cpp
	UPROPERTY(EditDefaultsOnly, Category = "Duck") TSubclassOf<ALAGoldPile> GoldPileClass;
	UPROPERTY(EditDefaultsOnly, Category = "Duck", meta = (ClampMin = "0.1")) float CorpseLifetime = 2.f;

	UPROPERTY(ReplicatedUsing = OnRep_Dying, BlueprintReadOnly, Category = "Duck") bool bDying = false;

	UFUNCTION(BlueprintImplementableEvent, Category = "Duck") void BP_OnDied();
```

Im `private`-Abschnitt:

```cpp
	UFUNCTION() void HandleDied(ULAHealthComponent* HealthComp, AController* Killer);
	UFUNCTION() void OnRep_Dying();
	/** Ausblenden und Kollision aus. Läuft auf Server und Clients, mehrfacher Aufruf ist harmlos. */
	void ApplyDyingVisuals();
	/** Nur Server. Lässt die Beute als GoldPile fallen. */
	void DropLoot();
```

`LADuckBase.cpp`: Includes ergänzen:

```cpp
#include "AIController.h"
#include "BrainComponent.h"
#include "Castle/LAGoldPile.h"
```

Im Konstruktor am Ende:

```cpp
	GoldPileClass = ALAGoldPile::StaticClass();
```

In `BeginPlay` nach `Super::BeginPlay();`:

```cpp
	Health->OnDied.AddDynamic(this, &ALADuckBase::HandleDied);
```

In `GetLifetimeReplicatedProps` ergänzen:

```cpp
	DOREPLIFETIME(ALADuckBase, bDying);
```

Am Dateiende:

```cpp
void ALADuckBase::HandleDied(ULAHealthComponent*, AController*)
{
	ApplyDyingVisuals();
	if (ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>())
	{
		Registry->Unregister(this);   // tote Enten sind keine Ziele mehr, auch wenn der Actor noch kurz existiert
	}
	BP_OnDied();

	if (!HasAuthority())
	{
		return;
	}
	bDying = true;
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		if (UBrainComponent* Brain = AI->GetBrainComponent())
		{
			Brain->StopLogic(TEXT("Ente tot"));
		}
		AI->StopMovement();
	}
	GetCharacterMovement()->DisableMovement();
	DropLoot();
	SetLifeSpan(CorpseLifetime);
}

void ALADuckBase::OnRep_Dying()
{
	if (bDying)
	{
		ApplyDyingVisuals();   // für Spieler, die die Ente erst nach dem Tod sehen
	}
}

void ALADuckBase::ApplyDyingVisuals()
{
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetVisibility(false);
	HeadMesh->SetVisibility(false);
	SackMesh->SetVisibility(false);
}

void ALADuckBase::DropLoot()
{
	ALATreasureVault* Vault = GetVault();
	if (CarriedGold <= 0 || !Vault)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* PileClass = GoldPileClass ? GoldPileClass.Get() : ALAGoldPile::StaticClass();
	if (ALAGoldPile* Pile = GetWorld()->SpawnActor<ALAGoldPile>(PileClass, GetActorLocation(), FRotator::ZeroRotator, Params))
	{
		Pile->InitPile(CarriedGold, Vault);
	}
	CarriedGold = 0;
}
```

(`UpdateSackVisuals` wird hier bewusst nicht aufgerufen, `ApplyDyingVisuals` hat den Sack schon ausgeblendet.)

- [ ] **Step 5: Bauen.** Erwartet: `Result: Succeeded`.

- [ ] **Step 6: Tests ausführen** (Filter `LastArrow`). Erwartet: 4 GoldPile-Tests grün, alle früheren grün.

- [ ] **Step 7: Checkpoint.**

---

### Task 6: StateTree-Bausteine – Bewegung, Conditions, Tasks

**Files:**
- Create: `Source/LastArrow/Enemies/StateTree/LADuckMovement.h`, `.cpp`
- Create: `Source/LastArrow/Enemies/StateTree/LADuckConditions.h`, `.cpp`
- Create: `Source/LastArrow/Enemies/StateTree/LADuckTasks.h`, `.cpp`
- Test: `Source/LastArrow/Tests/LAMovementTests.cpp`

**Interfaces:**
- Consumes: alles aus Task 2–5 an `ALADuckBase` und `ALAEnemyLane`; `ALADefenseStructure::DamageStructure`; `ALATreasureVault::StealGold/GetLootZone`.
- Produces:
  - `namespace LADuckMovement`: `enum class EResult { Moving, Reached, Failed }`, `RetryDelay = 0.5f`, `PointReachRadius = 150.f`, `bool PickForwardTarget(const ALADuckBase&, FVector& OutLocation, float& OutDistance, bool& bOutIsGate)`, `bool PickBackwardTarget(const ALADuckBase&, FVector& OutLocation, float& OutDistance)`, `bool Start(AAIController&, const FVector& Target)`, `EResult Poll(const AAIController&, const FVector& Target, float ReachRadius)`.
  - StateTree-Knoten (im Editor unter Kategorie „LastArrow“): Conditions `DD Has Looted`, `DD Is In Loot Zone`, `DD Is At Lane End`, `DD Is Blocked By Structure`; Tasks `DD Follow Lane`, `DD Attack Structure`, `DD Push To Vault`, `DD Steal Gold`, `DD Escape`. Context-Felder heißen `Actor` (`ALADuckBase`) und `AIController` (`AAIController`).

- [ ] **Step 1: Tests schreiben**

`Source/LastArrow/Tests/LAMovementTests.cpp`:

```cpp
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "AIController.h"
#include "Castle/LADefenseStructure.h"
#include "Enemies/StateTree/LADuckMovement.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAForwardTargetTest, "LastArrow.Movement.ForwardTargetStopsAtGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAForwardTargetTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>(FVector(1500, 0, 250));
	Lane->SetBlockingStructure(Gate);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(0, 0, 100));

	FVector Location;
	float Distance = 0.f;
	bool bGate = false;

	TestTrue(TEXT("vom Start"), LADuckMovement::PickForwardTarget(*Duck, Location, Distance, bGate));
	TestEqual(TEXT("erst Punkt 1"), Distance, 1000.f, 1.f);
	TestFalse(TEXT("noch nicht das Tor"), bGate);

	Duck->SetLaneProgress(1000.f);
	TestTrue(TEXT("ab Punkt 1"), LADuckMovement::PickForwardTarget(*Duck, Location, Distance, bGate));
	TestTrue(TEXT("jetzt das Tor"), bGate);
	TestEqual(TEXT("Angriffspunkt"), Distance, 1350.f, 1.f);

	// Review Focus 2: gefallenes Tor wird übersprungen
	Duck->SetLaneProgress(1350.f);
	Gate->DamageStructure(99999.f, nullptr);
	TestTrue(TEXT("nach dem Fall"), LADuckMovement::PickForwardTarget(*Duck, Location, Distance, bGate));
	TestFalse(TEXT("kein Tor-Ziel mehr"), bGate);
	TestEqual(TEXT("Punkt 2"), Distance, 2000.f, 1.f);

	Duck->SetLaneProgress(3000.f);
	TestFalse(TEXT("am Ende kein Ziel"), LADuckMovement::PickForwardTarget(*Duck, Location, Distance, bGate));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABackwardTargetTest, "LastArrow.Movement.BackwardTargetToSpawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABackwardTargetTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(3000, 0, 100));
	FVector Location;
	float Distance = 0.f;

	Duck->SetLaneProgress(3000.f);
	TestTrue(TEXT("vom Ende"), LADuckMovement::PickBackwardTarget(*Duck, Location, Distance));
	TestEqual(TEXT("Punkt 2"), Distance, 2000.f, 1.f);
	Duck->SetLaneProgress(0.f);
	TestFalse(TEXT("am Spawn kein Ziel"), LADuckMovement::PickBackwardTarget(*Duck, Location, Distance));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAPollReachTest, "LastArrow.Movement.PollReachedWithinRadius",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAPollReachTest::RunTest(const FString& Parameters)
{
	// Review Focus 1: im Gedränge zählt "nah genug" als angekommen
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, LATest::MakeDuckType(), Lane, FVector(1000, 0, 100));
	AAIController* Controller = W.Spawn<AAIController>();
	Controller->Possess(Duck);

	TestTrue(TEXT("350 uu weg, Radius 400"),
		LADuckMovement::Poll(*Controller, FVector(1350, 0, 0), 400.f) == LADuckMovement::EResult::Reached);
	TestTrue(TEXT("350 uu weg, Radius 150, steht"),
		LADuckMovement::Poll(*Controller, FVector(1350, 0, 0), 150.f) == LADuckMovement::EResult::Failed);
	return true;
}

#endif
```

- [ ] **Step 2: Bauen, Fehlschlag prüfen.** Erwartet: fehlender Header `Enemies/StateTree/LADuckMovement.h`.

- [ ] **Step 3: Bewegungshilfe schreiben**

`Source/LastArrow/Enemies/StateTree/LADuckMovement.h`:

```cpp
#pragma once

#include "CoreMinimal.h"

class AAIController;
class ALADuckBase;

/** Gemeinsame Hilfen der Enten-Tasks: Ziel auf der Lane wählen, MoveTo starten, Ankunft über den Abstand prüfen. */
namespace LADuckMovement
{
	enum class EResult : uint8
	{
		Moving,
		Reached,
		Failed
	};

	/** Wartezeit, bevor ein gescheitertes MoveTo neu versucht wird. */
	constexpr float RetryDelay = 0.5f;

	/** Ab diesem Abstand gilt ein Lane-Punkt als erreicht. */
	constexpr float PointReachRadius = 150.f;

	/** Nächstes Ziel vorwärts: Lane-Punkt oder Angriffspunkt vor einem stehenden Tor. false = Lane-Ende erreicht. */
	LASTARROW_API bool PickForwardTarget(const ALADuckBase& Duck, FVector& OutLocation, float& OutDistance, bool& bOutIsGate);

	/** Nächstes Ziel rückwärts Richtung Spawn. false = Spawn erreicht. */
	LASTARROW_API bool PickBackwardTarget(const ALADuckBase& Duck, FVector& OutLocation, float& OutDistance);

	/** Startet MoveTo (mit Pfadsuche, Ziel aufs NavMesh projiziert, Teilpfade erlaubt). false = sofort gescheitert. */
	LASTARROW_API bool Start(AAIController& Controller, const FVector& Target);

	/** Reached, sobald die Ente höchstens ReachRadius (2D) entfernt ist; Failed, wenn sie vorher stehen bleibt. */
	LASTARROW_API EResult Poll(const AAIController& Controller, const FVector& Target, float ReachRadius);
}
```

`Source/LastArrow/Enemies/StateTree/LADuckMovement.cpp`:

```cpp
#include "Enemies/StateTree/LADuckMovement.h"
#include "AIController.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyLane.h"
#include "Navigation/PathFollowingComponent.h"

bool LADuckMovement::PickForwardTarget(const ALADuckBase& Duck, FVector& OutLocation, float& OutDistance, bool& bOutIsGate)
{
	const ALAEnemyLane* Lane = Duck.GetLane();
	if (!Lane)
	{
		return false;
	}
	const float Progress = Duck.GetLaneProgress();
	const int32 Next = Lane->FindNextPointIndex(Progress);
	const float AttackDistance = Lane->GetGateAttackDistance();

	if (Lane->IsGateBlocking() && Progress < AttackDistance - 1.f
		&& (Next == INDEX_NONE || Lane->GetPointDistance(Next) >= AttackDistance))
	{
		OutLocation = Lane->GetGateAttackLocation();
		OutDistance = AttackDistance;
		bOutIsGate = true;
		return true;
	}
	if (Next == INDEX_NONE)
	{
		return false;
	}
	OutLocation = Lane->GetPointLocation(Next);
	OutDistance = Lane->GetPointDistance(Next);
	bOutIsGate = false;
	return true;
}

bool LADuckMovement::PickBackwardTarget(const ALADuckBase& Duck, FVector& OutLocation, float& OutDistance)
{
	const ALAEnemyLane* Lane = Duck.GetLane();
	const int32 Prev = Lane ? Lane->FindPrevPointIndex(Duck.GetLaneProgress()) : INDEX_NONE;
	if (Prev == INDEX_NONE)
	{
		return false;
	}
	OutLocation = Lane->GetPointLocation(Prev);
	OutDistance = Lane->GetPointDistance(Prev);
	return true;
}

bool LADuckMovement::Start(AAIController& Controller, const FVector& Target)
{
	const EPathFollowingRequestResult::Type Result = Controller.MoveToLocation(Target, /*AcceptanceRadius*/ 50.f,
		/*bStopOnOverlap*/ true, /*bUsePathfinding*/ true, /*bProjectDestinationToNavigation*/ true,
		/*bCanStrafe*/ false, /*FilterClass*/ nullptr, /*bAllowPartialPath*/ true);
	return Result != EPathFollowingRequestResult::Failed;
}

LADuckMovement::EResult LADuckMovement::Poll(const AAIController& Controller, const FVector& Target, float ReachRadius)
{
	const APawn* Pawn = Controller.GetPawn();
	if (!Pawn)
	{
		return EResult::Failed;
	}
	if (FVector::Dist2D(Pawn->GetActorLocation(), Target) <= ReachRadius)
	{
		return EResult::Reached;
	}
	return Controller.GetMoveStatus() == EPathFollowingStatus::Idle ? EResult::Failed : EResult::Moving;
}
```

- [ ] **Step 4: Bauen und Tests ausführen** (Filter `LastArrow.Movement`). Erwartet: 3 × `Result={Success}`.

- [ ] **Step 5: Conditions schreiben**

`Source/LastArrow/Enemies/StateTree/LADuckConditions.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "StateTreeConditionBase.h"
#include "LADuckConditions.generated.h"

class ALADuckBase;

USTRUCT()
struct LASTARROW_API FLADuckConditionInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ALADuckBase> Actor = nullptr;
};

/** Hat die Ente schon geplündert (auch mit leerer Beute)? Dann flieht sie. */
USTRUCT(meta = (DisplayName = "DD Has Looted", Category = "LastArrow"))
struct LASTARROW_API FLACondition_HasLooted : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FLADuckConditionInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

/** Steht die Ente in der LootZone der Schatzkammer? */
USTRUCT(meta = (DisplayName = "DD Is In Loot Zone", Category = "LastArrow"))
struct LASTARROW_API FLACondition_IsInLootZone : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FLADuckConditionInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

/** Hat die Ente das Ende ihrer Lane erreicht (im Innenhof bei der Kammer)? */
USTRUCT(meta = (DisplayName = "DD Is At Lane End", Category = "LastArrow"))
struct LASTARROW_API FLACondition_IsAtLaneEnd : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FLADuckConditionInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

/** Steht die Ente vor einem Tor, das noch nicht gefallen ist? */
USTRUCT(meta = (DisplayName = "DD Is Blocked By Structure", Category = "LastArrow"))
struct LASTARROW_API FLACondition_IsBlockedByStructure : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FLADuckConditionInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};
```

`Source/LastArrow/Enemies/StateTree/LADuckConditions.cpp`:

```cpp
#include "Enemies/StateTree/LADuckConditions.h"
#include "Enemies/LADuckBase.h"
#include "StateTreeExecutionContext.h"

bool FLACondition_HasLooted::TestCondition(FStateTreeExecutionContext& Context) const
{
	const ALADuckBase* Duck = Context.GetInstanceData(*this).Actor;
	return Duck && Duck->HasLooted();
}

bool FLACondition_IsInLootZone::TestCondition(FStateTreeExecutionContext& Context) const
{
	const ALADuckBase* Duck = Context.GetInstanceData(*this).Actor;
	return Duck && Duck->IsInLootZone();
}

bool FLACondition_IsAtLaneEnd::TestCondition(FStateTreeExecutionContext& Context) const
{
	const ALADuckBase* Duck = Context.GetInstanceData(*this).Actor;
	return Duck && Duck->IsAtLaneEnd();
}

bool FLACondition_IsBlockedByStructure::TestCondition(FStateTreeExecutionContext& Context) const
{
	const ALADuckBase* Duck = Context.GetInstanceData(*this).Actor;
	return Duck && Duck->IsBlockedByStructure();
}
```

- [ ] **Step 6: Tasks schreiben**

`Source/LastArrow/Enemies/StateTree/LADuckTasks.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "LADuckTasks.generated.h"

class AAIController;
class ALADuckBase;

/** Gemeinsame Instanzdaten für Bewegung entlang der Lane (vorwärts und rückwärts). */
USTRUCT()
struct LASTARROW_API FLALaneWalkInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ALADuckBase> Actor = nullptr;
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AAIController> AIController = nullptr;

	FVector TargetLocation = FVector::ZeroVector;
	float TargetDistance = 0.f;
	bool bTargetIsGate = false;
	float RetryIn = 0.f;
	bool bWarnedMoveFailure = false;
};

/** Läuft die Lane ab dem Fortschritt der Ente entlang; endet am Angriffspunkt vor einem stehenden Tor oder am Lane-Ende. */
USTRUCT(meta = (DisplayName = "DD Follow Lane", Category = "LastArrow"))
struct LASTARROW_API FLATask_FollowLane : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FLALaneWalkInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

/** Läuft mit der Beute die Lane rückwärts zum Spawn; dort verschwindet die Ente. */
USTRUCT(meta = (DisplayName = "DD Escape", Category = "LastArrow"))
struct LASTARROW_API FLATask_Escape : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FLALaneWalkInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct LASTARROW_API FLAAttackStructureInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ALADuckBase> Actor = nullptr;
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AAIController> AIController = nullptr;

	float TimeToNextHit = 0.f;
};

/** Schlägt im Takt der Typdaten auf das Tor ein, bis es fällt. */
USTRUCT(meta = (DisplayName = "DD Attack Structure", Category = "LastArrow"))
struct LASTARROW_API FLATask_AttackStructure : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FLAAttackStructureInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};

USTRUCT()
struct LASTARROW_API FLAPushToVaultInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ALADuckBase> Actor = nullptr;
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AAIController> AIController = nullptr;

	FVector TargetLocation = FVector::ZeroVector;
	float RetryIn = 0.f;
	bool bWarnedMoveFailure = false;
};

/** Läuft vom Lane-Ende in die LootZone der Schatzkammer. */
USTRUCT(meta = (DisplayName = "DD Push To Vault", Category = "LastArrow"))
struct LASTARROW_API FLATask_PushToVault : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FLAPushToVaultInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct LASTARROW_API FLAStealGoldInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<ALADuckBase> Actor = nullptr;
	UPROPERTY(EditAnywhere, Category = "Context") TObjectPtr<AAIController> AIController = nullptr;

	/** Dauer des Plünderns in Sekunden (Architektur 3.3). */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (ClampMin = "0")) float LootDuration = 1.5f;

	float Elapsed = 0.f;
};

/** Plündert die Schatzkammer: wartet LootDuration, nimmt dann StealAmount mit. */
USTRUCT(meta = (DisplayName = "DD Steal Gold", Category = "LastArrow"))
struct LASTARROW_API FLATask_StealGold : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FLAStealGoldInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
};
```

`Source/LastArrow/Enemies/StateTree/LADuckTasks.cpp`:

```cpp
#include "Enemies/StateTree/LADuckTasks.h"
#include "LastArrow.h"
#include "AIController.h"
#include "Castle/LADefenseStructure.h"
#include "Castle/LATreasureVault.h"
#include "Components/BoxComponent.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyLane.h"
#include "Enemies/StateTree/LADuckMovement.h"
#include "StateTreeExecutionContext.h"

namespace
{
	/** MoveTo starten; scheitert es sofort, nach RetryDelay neu versuchen. */
	void StartMove(AAIController& Controller, const FVector& Target, float& RetryIn)
	{
		RetryIn = LADuckMovement::Start(Controller, Target) ? 0.f : LADuckMovement::RetryDelay;
	}

	/** Wartezeit nach einem Fehlschlag abarbeiten. true = in diesem Tick nichts weiter tun. */
	bool TickRetry(AAIController& Controller, const FVector& Target, float& RetryIn, float DeltaTime)
	{
		if (RetryIn <= 0.f)
		{
			return false;
		}
		RetryIn -= DeltaTime;
		if (RetryIn <= 0.f)
		{
			StartMove(Controller, Target, RetryIn);
		}
		return true;
	}

	/** Fehlschlag merken; gewarnt wird nur einmal pro Zustand, Enten im Gedränge warten sonst einfach. */
	void HandleMoveFailure(const ALADuckBase& Duck, float& RetryIn, bool& bWarned)
	{
		if (!bWarned)
		{
			UE_LOG(LogLastArrow, Warning, TEXT("%s: MoveTo gescheitert, versuche es alle %.1f s erneut"),
				*Duck.GetName(), LADuckMovement::RetryDelay);
			bWarned = true;
		}
		RetryIn = LADuckMovement::RetryDelay;
	}
}

// ---------- FollowLane ----------

EStateTreeRunStatus FLATask_FollowLane::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.Actor || !Data.AIController || !Data.Actor->GetLane())
	{
		return EStateTreeRunStatus::Failed;
	}
	Data.bWarnedMoveFailure = false;
	if (!LADuckMovement::PickForwardTarget(*Data.Actor, Data.TargetLocation, Data.TargetDistance, Data.bTargetIsGate))
	{
		return EStateTreeRunStatus::Succeeded;
	}
	StartMove(*Data.AIController, Data.TargetLocation, Data.RetryIn);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FLATask_FollowLane::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	ALADuckBase& Duck = *Data.Actor;
	AAIController& Controller = *Data.AIController;
	const ALAEnemyLane* Lane = Duck.GetLane();

	if (TickRetry(Controller, Data.TargetLocation, Data.RetryIn, DeltaTime))
	{
		return EStateTreeRunStatus::Running;
	}

	// Das Tor ist gefallen, während die Ente noch unterwegs war: gleich weiter zum nächsten Punkt
	if (Data.bTargetIsGate && !Lane->IsGateBlocking())
	{
		if (!LADuckMovement::PickForwardTarget(Duck, Data.TargetLocation, Data.TargetDistance, Data.bTargetIsGate))
		{
			return EStateTreeRunStatus::Succeeded;
		}
		StartMove(Controller, Data.TargetLocation, Data.RetryIn);
		return EStateTreeRunStatus::Running;
	}

	// Ansturm zählt bis zum Tor bzw. bis zum Lane-Ende bei der Kammer
	Duck.UpdateRush(Data.bTargetIsGate ? Data.TargetLocation : Lane->GetPointLocation(Lane->GetNumPoints() - 1));

	const float ReachRadius = Data.bTargetIsGate ? Lane->GetGateReachRadius() : LADuckMovement::PointReachRadius;
	switch (LADuckMovement::Poll(Controller, Data.TargetLocation, ReachRadius))
	{
	case LADuckMovement::EResult::Reached:
		Duck.SetLaneProgress(Data.TargetDistance);
		if (Data.bTargetIsGate
			|| !LADuckMovement::PickForwardTarget(Duck, Data.TargetLocation, Data.TargetDistance, Data.bTargetIsGate))
		{
			return EStateTreeRunStatus::Succeeded;
		}
		StartMove(Controller, Data.TargetLocation, Data.RetryIn);
		break;
	case LADuckMovement::EResult::Failed:
		HandleMoveFailure(Duck, Data.RetryIn, Data.bWarnedMoveFailure);
		break;
	default:
		break;
	}
	return EStateTreeRunStatus::Running;
}

void FLATask_FollowLane::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
	if (Data.Actor)
	{
		Data.Actor->SetRushing(false);
	}
}

// ---------- Escape ----------

EStateTreeRunStatus FLATask_Escape::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.Actor || !Data.AIController || !Data.Actor->GetLane())
	{
		return EStateTreeRunStatus::Failed;
	}
	Data.bWarnedMoveFailure = false;
	if (Data.Actor->HasEscaped())
	{
		return EStateTreeRunStatus::Running;
	}
	if (!LADuckMovement::PickBackwardTarget(*Data.Actor, Data.TargetLocation, Data.TargetDistance))
	{
		Data.Actor->Escape();
		return EStateTreeRunStatus::Running;
	}
	StartMove(*Data.AIController, Data.TargetLocation, Data.RetryIn);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FLATask_Escape::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	ALADuckBase& Duck = *Data.Actor;
	AAIController& Controller = *Data.AIController;

	// Nach Escape() wartet die Ente nur noch auf ihr Ende; kein Neustart des Baums
	if (Duck.HasEscaped() || TickRetry(Controller, Data.TargetLocation, Data.RetryIn, DeltaTime))
	{
		return EStateTreeRunStatus::Running;
	}

	switch (LADuckMovement::Poll(Controller, Data.TargetLocation, LADuckMovement::PointReachRadius))
	{
	case LADuckMovement::EResult::Reached:
		Duck.SetLaneProgress(Data.TargetDistance);
		if (!LADuckMovement::PickBackwardTarget(Duck, Data.TargetLocation, Data.TargetDistance))
		{
			Duck.Escape();
			break;
		}
		StartMove(Controller, Data.TargetLocation, Data.RetryIn);
		break;
	case LADuckMovement::EResult::Failed:
		HandleMoveFailure(Duck, Data.RetryIn, Data.bWarnedMoveFailure);
		break;
	default:
		break;
	}
	return EStateTreeRunStatus::Running;
}

void FLATask_Escape::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
}

// ---------- AttackStructure ----------

EStateTreeRunStatus FLATask_AttackStructure::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.Actor)
	{
		return EStateTreeRunStatus::Failed;
	}
	if (!Data.Actor->IsBlockedByStructure())
	{
		return EStateTreeRunStatus::Succeeded;
	}
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
	Data.TimeToNextHit = Data.Actor->GetAttackInterval();
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FLATask_AttackStructure::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	ALADuckBase& Duck = *Data.Actor;
	ALADefenseStructure* Structure = Duck.GetBlockingStructure();
	if (!Structure || !Duck.IsBlockedByStructure())
	{
		return EStateTreeRunStatus::Succeeded;   // Tor gefallen: Root wählt FollowLane
	}

	Data.TimeToNextHit -= DeltaTime;
	if (Data.TimeToNextHit <= 0.f)
	{
		Structure->DamageStructure(Duck.GetStructureDamagePerHit(), &Duck);
		Data.TimeToNextHit += Duck.GetAttackInterval();
	}
	return EStateTreeRunStatus::Running;
}

// ---------- PushToVault ----------

EStateTreeRunStatus FLATask_PushToVault::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const ALATreasureVault* Vault = Data.Actor ? Data.Actor->GetVault() : nullptr;
	if (!Data.AIController || !Vault || !Vault->GetLootZone())
	{
		return EStateTreeRunStatus::Failed;
	}
	if (Data.Actor->IsInLootZone())
	{
		return EStateTreeRunStatus::Succeeded;
	}
	Data.bWarnedMoveFailure = false;
	Data.TargetLocation = Vault->GetLootZone()->GetComponentLocation();
	StartMove(*Data.AIController, Data.TargetLocation, Data.RetryIn);
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FLATask_PushToVault::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	ALADuckBase& Duck = *Data.Actor;
	AAIController& Controller = *Data.AIController;

	if (Duck.IsInLootZone())
	{
		return EStateTreeRunStatus::Succeeded;
	}
	if (TickRetry(Controller, Data.TargetLocation, Data.RetryIn, DeltaTime))
	{
		return EStateTreeRunStatus::Running;
	}
	Duck.UpdateRush(Data.TargetLocation);

	switch (LADuckMovement::Poll(Controller, Data.TargetLocation, LADuckMovement::PointReachRadius))
	{
	case LADuckMovement::EResult::Reached:
		return EStateTreeRunStatus::Succeeded;
	case LADuckMovement::EResult::Failed:
		HandleMoveFailure(Duck, Data.RetryIn, Data.bWarnedMoveFailure);
		break;
	default:
		break;
	}
	return EStateTreeRunStatus::Running;
}

void FLATask_PushToVault::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
	if (Data.Actor)
	{
		Data.Actor->SetRushing(false);
	}
}

// ---------- StealGold ----------

EStateTreeRunStatus FLATask_StealGold::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult&) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	if (!Data.Actor)
	{
		return EStateTreeRunStatus::Failed;
	}
	if (Data.Actor->HasLooted())
	{
		return EStateTreeRunStatus::Succeeded;
	}
	if (Data.AIController)
	{
		Data.AIController->StopMovement();
	}
	Data.Elapsed = 0.f;
	Data.Actor->StartLooting();
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FLATask_StealGold::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.Elapsed += DeltaTime;
	if (Data.Elapsed < Data.LootDuration)
	{
		return EStateTreeRunStatus::Running;
	}

	ALADuckBase& Duck = *Data.Actor;
	ALATreasureVault* Vault = Duck.GetVault();
	const int32 Taken = Vault ? Vault->StealGold(Duck.GetStealAmount()) : 0;
	Duck.SetLoot(Taken);   // auch 0: die Ente flieht trotzdem (Architektur 6.2)
	return EStateTreeRunStatus::Succeeded;
}
```

- [ ] **Step 7: Bauen.** Erwartet: `Result: Succeeded`. Bei Fehlern zu StateTree-Signaturen gegen `Engine/Plugins/Runtime/StateTree/Source/StateTreeModule/Public/StateTreeTaskBase.h` und `StateTreeConditionBase.h` abgleichen (UE 5.8).

- [ ] **Step 8: Alle Tests ausführen** (Filter `LastArrow`). Erwartet: alles grün (Task 1–6).

- [ ] **Step 9: Checkpoint.**

---

### Task 7: Test-Spawner

**Files:**
- Create: `Source/LastArrow/Debug/LATestSpawner.h`, `.cpp`
- Test: `Source/LastArrow/Tests/LASpawnerTests.cpp`

**Interfaces:**
- Consumes: `ALADuckBase::SpawnDuck`, `ULAEnemyRegistry::GetNumDucks`, `ALAGameState::IsRunOver/SetRunOver`.
- Produces: `struct FLATestSpawnEntry { ULADuckTypeData* Type; ALAEnemyLane* Lane; }`, `ALATestSpawner`: `ALADuckBase* SpawnStep()`, `void SetEntries(const TArray<FLATestSpawnEntry>&)`, `void SetMaxAlive(int32)`; Editor-Felder `Entries`, `SpawnInterval` (1,5 s), `MaxAlive` (20), `HealthMultiplier` (1), `bAutoStart` (true).

- [ ] **Step 1: Test schreiben**

`Source/LastArrow/Tests/LASpawnerTests.cpp`:

```cpp
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LADuckTestUtils.h"
#include "Debug/LATestSpawner.h"
#include "Enemies/LAEnemyRegistry.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASpawnerTest, "LastArrow.Spawner.RespectsMaxAliveAndRunOver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASpawnerTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAGameState* GameState = W.MakeGameState();
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ALATestSpawner* Spawner = W.Spawn<ALATestSpawner>();
	FLATestSpawnEntry Entry;
	Entry.Type = LATest::MakeDuckType();
	Entry.Lane = Lane;
	Spawner->SetEntries({ Entry });
	Spawner->SetMaxAlive(2);
	ULAEnemyRegistry* Registry = W.World->GetSubsystem<ULAEnemyRegistry>();

	TestNotNull(TEXT("1. Ente"), Spawner->SpawnStep());
	ALADuckBase* Second = Spawner->SpawnStep();
	TestNotNull(TEXT("2. Ente"), Second);
	TestNull(TEXT("MaxAlive erreicht"), Spawner->SpawnStep());
	TestEqual(TEXT("zwei leben"), Registry->GetNumDucks(), 2);

	Second->Destroy();
	GameState->SetRunOver();
	TestNull(TEXT("Run vorbei: kein Spawn mehr"), Spawner->SpawnStep());
	TestEqual(TEXT("eine lebt"), Registry->GetNumDucks(), 1);
	return true;
}

#endif
```

- [ ] **Step 2: Bauen, Fehlschlag prüfen.** Erwartet: fehlender Header `Debug/LATestSpawner.h`.

- [ ] **Step 3: Spawner schreiben**

`Source/LastArrow/Debug/LATestSpawner.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LATestSpawner.generated.h"

class ALADuckBase;
class ALAEnemyLane;
class ULADuckTypeData;

USTRUCT(BlueprintType)
struct FLATestSpawnEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Spawn") TObjectPtr<ULADuckTypeData> Type;
	UPROPERTY(EditAnywhere, Category = "Spawn") TObjectPtr<ALAEnemyLane> Lane;
};

/**
 * Nur zum Testen von Schritt 3: spawnt reihum Enten aus Entries, solange weniger als MaxAlive leben.
 * Läuft nur auf dem Server und stoppt am Run-Ende. Wird in Schritt 4 durch den WaveManager ersetzt.
 */
UCLASS()
class LASTARROW_API ALATestSpawner : public AActor
{
	GENERATED_BODY()

public:
	ALATestSpawner();

	/** Nur Server. Ein Spawn-Schritt; vom Timer aufgerufen, öffentlich für Tests. */
	ALADuckBase* SpawnStep();

	void SetEntries(const TArray<FLATestSpawnEntry>& InEntries) { Entries = InEntries; }
	void SetMaxAlive(int32 InMaxAlive) { MaxAlive = InMaxAlive; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category = "Spawn") TArray<FLATestSpawnEntry> Entries;
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "0.1")) float SpawnInterval = 1.5f;
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "1")) int32 MaxAlive = 20;
	UPROPERTY(EditAnywhere, Category = "Spawn", meta = (ClampMin = "0.1")) float HealthMultiplier = 1.f;
	UPROPERTY(EditAnywhere, Category = "Spawn") bool bAutoStart = true;

private:
	void HandleSpawnTimer();

	FTimerHandle SpawnTimer;
	int32 NextEntry = 0;
};
```

`Source/LastArrow/Debug/LATestSpawner.cpp`:

```cpp
#include "Debug/LATestSpawner.h"
#include "Core/LAGameState.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyRegistry.h"
#include "TimerManager.h"

ALATestSpawner::ALATestSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;   // spawnt nur auf dem Server; die Enten selbst werden repliziert
}

void ALATestSpawner::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && bAutoStart)
	{
		GetWorldTimerManager().SetTimer(SpawnTimer, this, &ALATestSpawner::HandleSpawnTimer, SpawnInterval, true);
	}
}

void ALATestSpawner::HandleSpawnTimer()
{
	SpawnStep();
}

ALADuckBase* ALATestSpawner::SpawnStep()
{
	if (!HasAuthority() || Entries.IsEmpty())
	{
		return nullptr;
	}

	const ALAGameState* GameState = GetWorld()->GetGameState<ALAGameState>();
	if (GameState && GameState->IsRunOver())
	{
		GetWorldTimerManager().ClearTimer(SpawnTimer);
		return nullptr;
	}

	const ULAEnemyRegistry* Registry = GetWorld()->GetSubsystem<ULAEnemyRegistry>();
	if (Registry && Registry->GetNumDucks() >= MaxAlive)
	{
		return nullptr;
	}

	const FLATestSpawnEntry& Entry = Entries[NextEntry++ % Entries.Num()];
	return ALADuckBase::SpawnDuck(GetWorld(), Entry.Type, Entry.Lane, HealthMultiplier);
}
```

- [ ] **Step 4: Bauen.** Erwartet: `Result: Succeeded`.

- [ ] **Step 5: Alle Tests ausführen** (Filter `LastArrow`). Erwartet: alles grün, insgesamt 21 Tests.

- [ ] **Step 6: Checkpoint.** Der C++-Teil ist fertig.

---

### Task 8: Editor – Entenarten anlegen

**Files:** Content `/Game/LastArrow/Data/Ducks/DA_Duck_Standard`, `DA_Duck_Tank`, `DA_Duck_Speed`, `DA_Duck_Berserker`.

**Interfaces:**
- Consumes: `ULADuckTypeData` (Task 3).
- Produces: 4 Assets, `DuckClass = /Script/LastArrow.LADuckBase`, `StateTree` wird in Task 9 gesetzt.

- [ ] **Step 1: Editor starten** (Befehl in „Arbeitsumgebung“) und warten, bis unreal-mcp antwortet. Im Output-Log prüfen, dass keine Ladefehler für `LastArrow` erscheinen (`LogsToolset.GetLogEntries`, Pattern `(?i)error.*LastArrow`).

- [ ] **Step 2: Assets anlegen** – ein Skript über `ProgrammaticToolset.execute_tool_script`:

```python
import json
D='editor_toolset.toolsets.data_asset.DataAssetTools.create'
O='editor_toolset.toolsets.object.ObjectTools.'
A='editor_toolset.toolsets.asset.AssetTools.'
def t(n, a): return execute_tool(n, json.dumps(a))
F='/Game/LastArrow/Data/Ducks'
DUCKS = {
  'DA_Duck_Standard':  dict(MaxHealth=100, WalkSpeed=350, StealAmount=25, StructureDamage=10, AttackInterval=1, StructureDamageMultiplier=1, RushDistance=0),
  'DA_Duck_Tank':      dict(MaxHealth=500, WalkSpeed=180, StealAmount=80, StructureDamage=6,  AttackInterval=1, StructureDamageMultiplier=1, RushDistance=0),
  'DA_Duck_Speed':     dict(MaxHealth=40,  WalkSpeed=750, StealAmount=15, StructureDamage=5,  AttackInterval=1, StructureDamageMultiplier=1, RushDistance=0),
  'DA_Duck_Berserker': dict(MaxHealth=220, WalkSpeed=300, StealAmount=25, StructureDamage=10, AttackInterval=1, StructureDamageMultiplier=4, RushDistance=600),
}
def run():
    t(A+'create_folder', {'path': F})
    out = {}
    for name, vals in DUCKS.items():
        if not t(A+'exists', {'path': F+'/'+name})['returnValue']:
            t(D, {'folder_path': F, 'asset_name': name, 'asset_type': {'refPath': '/Script/LastArrow.LADuckTypeData'}})
        ref = {'refPath': F+'/'+name+'.'+name}
        v = dict(vals); v['DuckClass'] = {'refPath': '/Script/LastArrow.LADuckBase'}
        t(O+'set_properties', {'instance': ref, 'values': json.dumps(v)})
        out[name] = t(O+'get_properties', {'instance': ref, 'properties': list(v.keys())})['returnValue']
    out['saved'] = t(A+'save_assets', {'asset_paths': [F+'/'+n for n in DUCKS]})['returnValue']
    return out
```

- [ ] **Step 3: Werte prüfen.** Die zurückgegebenen Properties müssen genau der Tabelle in Architektur 6.1 entsprechen (Tank: `StructureDamage` 6). `saved` = true.

- [ ] **Step 4: Checkpoint.**

---

### Task 9: Editor – StateTree `ST_Duck`

**Files:** Content `/Game/LastArrow/AI/ST_Duck`; Änderung an den 4 `DA_Duck_*` (`StateTree`).

**Interfaces:**
- Consumes: Conditions und Tasks aus Task 6, `ALADuckAIController`, `ALADuckBase`.
- Produces: kompilierter StateTree mit Schema „StateTree AI Component“ (`AIControllerClass = LADuckAIController`, `ContextActorClass = LADuckBase`) und diesem Aufbau:

```
Root   (Transition: On State Completed → Root)
├─ Escape           Enter Condition: DD Has Looted                Task: DD Escape
├─ StealGold        Enter Condition: DD Is In Loot Zone           Task: DD Steal Gold
├─ PushToVault      Enter Condition: DD Is At Lane End            Task: DD Push To Vault
├─ AttackStructure  Enter Condition: DD Is Blocked By Structure   Task: DD Attack Structure
└─ FollowLane       (keine Condition)                             Task: DD Follow Lane
```

Der Weg über unreal-mcp ist ein Versuch (vom Nutzer so gewählt). Es gibt kein eigenes StateTree-Werkzeug, also werden Asset und EditorData über die Objekt-Werkzeuge gebaut. **Zeitlimit: Klappt Schritt 1–4 nicht innerhalb von etwa 30 Minuten oder ist das Ergebnis im Editor nicht sauber sichtbar, das halbfertige Asset löschen und Step 6 (Klick-Anleitung) nehmen.** Der C++-Code ändert sich in keinem Fall.

- [ ] **Step 1: Asset anlegen und Aufbau erkunden.** `DataAssetTools.create` mit `folder_path='/Game/LastArrow/AI'`, `asset_name='ST_Duck'`, `asset_type={'refPath':'/Script/StateTreeModule.StateTree'}`. Danach `ObjectTools.list_properties` auf dem Asset und auf `EditorData`. Fehlt `EditorData`, mit `set_properties` `{"EditorData": {"refPath": "/Script/StateTreeEditorModule.StateTreeEditorData"}}` anlegen (Instanced-Subobjekte nimmt das Werkzeug als Klassenpfad). Mit `list_properties` den Aufbau von `UStateTreeEditorData` (`Schema`, `SubTrees`) und `UStateTreeState` (`Name`, `Children`, `Tasks`, `EnterConditions`, `Transitions`, `ID`) erkunden.

- [ ] **Step 2: Schema setzen.** `EditorData.Schema` = Instanz von `/Script/GameplayStateTreeModule.StateTreeAIComponentSchema`, darauf `AIControllerClass` = `/Script/LastArrow.LADuckAIController` und `ContextActorClass` = `/Script/LastArrow.LADuckBase`.

- [ ] **Step 3: Zustände, Conditions, Tasks und die Root-Transition** gemäß Aufbau oben setzen. Knoten sind `FStateTreeEditorNode` mit `Node` (Instanced Struct, z. B. `/Script/LastArrow.LATask_FollowLane`), `Instance` (Instanced Struct der passenden InstanceData, z. B. `/Script/LastArrow.LALaneWalkInstanceData`) und einer neuen `ID` (GUID). Die Transition von `Root`: Trigger `OnStateCompleted`, Ziel `Root` (Link auf die ID des Root-Zustands).

- [ ] **Step 4: Kompilieren und prüfen.** Asset speichern (`AssetTools.save_assets`), dann im Editor öffnen (`EditorAppToolset.OpenEditorForAsset`) und mit `CaptureEditorImage` prüfen: Baum wie oben, keine roten Kompilierfehler, die Context-Felder `Actor`/`AIController` aller Knoten sind automatisch gebunden. Der StateTree-Editor kompiliert beim Öffnen/Speichern; ein Asset mit `LastCompiledEditorDataHash == 0` ist **nicht** kompiliert und läuft zur Laufzeit nicht.

- [ ] **Step 5: In die Typdaten eintragen.** Für alle 4 `DA_Duck_*`: `set_properties` `{"StateTree": {"refPath": "/Game/LastArrow/AI/ST_Duck.ST_Duck"}}`, speichern.

- [ ] **Step 6 (nur als Fallback): Klick-Anleitung für den Nutzer** – an den Nutzer geben, wenn Step 1–4 scheitern:
  1. Content Browser → `/Game/LastArrow/AI` → Rechtsklick → *Artificial Intelligence → StateTree* → Schema **StateTree AI Component** → Name `ST_Duck`.
  2. Im Details-Panel des Schemas: *AIController Class* = `LADuckAIController`, *Context Actor Class* = `LADuckBase`.
  3. Unter `Root` fünf Kind-Zustände in genau dieser Reihenfolge anlegen: `Escape`, `StealGold`, `PushToVault`, `AttackStructure`, `FollowLane`.
  4. Je Zustand unter *Enter Conditions* die Condition und unter *Tasks* die Task aus der Tabelle oben hinzufügen (Kategorie „LastArrow“). `FollowLane` bekommt keine Condition.
  5. `Root` auswählen → *Transitions* → `+` → Trigger **On State Completed**, Transition To **Root**.
  6. *Compile*, dann *Save*. Keine Fehler im Compiler-Log.
  7. In den 4 `DA_Duck_*` das Feld *State Tree* auf `ST_Duck` setzen und speichern.

- [ ] **Step 7: Checkpoint.**

---

### Task 10: Editor – Greybox-Burg im Testlevel

**Files:** `/Game/LastArrow/Maps/Lvl_LATest` (World Partition, externe Actors).

**Interfaces:**
- Consumes: `ALADefenseStructure`, `ALAEnemyLane` (Property `LanePoints`, `BlockingStructure`), `ALATreasureVault` (schon im Level, Label „Schatzkammer“), `ALATestSpawner` (`Entries`), `DA_Duck_*`.
- Produces: spielbares Testlevel nach dem Layout unten.

**Layout** (alle Werte in uu; Würfel `/Engine/BasicShapes/Cube` sind 100 × 100 × 100, Pivot in der Mitte; alles im Outliner-Ordner `LastArrow/Castle` bzw. `LastArrow/Lanes`):

| Actor | Klasse/Asset | Location | Scale | Hinweis |
|---|---|---|---|---|
| `Castle_Floor` | Cube | (-8000, 0, -50) | (80, 60, 1) | Boden 8000 × 6000, Oberkante z = 0 |
| `Wall_Front_S` | Cube | (-8500, -1150, 200) | (1, 17, 4) | Frontmauer y −2000…−300 |
| `Wall_Front_M` | Cube | (-8500, 850, 200) | (1, 11, 4) | y 300…1400 |
| `Wall_Front_N` | Cube | (-8500, 1900, 200) | (1, 2, 4) | y 1800…2000; Lücke y 1400…1800 = Weg von Lane B |
| `Wall_Side_S` | Cube | (-9500, -2000, 200) | (20, 1, 4) | |
| `Wall_Side_N` | Cube | (-9500, 2000, 200) | (20, 1, 4) | |
| `Wall_Back` | Cube | (-10500, 0, 200) | (1, 40, 4) | |
| `Keep` | Cube | (-8900, -800, 200) | (4, 4, 4) | Turm für den Spieler, Oberkante z = 400 |
| `Gate` | `/Script/LastArrow.LADefenseStructure` | (-8500, 0, 250) | 1 | füllt die Lücke y −300…300 |
| `Schatzkammer` (bestehend) | verschieben | (-9800, 0, 0) | – | LootZone x −10050…−9550 |
| PlayerStart (bestehend) | verschieben | (-8900, -800, 500), Yaw 0 | – | auf dem Turm, Blick nach Osten |
| `Lane_A` | `/Script/LastArrow.LAEnemyLane` | (0, 0, 0) | 1 | `LanePoints`: (-4500,0,0) (-7000,0,0) (-8100,0,0) (-8900,0,0) (-9650,0,0); `BlockingStructure` = Gate |
| `Lane_B` | `/Script/LastArrow.LAEnemyLane` | (0, 0, 0) | 1 | `LanePoints`: (-4500,1600,0) (-7000,1600,0) (-8200,1600,0) (-8800,1600,0) (-9400,600,0) (-9700,150,0); kein Tor |
| `NavBounds` | `/Script/NavigationSystem.NavMeshBoundsVolume` | (-8000, 0, 200) | (40, 30, 4) | deckt den Boden ab |
| `TestSpawner` | `/Script/LastArrow.LATestSpawner` | (-4300, 800, 50) | 1 | `Entries`: Standard/A, Standard/B, Tank/A, Speed/B, Berserker/A; `SpawnInterval` 1,5; `MaxAlive` 20 |

- [ ] **Step 1: Level laden** (`SceneTools.load_level` `/Game/LastArrow/Maps/Lvl_LATest`).

- [ ] **Step 2: Geometrie und Actors platzieren** per Skript (`SceneTools.add_to_scene_from_asset` für Würfel, `add_to_scene_from_class` für die DD-Klassen und das NavMeshBoundsVolume, `set_actor_folder`). Bestehende `Schatzkammer` und den PlayerStart über `ActorTools` verschieben (Werkzeugname vorher mit `describe_toolset editor_toolset.toolsets.actor.ActorTools` nachsehen).

- [ ] **Step 3: Lanes, Tor-Bezug und Spawner-Einträge setzen** mit `ObjectTools.set_properties` auf den Actor-Instanzen: `LanePoints` (Liste von `{"x":..,"y":..,"z":..}`), `BlockingStructure` (`refPath` des Gate-Actors), `Entries` (Liste aus `{"Type": {"refPath": ".../DA_Duck_Standard.DA_Duck_Standard"}, "Lane": {"refPath": "<Lane_A-Actor>"}}`). Mit `get_properties` zurücklesen.

- [ ] **Step 4: Speichern** mit `AssetTools.save_assets` und leerer Liste, dann `is_dirty` auf dem Level = false.

- [ ] **Step 5: Sichtprüfung.** `EditorAppToolset.CaptureViewport` von schräg oben (z. B. Location (-6000, -5000, 4000), Pitch −40, Yaw 140) mit Annotationen; Mauer, Tor, Kammer, Turm und beide Lanes müssen erkennbar sein. NavMesh prüfen: Konsolenbefehl `show Navigation` per CVar-Werkzeug ist nicht nötig – die PIE-Probe in Step 6 entscheidet.

- [ ] **Step 6: PIE-Rauchtest (1 Spieler).** `StartPIE` (Warmup 5 s), 20 s warten (per `GetLogEntries`-Abfragen), dann im Log prüfen:
  - keine Zeile `kein StateTree in den Typdaten`,
  - keine wiederholten `MoveTo gescheitert`-Warnungen von **allen** Enten (einzelne im Gedränge sind normal),
  - nach ausreichend Zeit `Gate ist gefallen` bzw. `<Gate-Name> ist gefallen`.
  Mit `find_actors` (Klasse `LADuckBase`) prüfen, dass sich Enten-Positionen zwischen zwei Abfragen ändern. `StopPIE`.
  **Bewegen sich keine Enten**, fehlt meist das NavMesh zur Laufzeit (World Partition): In `Config/DefaultEngine.ini` testweise `RuntimeGeneration=Dynamic` setzen, Editor neu starten, erneut testen, und das Ergebnis im Spec (6.1, Projekt) festhalten.

- [ ] **Step 7: Checkpoint.**

---

### Task 11: Abnahme mit 2 Spielern und Abschluss

**Files:**
- Modify: `Docs/Architektur.md` (nur falls sich in Task 9/10 etwas geändert hat)
- Modify: Projekt-Memory `duckdefense-design-status.md`

- [ ] **Step 1: Abnahme durch den Nutzer** (Claude kann keine Eingaben senden). Dem Nutzer diese Liste geben und das Ergebnis abfragen – *Play → Net Mode: Play As Listen Server, Number of Players 2*:
  1. Gemischte Enten laufen beide Lanes und stauen sich am Tor nicht fest.
  2. Das Tor fällt, die Enten plündern, das Gold sinkt bei beiden Spielern.
  3. Der Client sieht den Goldsack. Schießt der Client einen Träger ab, fliegt der GoldPile zurück und das Gold steigt bei beiden.
  4. Eine entkommene Ente kostet das Gold dauerhaft.
  5. Bei 0 Gold ist der Run vorbei, und der Spawner stoppt (`Run vorbei in Welle 0` im Log).
  6. Mit 50 Enten gleichzeitig (am `TestSpawner` `MaxAlive` = 50, `SpawnInterval` = 0,3) ruckelt nichts.

- [ ] **Step 2: Gefundene Fehler** mit superpowers:systematic-debugging beheben; jeden Fix mit einem neuen Automation-Test absichern, wenn die Ursache im C++-Code liegt.

- [ ] **Step 3: Alle Tests ein letztes Mal** (Editor geschlossen, Filter `LastArrow`). Erwartet: alles grün.

- [ ] **Step 4: Dokumentation.** Abweichungen aus Task 9/10 (z. B. Fallback auf Klick-Anleitung, `RuntimeGeneration=Dynamic`) in Architektur 6 eintragen. Memory-Datei aktualisieren: Schritt 3 fertig, nächster Schritt 4 (WaveManager ersetzt `ALATestSpawner`).

- [ ] **Step 5: Checkpoint – Schritt 3 abgeschlossen.**
