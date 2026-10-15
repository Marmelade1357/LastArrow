# Spielgefühl: Bewegung und Bogen – Umsetzungsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Der Spieler bewegt sich wie in einem modernen Shooter (straff, Auto-Hop, Kantensprung, Sprung-Puffer, vorhersagbarer Sprint) und hat einen sichtbaren, lebendigen Bogen mit Sehne und aufgelegtem Pfeil.

**Architecture:** Eine eigene `ULACharacterMovementComponent` trägt Sprint und Spannen als Flags in den gespeicherten Bewegungen (Vorhersage im Koop). Die Logik liegt als reine Funktionen in Header-Dateien, damit sie ohne Spielwelt testbar ist. Der Bogen kommt aus einem Editor-Befehl (Geometry Scripting), die lokale Anzeige übernimmt `ULABowViewComponent`.

**Tech Stack:** Unreal Engine 5.8 C++, CharacterMovementComponent, Geometry Scripting, Unreal Automation Tests, unreal-mcp.

**Spec:** `Docs/Architektur.md`, Abschnitt 7 „Spielgefühl: Bewegung und Bogen“.

## Global Constraints

- Gameplay nur hinter `HasAuthority()`; Eingabe-Zustand läuft über die Bewegungs-Flags, nicht über eigene RPCs.
- Kein `GetPlayerController(0)` in Spiellogik; Anzeige-Code läuft nur beim lokal gesteuerten Spieler (`IsLocallyControlled()`).
- Startwerte aus der Spec 7.1: Lauftempo 650, Sprint ×1,35, Spann-Faktor 0,8, Beschleunigung/Bremsen 4096, Boden-Reibung 8, Luftkontrolle 0,6, Sprung 560, Schwerkraft ×1,6, Hop-Deckel Sprint-Tempo ×1,15, Kantensprung 0,1 s, Sprung-Puffer 0,1 s.
- Bogen-Modell: `/Game/LastArrow/Art/Bow/` mit `SM_LABow` (Socket `Muzzle`), `SM_LABowString`, `SM_LAArrowNocked` und Materialien `M_LAWood`, `M_LALeather`, `M_LAMetal`, `M_LAFeather`, `M_LAString`.
- Code-Stil wie im Bestand: Bezeichner englisch mit Präfix `DD`, Kommentare deutsch, Klammern auch bei einzeiligen `if`.
- Abnahme im PIE mit Net Mode „Play As Listen Server“, 2 Spieler.

## Review Focus

1. **Landung mit gehaltener Leertaste ohne Tempo zu verlieren und ohne Dauerspringen im Stand:** Wer nur kurz tippt, springt genau einmal. → Test in Task 3 (reine Entscheidungsfunktion `ShouldAutoJump`).
2. **Hop-Tempo wächst nicht über den Deckel:** → Test in Task 1 (`ClampHorizontalSpeed`).
3. **Spann-Tempo schlägt Sprint:** Wer spannt, während er sprintet, wird langsamer, nicht schneller. → Test in Task 1 (`ComputeMaxSpeed`).
4. **Sehne und Pfeil bei Spannung 0 und 1:** Sehne gerade zwischen den Spitzen, voll gespannt maximal gezogen; nach dem Loslassen schnellt sie zurück und bleibt nicht im Zwischenwert hängen. → Tests in Task 4.
5. **Fehlende Bogen-Assets:** Läuft das Spiel, bevor `LABuildBow` gelaufen ist, darf nichts abstürzen; der Bogen ist dann einfach unsichtbar und der Pfeil startet an der Kamera. → Task 5 (Laden mit Prüfung auf null).

---

## Arbeitsumgebung (gilt für alle Tasks)

**Kein Git:** Statt „Commit“ endet jede Task mit einem **Checkpoint** (Build grün, Tests grün, Ledger-Zeile).

**Ledger und Skripte** liegen in `.superpowers/sdd/2026-10-07-schritt3-enten/` (`build.ps1`, `test.ps1`, `extract.py`). Eigenes Ledger für diesen Plan: `.superpowers/sdd/2026-10-07-spielgefuehl/progress.md`.

**Bauen/Testen (Editor muss geschlossen sein):**
```powershell
& "C:\Unreal Projects\DuckDefense\.superpowers\sdd\2026-10-07-schritt3-enten\build.ps1"
& "C:\Unreal Projects\DuckDefense\.superpowers\sdd\2026-10-07-schritt3-enten\test.ps1" -Filter "LastArrow"
```
Erwartet: `Result: Succeeded`, danach je Test `Result={Success}`; die 21 bestehenden Tests bleiben grün.

**Editor-Arbeit (ab Task 6):** Editor starten, auf `list_toolsets` warten, danach `Lvl_LATest` laden (der Editor öffnet nach dem Start ein anderes Level). Neue Actors/Assets mit `AssetTools.save_assets([])` speichern.

---

### Task 1: Goldwürfel-Fix bauen und Bewegungs-Logik

**Files:**
- Modify: `Source/LastArrow/Castle/LATreasureVault.cpp` (Fix ist bereits geschrieben, wird hier mitgebaut)
- Create: `Source/LastArrow/Player/LAMovementMath.h`
- Test: `Source/LastArrow/Tests/LAPlayerMoveTests.cpp`

**Interfaces:**
- Produces: `LAMove::ComputeMaxSpeed(float Walk, float SprintMultiplier, float SlowMultiplier, bool bSprint, bool bSlowed) -> float`, `LAMove::ClampHorizontalSpeed(const FVector& Velocity, float MaxSpeed) -> FVector`, `LAMove::IsWithinWindow(float Elapsed, float Window) -> bool`, `LAMove::ShouldAutoJump(bool bOnGround, bool bPressedJump, bool bAutoHop, bool bJumpHeld, double Now, double PressedAt, float BufferTime) -> bool`.

- [ ] **Step 1: Tests schreiben**

`Source/LastArrow/Tests/LAPlayerMoveTests.cpp`:

```cpp
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Player/LAMovementMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAMaxSpeedTest, "LastArrow.PlayerMove.MaxSpeedPerState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAMaxSpeedTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Gehen"), LAMove::ComputeMaxSpeed(650.f, 1.35f, 0.8f, false, false), 650.f);
	TestEqual(TEXT("Sprint"), LAMove::ComputeMaxSpeed(650.f, 1.35f, 0.8f, true, false), 877.5f, 0.01f);
	TestEqual(TEXT("Spannen"), LAMove::ComputeMaxSpeed(650.f, 1.35f, 0.8f, false, true), 520.f, 0.01f);
	// Review Focus 3: Spannen schlägt Sprinten
	TestEqual(TEXT("Spannen im Sprint"), LAMove::ComputeMaxSpeed(650.f, 1.35f, 0.8f, true, true), 520.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAHopCapTest, "LastArrow.PlayerMove.HopSpeedIsCappedHorizontally",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAHopCapTest::RunTest(const FString& Parameters)
{
	// Review Focus 2
	const FVector Capped = LAMove::ClampHorizontalSpeed(FVector(1000.f, 0.f, -300.f), 700.f);
	TestEqual(TEXT("X gedeckelt"), Capped.X, 700.f, 0.01f);
	TestEqual(TEXT("Fallgeschwindigkeit unberührt"), Capped.Z, -300.f);

	const FVector Diagonal = LAMove::ClampHorizontalSpeed(FVector(600.f, 800.f, 0.f), 500.f);
	TestEqual(TEXT("Diagonale: Betrag"), Diagonal.Size2D(), 500.f, 0.01f);
	TestEqual(TEXT("Diagonale: Richtung bleibt"), Diagonal.Y / Diagonal.X, 800.f / 600.f, 0.001f);

	const FVector Slow = LAMove::ClampHorizontalSpeed(FVector(100.f, 0.f, 50.f), 700.f);
	TestTrue(TEXT("unter dem Deckel unverändert"), Slow.Equals(FVector(100.f, 0.f, 50.f)));
	TestTrue(TEXT("Stillstand unverändert"), LAMove::ClampHorizontalSpeed(FVector::ZeroVector, 700.f).IsZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAWindowTest, "LastArrow.PlayerMove.WindowBounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAWindowTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("0 s"), LAMove::IsWithinWindow(0.f, 0.1f));
	TestTrue(TEXT("mittendrin"), LAMove::IsWithinWindow(0.05f, 0.1f));
	TestTrue(TEXT("genau am Rand"), LAMove::IsWithinWindow(0.1f, 0.1f));
	TestFalse(TEXT("danach"), LAMove::IsWithinWindow(0.11f, 0.1f));
	TestFalse(TEXT("negativ"), LAMove::IsWithinWindow(-0.01f, 0.1f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAAutoJumpTest, "LastArrow.PlayerMove.ShouldAutoJump",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAAutoJumpTest::RunTest(const FString& Parameters)
{
	// Review Focus 1
	// Signatur: (bOnGround, bPressedJump, bAutoHop, bJumpHeld, Now, PressedAt, BufferTime)
	TestTrue(TEXT("gehalten + gelandet = Hop"), LAMove::ShouldAutoJump(true, false, true, true, 10.0, 1.0, 0.1f));
	TestFalse(TEXT("Taste los: kein Hop im Stand"), LAMove::ShouldAutoJump(true, false, true, false, 10.0, 1.0, 0.1f));
	TestFalse(TEXT("Auto-Hop aus"), LAMove::ShouldAutoJump(true, false, false, true, 10.0, 1.0, 0.1f));
	TestFalse(TEXT("in der Luft"), LAMove::ShouldAutoJump(false, false, true, true, 10.0, 9.99, 0.1f));
	TestFalse(TEXT("Sprung läuft schon"), LAMove::ShouldAutoJump(true, true, true, true, 10.0, 10.0, 0.1f));
	TestTrue(TEXT("Puffer: kurz vor Landung getippt"), LAMove::ShouldAutoJump(true, false, true, false, 10.0, 9.95, 0.1f));
	TestFalse(TEXT("Puffer abgelaufen"), LAMove::ShouldAutoJump(true, false, true, false, 10.0, 9.8, 0.1f));
	TestFalse(TEXT("nie gedrückt"), LAMove::ShouldAutoJump(true, false, true, false, 10.0, -1000.0, 0.1f));
	return true;
}

#endif
```

- [ ] **Step 2: Bauen, Fehlschlag prüfen.** Erwartet: `fatal error C1083 ... Player/LAMovementMath.h`.

- [ ] **Step 3: Logik schreiben**

`Source/LastArrow/Player/LAMovementMath.h`:

```cpp
#pragma once

#include "CoreMinimal.h"

/** Reine Entscheidungslogik der Bewegung (Architektur 7.1), ohne Spielwelt testbar. */
namespace LAMove
{
	/** Tempo je Zustand. Spannen schlägt Sprinten. */
	inline float ComputeMaxSpeed(float Walk, float SprintMultiplier, float SlowMultiplier, bool bSprint, bool bSlowed)
	{
		if (bSlowed)
		{
			return Walk * SlowMultiplier;
		}
		return bSprint ? Walk * SprintMultiplier : Walk;
	}

	/** Begrenzt nur das Horizontaltempo; die Fallgeschwindigkeit bleibt unberührt. */
	inline FVector ClampHorizontalSpeed(const FVector& Velocity, float MaxSpeed)
	{
		const float Speed2D = Velocity.Size2D();
		if (Speed2D <= MaxSpeed || Speed2D <= UE_SMALL_NUMBER)
		{
			return Velocity;
		}
		const float Scale = MaxSpeed / Speed2D;
		return FVector(Velocity.X * Scale, Velocity.Y * Scale, Velocity.Z);
	}

	/** Liegt die vergangene Zeit im Fenster (inklusive Rand)? Für Kantensprung und Sprung-Puffer. */
	inline bool IsWithinWindow(float Elapsed, float Window)
	{
		return Elapsed >= 0.f && Elapsed <= Window;
	}

	/**
	 * Soll der Spieler in diesem Frame automatisch (wieder) abspringen?
	 * Nur am Boden und nur, wenn nicht schon ein Sprung angefordert ist. Auto-Hop: Taste gehalten.
	 * Puffer: Die Taste wurde höchstens BufferTime Sekunden vor jetzt gedrückt.
	 */
	inline bool ShouldAutoJump(bool bOnGround, bool bPressedJump, bool bAutoHop, bool bJumpHeld,
		double Now, double PressedAt, float BufferTime)
	{
		if (!bOnGround || bPressedJump)
		{
			return false;
		}
		const bool bHop = bAutoHop && bJumpHeld;
		const bool bBuffered = IsWithinWindow(static_cast<float>(Now - PressedAt), BufferTime);
		return bHop || bBuffered;
	}
}
```

- [ ] **Step 4: Bauen und alle Tests ausführen.** Erwartet: 4 neue Tests `Result={Success}`, die 21 früheren weiterhin grün.

- [ ] **Step 5: Checkpoint** (inklusive: der Goldwürfel-Fix im Code ist damit gebaut).

---

### Task 2: `ULACharacterMovementComponent`

**Files:**
- Create: `Source/LastArrow/Player/LACharacterMovementComponent.h`, `.cpp`
- Test: `Source/LastArrow/Tests/LAPlayerMoveTests.cpp` (Tests anhängen)

**Interfaces:**
- Consumes: `LAMove::ComputeMaxSpeed`, `LAMove::ClampHorizontalSpeed`, `LAMove::IsWithinWindow`.
- Produces: `ULACharacterMovementComponent` mit `SetWantsSprint(bool)`, `SetWantsSlow(bool)`, `bool WantsSprint() const`, `bool WantsSlow() const`, `float GetSprintSpeed() const`, `bool CanCoyoteJump() const`; Editor-Felder `WalkSpeed`, `SprintMultiplier`, `SlowMultiplier`, `HopSpeedCapMultiplier`, `CoyoteTime`. Dazu `FLASavedMove` (Felder `bSavedWantsSprint`, `bSavedWantsSlow`).

- [ ] **Step 1: Tests anhängen** (in `LAPlayerMoveTests.cpp` vor `#endif`; oben `#include "Player/LACharacterMovementComponent.h"` und `#include "UObject/Package.h"` ergänzen)

```cpp
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASavedMoveFlagsTest, "LastArrow.PlayerMove.SavedMoveCarriesSprintAndSlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASavedMoveFlagsTest::RunTest(const FString& Parameters)
{
	FLASavedMove Move;
	TestEqual(TEXT("keine Flags"), static_cast<int32>(Move.GetCompressedFlags() & (FSavedMove_Character::FLAG_Custom_0 | FSavedMove_Character::FLAG_Custom_1)), 0);
	Move.bSavedWantsSprint = true;
	TestTrue(TEXT("Sprint = Custom_0"), (Move.GetCompressedFlags() & FSavedMove_Character::FLAG_Custom_0) != 0);
	TestTrue(TEXT("Sprint setzt nicht Custom_1"), (Move.GetCompressedFlags() & FSavedMove_Character::FLAG_Custom_1) == 0);
	Move.bSavedWantsSlow = true;
	TestTrue(TEXT("Spannen = Custom_1"), (Move.GetCompressedFlags() & FSavedMove_Character::FLAG_Custom_1) != 0);
	Move.Clear();
	TestFalse(TEXT("Clear setzt Sprint zurück"), Move.bSavedWantsSprint);
	TestFalse(TEXT("Clear setzt Spannen zurück"), Move.bSavedWantsSlow);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAMovementComponentTest, "LastArrow.PlayerMove.ComponentDefaultsAndFlags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAMovementComponentTest::RunTest(const FString& Parameters)
{
	ULACharacterMovementComponent* Move = NewObject<ULACharacterMovementComponent>(GetTransientPackage());
	TestEqual(TEXT("Lauftempo"), Move->MaxWalkSpeed, 650.f);
	TestEqual(TEXT("Beschleunigung"), Move->MaxAcceleration, 4096.f);
	TestEqual(TEXT("Luftkontrolle"), Move->AirControl, 0.6f);
	TestEqual(TEXT("Sprung"), Move->JumpZVelocity, 560.f);
	TestEqual(TEXT("Schwerkraft"), Move->GravityScale, 1.6f);
	TestEqual(TEXT("Gehen"), Move->GetMaxSpeed(), 650.f);

	Move->SetWantsSprint(true);
	TestEqual(TEXT("Sprint"), Move->GetMaxSpeed(), 877.5f, 0.01f);
	TestEqual(TEXT("Sprint-Tempo"), Move->GetSprintSpeed(), 877.5f, 0.01f);
	Move->SetWantsSlow(true);
	TestEqual(TEXT("Spannen schlägt Sprint"), Move->GetMaxSpeed(), 520.f, 0.01f);

	// Flags vom Server-Replay übernehmen (ohne Charakter, deshalb muss die Komponente sie vor Super lesen)
	Move->UpdateFromCompressedFlags(FSavedMove_Character::FLAG_Custom_0);
	TestTrue(TEXT("Sprint aus Flags"), Move->WantsSprint());
	TestFalse(TEXT("Spannen aus Flags"), Move->WantsSlow());
	Move->UpdateFromCompressedFlags(0);
	TestFalse(TEXT("Sprint zurückgesetzt"), Move->WantsSprint());
	return true;
}
```

- [ ] **Step 2: Bauen, Fehlschlag prüfen.** Erwartet: fehlender Header `Player/LACharacterMovementComponent.h`.

- [ ] **Step 3: Komponente schreiben**

`Source/LastArrow/Player/LACharacterMovementComponent.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "LACharacterMovementComponent.generated.h"

/** Gespeicherte Bewegung mit Sprint- und Spann-Flag, damit Client und Server dasselbe rechnen (Architektur 7.1). */
class FLASavedMove : public FSavedMove_Character
{
public:
	typedef FSavedMove_Character Super;

	FLASavedMove()
		: bSavedWantsSprint(false)
		, bSavedWantsSlow(false)
	{
	}

	virtual void Clear() override;
	virtual uint8 GetCompressedFlags() const override;
	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override;
	virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override;
	virtual void PrepMoveFor(ACharacter* C) override;

	uint8 bSavedWantsSprint : 1;
	uint8 bSavedWantsSlow : 1;
};

class FLANetworkPredictionData_Client : public FNetworkPredictionData_Client_Character
{
public:
	typedef FNetworkPredictionData_Client_Character Super;

	FLANetworkPredictionData_Client(const UCharacterMovementComponent& ClientMovement)
		: Super(ClientMovement)
	{
	}

	virtual FSavedMovePtr AllocateNewMove() override;
};

/**
 * Straffe Shooter-Bewegung: Tempo je Zustand (Gehen, Sprint, Spannen), Deckel fürs Hüpfen und Kantensprung.
 * Auto-Hop und Sprung-Puffer entscheidet der Charakter beim lokalen Spieler; der Sprung selbst läuft
 * über das normale, vorhergesagte bPressedJump.
 */
UCLASS()
class LASTARROW_API ULACharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	ULACharacterMovementComponent();

	virtual float GetMaxSpeed() const override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	using UCharacterMovementComponent::DoJump;
	virtual bool DoJump(bool bReplayingMoves, float DeltaTime) override;
	virtual void PhysFalling(float DeltaTime, int32 Iterations) override;

	void SetWantsSprint(bool bNewWantsSprint) { bWantsToSprint = bNewWantsSprint; }
	void SetWantsSlow(bool bNewWantsSlow) { bWantsToSlow = bNewWantsSlow; }
	bool WantsSprint() const { return bWantsToSprint; }
	bool WantsSlow() const { return bWantsToSlow; }

	float GetSprintSpeed() const { return WalkSpeed * SprintMultiplier; }
	float GetHopSpeedCap() const { return GetSprintSpeed() * HopSpeedCapMultiplier; }

	/** Kurz nach dem Verlassen einer Kante darf noch gesprungen werden. */
	bool CanCoyoteJump() const;

	UPROPERTY(EditAnywhere, Category = "DD Movement", meta = (ClampMin = "100")) float WalkSpeed = 650.f;
	UPROPERTY(EditAnywhere, Category = "DD Movement", meta = (ClampMin = "1")) float SprintMultiplier = 1.35f;
	UPROPERTY(EditAnywhere, Category = "DD Movement", meta = (ClampMin = "0.1")) float SlowMultiplier = 0.8f;
	UPROPERTY(EditAnywhere, Category = "DD Movement", meta = (ClampMin = "1")) float HopSpeedCapMultiplier = 1.15f;
	UPROPERTY(EditAnywhere, Category = "DD Movement", meta = (ClampMin = "0")) float CoyoteTime = 0.1f;

	uint8 bWantsToSprint : 1;
	uint8 bWantsToSlow : 1;

private:
	float TimeInAir = 0.f;
	bool bCoyoteAvailable = false;
};
```

`Source/LastArrow/Player/LACharacterMovementComponent.cpp`:

```cpp
#include "Player/LACharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "Player/LAMovementMath.h"

// ---------- FLASavedMove ----------

void FLASavedMove::Clear()
{
	Super::Clear();
	bSavedWantsSprint = false;
	bSavedWantsSlow = false;
}

uint8 FLASavedMove::GetCompressedFlags() const
{
	uint8 Result = Super::GetCompressedFlags();
	if (bSavedWantsSprint)
	{
		Result |= FLAG_Custom_0;
	}
	if (bSavedWantsSlow)
	{
		Result |= FLAG_Custom_1;
	}
	return Result;
}

bool FLASavedMove::CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const
{
	const FLASavedMove* Other = static_cast<const FLASavedMove*>(NewMove.Get());
	if (bSavedWantsSprint != Other->bSavedWantsSprint || bSavedWantsSlow != Other->bSavedWantsSlow)
	{
		return false;
	}
	return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
}

void FLASavedMove::SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData)
{
	Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
	if (const ULACharacterMovementComponent* Move = Cast<ULACharacterMovementComponent>(C->GetCharacterMovement()))
	{
		bSavedWantsSprint = Move->bWantsToSprint;
		bSavedWantsSlow = Move->bWantsToSlow;
	}
}

void FLASavedMove::PrepMoveFor(ACharacter* C)
{
	Super::PrepMoveFor(C);
	if (ULACharacterMovementComponent* Move = Cast<ULACharacterMovementComponent>(C->GetCharacterMovement()))
	{
		Move->bWantsToSprint = bSavedWantsSprint;
		Move->bWantsToSlow = bSavedWantsSlow;
	}
}

FSavedMovePtr FLANetworkPredictionData_Client::AllocateNewMove()
{
	return FSavedMovePtr(new FLASavedMove());
}

// ---------- ULACharacterMovementComponent ----------

ULACharacterMovementComponent::ULACharacterMovementComponent()
	: bWantsToSprint(false)
	, bWantsToSlow(false)
{
	MaxWalkSpeed = WalkSpeed;
	MaxAcceleration = 4096.f;
	BrakingDecelerationWalking = 4096.f;
	GroundFriction = 8.f;
	AirControl = 0.6f;
	JumpZVelocity = 560.f;
	GravityScale = 1.6f;
}

float ULACharacterMovementComponent::GetMaxSpeed() const
{
	switch (MovementMode)
	{
	case MOVE_Walking:
	case MOVE_NavWalking:
	case MOVE_Falling:
		return LAMove::ComputeMaxSpeed(WalkSpeed, SprintMultiplier, SlowMultiplier, bWantsToSprint, bWantsToSlow);
	default:
		return Super::GetMaxSpeed();
	}
}

FNetworkPredictionData_Client* ULACharacterMovementComponent::GetPredictionData_Client() const
{
	check(PawnOwner != nullptr);
	if (ClientPredictionData == nullptr)
	{
		ULACharacterMovementComponent* MutableThis = const_cast<ULACharacterMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FLANetworkPredictionData_Client(*this);
		MutableThis->ClientPredictionData->MaxSmoothNetUpdateDist = 92.f;
		MutableThis->ClientPredictionData->NoSmoothNetUpdateDist = 140.f;
	}
	return ClientPredictionData;
}

void ULACharacterMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	// Vor Super lesen: Super kehrt ohne Charakter früh zurück
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsToSlow = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
	Super::UpdateFromCompressedFlags(Flags);
}

void ULACharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);

	const bool bLeftGround = MovementMode == MOVE_Falling
		&& (PreviousMovementMode == MOVE_Walking || PreviousMovementMode == MOVE_NavWalking);
	if (bLeftGround)
	{
		TimeInAir = 0.f;
		bCoyoteAvailable = true;   // von der Kante gelaufen; ein echter Sprung nimmt es in DoJump wieder weg
	}
	else if (MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking)
	{
		TimeInAir = 0.f;
		bCoyoteAvailable = false;
	}
}

bool ULACharacterMovementComponent::DoJump(bool bReplayingMoves, float DeltaTime)
{
	bCoyoteAvailable = false;
	const bool bJumped = Super::DoJump(bReplayingMoves, DeltaTime);
	if (bJumped)
	{
		Velocity = LAMove::ClampHorizontalSpeed(Velocity, GetHopSpeedCap());
	}
	return bJumped;
}

void ULACharacterMovementComponent::PhysFalling(float DeltaTime, int32 Iterations)
{
	TimeInAir += DeltaTime;
	Super::PhysFalling(DeltaTime, Iterations);
}

bool ULACharacterMovementComponent::CanCoyoteJump() const
{
	return bCoyoteAvailable && IsFalling() && LAMove::IsWithinWindow(TimeInAir, CoyoteTime);
}
```

- [ ] **Step 4: Bauen und alle Tests ausführen.** Erwartet: 2 neue Tests grün, alle früheren grün. Meldet der Compiler Probleme mit den Namen der Flags oder von `DoJump`, gegen `Engine/Source/Runtime/Engine/Classes/GameFramework/CharacterMovementComponent.h` (Zeilen ~1468, ~3128) abgleichen.

- [ ] **Step 5: Checkpoint.**

---

### Task 3: Charakter auf die neue Bewegung umstellen

**Files:**
- Modify: `Source/LastArrow/Player/LAPlayerCharacter.h`, `.cpp`

**Interfaces:**
- Consumes: `ULACharacterMovementComponent` (Task 2), `LAMove::ShouldAutoJump` (Task 1), `ULABowComponent::IsCharging/IsAiming`.
- Produces: `ALAPlayerCharacter(const FObjectInitializer&)`; Eingabe `JumpPressed()/JumpReleased()`; Editor-Felder `bAutoHop`, `JumpBufferTime`; überschriebenes `CanJumpInternal_Implementation()`.

Bestehende Teile, die **entfallen**: die Felder `WalkSpeed`, `SprintMultiplier`, `ChargingMultiplier`, die Funktionen `UpdateMoveSpeed`, `Server_SetMoveState`, `ApplyMoveState` und die Zustände `bSprinting`, `bSlowed`; in Konstruktor und `BeginPlay` die Zeilen mit `MaxWalkSpeed`; in `SetupPlayerInputComponent` die Bindung von `JumpAction` an `ACharacter::Jump/StopJumping`.

- [ ] **Step 1: Header anpassen**

In `LAPlayerCharacter.h`: Konstruktor ersetzen durch `ALAPlayerCharacter(const FObjectInitializer& ObjectInitializer);`, `virtual bool CanJumpInternal_Implementation() const override;` im `public`-Abschnitt ergänzen, die Felder der Gruppe „Movement“ (`WalkSpeed`, `SprintMultiplier`, `ChargingMultiplier`) ersetzen durch:

```cpp
	/** Leertaste gehalten = direkt nach der Landung wieder abspringen. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement") bool bAutoHop = true;
	/** So lange vor der Landung gedrückt zählt der Sprung noch. */
	UPROPERTY(EditDefaultsOnly, Category = "Movement", meta = (ClampMin = "0")) float JumpBufferTime = 0.1f;
```

Im `private`-Abschnitt entfallen `UpdateMoveSpeed`, `Server_SetMoveState`, `ApplyMoveState`, `bSprinting`, `bSlowed`; stattdessen:

```cpp
	void JumpPressed();
	void JumpReleased();

	bool bJumpHeld = false;
	double JumpPressedTime = -1000.0;
```

(`bWantsSprint` bleibt.)

- [ ] **Step 2: Implementierung anpassen**

In `LAPlayerCharacter.cpp`: Include `#include "Player/LACharacterMovementComponent.h"` und `#include "Player/LAMovementMath.h"` ergänzen. Konstruktor:

```cpp
ALAPlayerCharacter::ALAPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<ULACharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
```
Die Zeile `GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;` im Konstruktor und in `BeginPlay` löschen. In `SetupPlayerInputComponent` den Block `if (JumpAction) { ... }` ersetzen durch:

```cpp
	if (JumpAction)
	{
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ALAPlayerCharacter::JumpPressed);
		Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ALAPlayerCharacter::JumpReleased);
		Input->BindAction(JumpAction, ETriggerEvent::Canceled, this, &ALAPlayerCharacter::JumpReleased);
	}
```
`UpdateMoveSpeed`, `Server_SetMoveState_Implementation`, `ApplyMoveState` löschen; in `Tick` den Aufruf `UpdateMoveSpeed();` ersetzen durch:

```cpp
	if (ULACharacterMovementComponent* Move = Cast<ULACharacterMovementComponent>(GetCharacterMovement()))
	{
		const bool bSlowed = Bow->IsCharging();
		Move->SetWantsSlow(bSlowed);
		Move->SetWantsSprint(bWantsSprint && !bSlowed && !Bow->IsAiming());

		// Auto-Hop und Sprung-Puffer: Jump() setzt bPressedJump, das als Flag in die vorhergesagte Bewegung geht
		if (LAMove::ShouldAutoJump(Move->IsMovingOnGround(), bPressedJump, bAutoHop, bJumpHeld,
			GetWorld()->GetTimeSeconds(), JumpPressedTime, JumpBufferTime))
		{
			Jump();
			JumpPressedTime = -1000.0;   // Puffer verbraucht
		}
	}
```
und am Dateiende ergänzen:

```cpp
void ALAPlayerCharacter::JumpPressed()
{
	bJumpHeld = true;
	JumpPressedTime = GetWorld()->GetTimeSeconds();
	Jump();
}

void ALAPlayerCharacter::JumpReleased()
{
	bJumpHeld = false;
	StopJumping();
}

bool ALAPlayerCharacter::CanJumpInternal_Implementation() const
{
	if (Super::CanJumpInternal_Implementation())
	{
		return true;
	}
	// Kantensprung: kurz nach dem Verlassen einer Kante noch springen
	const ULACharacterMovementComponent* Move = Cast<ULACharacterMovementComponent>(GetCharacterMovement());
	return Move && Move->CanCoyoteJump();
}
```

- [ ] **Step 3: Bauen und alle Tests ausführen.** Erwartet: `Result: Succeeded`, alle Tests grün (jetzt 27).

- [ ] **Step 4: Checkpoint.** Das Gefühl (Straffheit, Hop, Kantensprung) prüft Task 7 im PIE.

---

### Task 4: Mathematik der Bogen-Anzeige

**Files:**
- Create: `Source/LastArrow/Weapons/LABowViewMath.h`
- Test: `Source/LastArrow/Tests/LABowViewTests.cpp`

**Interfaces:**
- Produces: `FLABowShape { HalfHeight=45, Sag=8, MaxDraw=32, ArrowLength=70 }`, `FLABowPoseSettings` (siehe Code), `LABowView::TipLocal(const FLABowShape&, bool bUpper) -> FVector`, `LABowView::NockLocal(const FLABowShape&, float Pull01) -> FVector`, `LABowView::FSegment { FVector Mid; FRotator Rotation; float Length; }`, `LABowView::MakeSegment(const FVector& A, const FVector& B) -> FSegment`, `LABowView::NextPull(float Pull, float Charge, bool bCharging, float DeltaTime, float ReleaseTime) -> float`, `LABowView::ComputePose(const FLABowPoseSettings&, float AimAlpha, float SprintAlpha, float BobPhase, float Speed01, float LandKick) -> FTransform`.

- [ ] **Step 1: Tests schreiben**

`Source/LastArrow/Tests/LABowViewTests.cpp`:

```cpp
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Weapons/LABowViewMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowNockTest, "LastArrow.BowView.NockAndTips",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowNockTest::RunTest(const FString& Parameters)
{
	const FLABowShape Shape;
	TestTrue(TEXT("obere Spitze"), LABowView::TipLocal(Shape, true).Equals(FVector(-8.f, 0.f, 45.f)));
	TestTrue(TEXT("untere Spitze"), LABowView::TipLocal(Shape, false).Equals(FVector(-8.f, 0.f, -45.f)));
	// Review Focus 4
	TestTrue(TEXT("ungespannt: Sehne gerade"), LABowView::NockLocal(Shape, 0.f).Equals(FVector(-8.f, 0.f, 0.f)));
	TestTrue(TEXT("voll gespannt"), LABowView::NockLocal(Shape, 1.f).Equals(FVector(-40.f, 0.f, 0.f)));
	TestTrue(TEXT("über 1 wird begrenzt"), LABowView::NockLocal(Shape, 3.f).Equals(FVector(-40.f, 0.f, 0.f)));
	TestTrue(TEXT("unter 0 wird begrenzt"), LABowView::NockLocal(Shape, -1.f).Equals(FVector(-8.f, 0.f, 0.f)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowSegmentTest, "LastArrow.BowView.StringSegments",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowSegmentTest::RunTest(const FString& Parameters)
{
	const FLABowShape Shape;
	const FVector Upper = LABowView::TipLocal(Shape, true);

	const LABowView::FSegment Straight = LABowView::MakeSegment(Upper, LABowView::NockLocal(Shape, 0.f));
	TestEqual(TEXT("gerade: Länge"), Straight.Length, 45.f, 0.01f);
	TestTrue(TEXT("gerade: Mitte"), Straight.Mid.Equals(FVector(-8.f, 0.f, 22.5f), 0.01f));

	const FVector Nock = LABowView::NockLocal(Shape, 1.f);
	const LABowView::FSegment Pulled = LABowView::MakeSegment(Upper, Nock);
	TestEqual(TEXT("gespannt: Länge"), Pulled.Length, FMath::Sqrt(45.f * 45.f + 32.f * 32.f), 0.01f);
	// Die Z-Achse des Meshes zeigt von A nach B (Sehnen-Mesh ist ein Zylinder entlang Z)
	const FVector Axis = Pulled.Rotation.RotateVector(FVector::UpVector);
	TestTrue(TEXT("gespannt: Richtung"), Axis.Equals((Nock - Upper).GetSafeNormal(), 0.001f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowPullTest, "LastArrow.BowView.PullFollowsChargeAndSnapsBack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowPullTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("folgt der Spannung"), LABowView::NextPull(0.2f, 0.7f, true, 0.016f, 0.08f), 0.7f);
	TestEqual(TEXT("Loslassen: halb zurück"), LABowView::NextPull(1.f, 0.f, false, 0.04f, 0.08f), 0.5f, 0.001f);
	// Review Focus 4: bleibt nicht im Zwischenwert hängen
	float Pull = 1.f;
	for (int32 Frame = 0; Frame < 10; ++Frame)
	{
		Pull = LABowView::NextPull(Pull, 0.f, false, 0.016f, 0.08f);
	}
	TestEqual(TEXT("nach 160 ms ganz zurück"), Pull, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowPoseTest, "LastArrow.BowView.PoseAimSprintBob",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowPoseTest::RunTest(const FString& Parameters)
{
	const FLABowPoseSettings Settings;
	const FTransform Rest = LABowView::ComputePose(Settings, 0.f, 0.f, 0.f, 0.f, 0.f);
	const FTransform Aim = LABowView::ComputePose(Settings, 1.f, 0.f, 0.f, 0.f, 0.f);
	const FTransform Sprint = LABowView::ComputePose(Settings, 0.f, 1.f, 0.f, 0.f, 0.f);

	TestTrue(TEXT("Ruhelage = Einstellung"), Rest.GetLocation().Equals(Settings.RestLocation, 0.01f));
	TestEqual(TEXT("Zielen: Bildmitte"), Aim.GetLocation().Y, Settings.AimLocation.Y, 0.01f);
	TestTrue(TEXT("Sprint senkt den Bogen"), Sprint.GetLocation().Z < Rest.GetLocation().Z);

	const FTransform BobA = LABowView::ComputePose(Settings, 0.f, 0.f, 0.3f, 0.f, 0.f);
	TestTrue(TEXT("Stillstand: kein Wackeln"), BobA.GetLocation().Equals(Rest.GetLocation(), 0.01f));
	const FTransform BobB = LABowView::ComputePose(Settings, 0.f, 0.f, 1.2f, 1.f, 0.f);
	TestFalse(TEXT("Laufen: wackelt"), BobB.GetLocation().Equals(Rest.GetLocation(), 0.01f));

	const FTransform Kick = LABowView::ComputePose(Settings, 0.f, 0.f, 0.f, 0.f, 1.f);
	TestTrue(TEXT("Landeruck senkt den Bogen"), Kick.GetLocation().Z < Rest.GetLocation().Z);
	return true;
}

#endif
```

- [ ] **Step 2: Bauen, Fehlschlag prüfen.** Erwartet: fehlender Header `Weapons/LABowViewMath.h`.

- [ ] **Step 3: Mathematik schreiben**

`Source/LastArrow/Weapons/LABowViewMath.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Math/RotationMatrix.h"

/**
 * Form des Bogens im lokalen Raum des Bogen-Meshes: Griff im Ursprung, +X = Schussrichtung, Arme entlang Z.
 * Die Spitzen liegen Richtung Schütze (-X), die Sehne spannt zwischen ihnen.
 */
struct FLABowShape
{
	float HalfHeight = 45.f;
	float Sag = 8.f;
	float MaxDraw = 32.f;
	float ArrowLength = 70.f;
};

/** Haltung des Bogens vor der Kamera (Kamera-Raum, X = vorwärts, Y = rechts, Z = oben). */
struct FLABowPoseSettings
{
	FVector RestLocation = FVector(38.f, 20.f, -24.f);
	FRotator RestRotation = FRotator(0.f, 0.f, -8.f);
	FVector AimLocation = FVector(32.f, 0.f, -12.f);
	FRotator AimRotation = FRotator(0.f, 0.f, 0.f);
	FVector SprintLocation = FVector(26.f, 28.f, -38.f);
	FRotator SprintRotation = FRotator(-24.f, 14.f, -20.f);
	float BobAmplitude = 0.8f;
	float LandKickDistance = 5.f;
};

namespace LABowView
{
	inline FVector TipLocal(const FLABowShape& Shape, bool bUpper)
	{
		return FVector(-Shape.Sag, 0.f, bUpper ? Shape.HalfHeight : -Shape.HalfHeight);
	}

	/** Mitte der Sehne: bei 0 gerade zwischen den Spitzen, bei 1 voll zurückgezogen. */
	inline FVector NockLocal(const FLABowShape& Shape, float Pull01)
	{
		return FVector(-Shape.Sag - Shape.MaxDraw * FMath::Clamp(Pull01, 0.f, 1.f), 0.f, 0.f);
	}

	/** Ein Sehnenstück als Zylinder-Mesh entlang Z: Mitte, Drehung (Z-Achse von A nach B) und Länge. */
	struct FSegment
	{
		FVector Mid = FVector::ZeroVector;
		FRotator Rotation = FRotator::ZeroRotator;
		float Length = 0.f;
	};

	inline FSegment MakeSegment(const FVector& A, const FVector& B)
	{
		FSegment Segment;
		Segment.Mid = (A + B) * 0.5f;
		Segment.Length = FVector::Dist(A, B);
		Segment.Rotation = Segment.Length > UE_SMALL_NUMBER ? FRotationMatrix::MakeFromZ(B - A).Rotator() : FRotator::ZeroRotator;
		return Segment;
	}

	/** Beim Spannen folgt die Sehne der Spannung, beim Loslassen schnellt sie in ReleaseTime zurück. */
	inline float NextPull(float Pull, float Charge, bool bCharging, float DeltaTime, float ReleaseTime)
	{
		if (bCharging)
		{
			return FMath::Clamp(Charge, 0.f, 1.f);
		}
		return FMath::Max(0.f, Pull - DeltaTime / FMath::Max(ReleaseTime, UE_SMALL_NUMBER));
	}

	inline FTransform ComputePose(const FLABowPoseSettings& Pose, float AimAlpha, float SprintAlpha,
		float BobPhase, float Speed01, float LandKick)
	{
		FVector Location = FMath::Lerp(Pose.RestLocation, Pose.AimLocation, AimAlpha);
		Location = FMath::Lerp(Location, Pose.SprintLocation, SprintAlpha);

		FQuat Rotation = FQuat::Slerp(Pose.RestRotation.Quaternion(), Pose.AimRotation.Quaternion(), AimAlpha);
		Rotation = FQuat::Slerp(Rotation, Pose.SprintRotation.Quaternion(), SprintAlpha);

		// Beim Zielen wackelt der Bogen kaum
		const float BobScale = Pose.BobAmplitude * Speed01 * (1.f - 0.8f * AimAlpha);
		Location.Z += FMath::Sin(BobPhase * 2.f) * BobScale;
		Location.Y += FMath::Sin(BobPhase) * BobScale * 0.6f;
		Location.Z -= LandKick * Pose.LandKickDistance;

		return FTransform(Rotation, Location);
	}
}
```

- [ ] **Step 4: Bauen und alle Tests ausführen.** Erwartet: 4 neue Tests grün, alle früheren grün (31).

- [ ] **Step 5: Checkpoint.**

---

### Task 5: `ULABowViewComponent` und Einbau in den Charakter

**Files:**
- Create: `Source/LastArrow/Weapons/LABowViewComponent.h`, `.cpp`
- Modify: `Source/LastArrow/Player/LAPlayerCharacter.h`, `.cpp`

**Interfaces:**
- Consumes: `LABowView::*`, `FLABowShape`, `FLABowPoseSettings` (Task 4), `ULABowComponent` (`GetCharge`, `IsCharging`, `IsAiming`, `SetMuzzle`), `ULACharacterMovementComponent::GetSprintSpeed/WantsSprint/IsMovingOnGround` (Task 2).
- Produces: `FLABowViewInput { float Charge; bool bCharging; bool bAiming; bool bSprinting; float Speed01; }`, `ULABowViewComponent::UpdateView(float, const FLABowViewInput&)`, `NotifyLanded()`, `GetBowMesh() -> UStaticMeshComponent*`.

Die Assets (`SM_LABow` usw.) entstehen erst in Task 6. Bis dahin lädt die Komponente nichts und bleibt unsichtbar (Review Focus 5).

- [ ] **Step 1: Komponente schreiben**

`Source/LastArrow/Weapons/LABowViewComponent.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Weapons/LABowViewMath.h"
#include "LABowViewComponent.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

struct FLABowViewInput
{
	float Charge = 0.f;
	bool bCharging = false;
	bool bAiming = false;
	bool bSprinting = false;
	/** Tempo am Boden relativ zum Sprint-Tempo, 0..1 (0 in der Luft). */
	float Speed01 = 0.f;
};

/**
 * Sichtbarer Bogen mit Sehne und aufgelegtem Pfeil (Architektur 7.2). Nur der lokale Spieler sieht ihn,
 * der Charakter ruft UpdateView nur dort auf. Fehlen die Mesh-Assets, bleibt alles unsichtbar.
 */
UCLASS(ClassGroup = (LastArrow), meta = (BlueprintSpawnableComponent))
class LASTARROW_API ULABowViewComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	ULABowViewComponent();

	UStaticMeshComponent* GetBowMesh() const { return BowMesh; }

	void UpdateView(float DeltaSeconds, const FLABowViewInput& Input);
	/** Kurzer Ruck nach unten beim Landen. */
	void NotifyLanded() { LandKick = 1.f; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "BowView") TObjectPtr<UStaticMeshComponent> BowMesh;
	UPROPERTY(VisibleAnywhere, Category = "BowView") TObjectPtr<UStaticMeshComponent> StringUpper;
	UPROPERTY(VisibleAnywhere, Category = "BowView") TObjectPtr<UStaticMeshComponent> StringLower;
	UPROPERTY(VisibleAnywhere, Category = "BowView") TObjectPtr<UStaticMeshComponent> ArrowMesh;

	UPROPERTY(EditDefaultsOnly, Category = "BowView") TSoftObjectPtr<UStaticMesh> BowMeshAsset;
	UPROPERTY(EditDefaultsOnly, Category = "BowView") TSoftObjectPtr<UStaticMesh> StringMeshAsset;
	UPROPERTY(EditDefaultsOnly, Category = "BowView") TSoftObjectPtr<UStaticMesh> ArrowMeshAsset;

	/** Höhe des Sehnen-Meshes in Einheiten (SM_LABowString ist 100 hoch). */
	UPROPERTY(EditDefaultsOnly, Category = "BowView", meta = (ClampMin = "1")) float StringMeshHeight = 100.f;
	UPROPERTY(EditDefaultsOnly, Category = "BowView", meta = (ClampMin = "0.01")) float StringReleaseTime = 0.08f;

	FLABowShape Shape;
	FLABowPoseSettings PoseSettings;

private:
	void ApplyMeshes();
	void PlaceString(UStaticMeshComponent* Component, const FVector& TipLocal, const FVector& NockLocal) const;

	float Pull = 0.f;
	float AimAlpha = 0.f;
	float SprintAlpha = 0.f;
	float BobPhase = 0.f;
	float LandKick = 0.f;
};
```

`Source/LastArrow/Weapons/LABowViewComponent.cpp`:

```cpp
#include "Weapons/LABowViewComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace
{
	UStaticMeshComponent* MakePart(ULABowViewComponent* Owner, USceneComponent* Parent, const TCHAR* Name)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCastShadow(false);
		Part->SetOnlyOwnerSee(true);
		Part->SetVisibility(false);   // sichtbar erst, wenn das Mesh geladen ist
		return Part;
	}
}

ULABowViewComponent::ULABowViewComponent()
{
	PrimaryComponentTick.bCanEverTick = false;   // der Charakter ruft UpdateView

	BowMesh = MakePart(this, this, TEXT("BowMesh"));
	StringUpper = MakePart(this, BowMesh, TEXT("StringUpper"));
	StringLower = MakePart(this, BowMesh, TEXT("StringLower"));
	ArrowMesh = MakePart(this, BowMesh, TEXT("ArrowMesh"));

	BowMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Bow/SM_LABow.SM_LABow")));
	StringMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Bow/SM_LABowString.SM_LABowString")));
	ArrowMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/LastArrow/Art/Bow/SM_LAArrowNocked.SM_LAArrowNocked")));
}

void ULABowViewComponent::BeginPlay()
{
	Super::BeginPlay();
	ApplyMeshes();
}

void ULABowViewComponent::ApplyMeshes()
{
	// Fehlende Assets sind kein Fehler: der Bogen bleibt dann unsichtbar (vor dem ersten LABuildBow)
	auto Apply = [](UStaticMeshComponent* Component, const TSoftObjectPtr<UStaticMesh>& Asset)
	{
		UStaticMesh* Mesh = Asset.LoadSynchronous();
		if (Mesh)
		{
			Component->SetStaticMesh(Mesh);
			Component->SetVisibility(true);
		}
	};
	Apply(BowMesh, BowMeshAsset);
	Apply(StringUpper, StringMeshAsset);
	Apply(StringLower, StringMeshAsset);
	Apply(ArrowMesh, ArrowMeshAsset);
	ArrowMesh->SetVisibility(false);   // nur beim Spannen
}

void ULABowViewComponent::PlaceString(UStaticMeshComponent* Component, const FVector& TipLocal, const FVector& NockLocal) const
{
	const LABowView::FSegment Segment = LABowView::MakeSegment(TipLocal, NockLocal);
	Component->SetRelativeLocationAndRotation(Segment.Mid, Segment.Rotation);
	Component->SetRelativeScale3D(FVector(1.f, 1.f, Segment.Length / StringMeshHeight));
}

void ULABowViewComponent::UpdateView(float DeltaSeconds, const FLABowViewInput& Input)
{
	if (!BowMesh->GetStaticMesh())
	{
		return;
	}

	AimAlpha = FMath::FInterpTo(AimAlpha, Input.bAiming ? 1.f : 0.f, DeltaSeconds, 12.f);
	SprintAlpha = FMath::FInterpTo(SprintAlpha, Input.bSprinting ? 1.f : 0.f, DeltaSeconds, 8.f);
	LandKick = FMath::FInterpTo(LandKick, 0.f, DeltaSeconds, 10.f);
	BobPhase += DeltaSeconds * (5.f + 4.f * Input.Speed01);
	Pull = LABowView::NextPull(Pull, Input.Charge, Input.bCharging, DeltaSeconds, StringReleaseTime);

	BowMesh->SetRelativeTransform(LABowView::ComputePose(PoseSettings, AimAlpha, SprintAlpha, BobPhase, Input.Speed01, LandKick));

	const FVector Nock = LABowView::NockLocal(Shape, Pull);
	PlaceString(StringUpper, LABowView::TipLocal(Shape, true), Nock);
	PlaceString(StringLower, LABowView::TipLocal(Shape, false), Nock);

	if (ArrowMesh->GetStaticMesh())
	{
		ArrowMesh->SetVisibility(Input.bCharging);
		ArrowMesh->SetRelativeLocation(Nock);
	}
}
```

- [ ] **Step 2: Charakter umstellen**

In `LAPlayerCharacter.h`: Forward-Deklaration `class ULABowViewComponent;` ergänzen (und `class UStaticMeshComponent;` kann entfallen, falls nicht mehr gebraucht); das Feld `BowMesh` ersetzen durch

```cpp
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player") TObjectPtr<ULABowViewComponent> BowView;
```
und `virtual void Landed(const FHitResult& Hit) override;` im `protected`-Abschnitt ergänzen.

In `LAPlayerCharacter.cpp`: Includes `#include "Weapons/LABowViewComponent.h"` ergänzen; im Konstruktor den Block „BowMesh“ (fünf Zeilen `BowMesh = ...` bis `BowMesh->SetOnlyOwnerSee(true)`) ersetzen durch:

```cpp
	// Sichtbarer Bogen hängt an der Kamera; Meshes kommen aus /Game/LastArrow/Art/Bow (Editor-Befehl LABuildBow)
	BowView = CreateDefaultSubobject<ULABowViewComponent>(TEXT("BowView"));
	BowView->SetupAttachment(Camera);
```
`BeginPlay` ersetzen durch:

```cpp
void ALAPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	UStaticMeshComponent* BowMesh = BowView->GetBowMesh();
	if (BowMesh->GetStaticMesh() && BowMesh->DoesSocketExist(TEXT("Muzzle")))
	{
		Bow->SetMuzzle(BowMesh, TEXT("Muzzle"));
	}
}
```
In `Tick` nach der Zeile mit `SetFieldOfView(...)` und vor dem Block mit `Move` ergänzen:

```cpp
	if (const ULACharacterMovementComponent* Move = Cast<ULACharacterMovementComponent>(GetCharacterMovement()))
	{
		FLABowViewInput View;
		View.Charge = Bow->GetCharge();
		View.bCharging = Bow->IsCharging();
		View.bAiming = Bow->IsAiming();
		View.bSprinting = Move->WantsSprint();
		View.Speed01 = Move->IsMovingOnGround()
			? FMath::Clamp(GetVelocity().Size2D() / FMath::Max(Move->GetSprintSpeed(), 1.f), 0.f, 1.f)
			: 0.f;
		BowView->UpdateView(DeltaSeconds, View);
	}
```
und am Dateiende:

```cpp
void ALAPlayerCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (IsLocallyControlled())
	{
		BowView->NotifyLanded();
	}
}
```

- [ ] **Step 3: Bauen und alle Tests ausführen.** Erwartet: `Result: Succeeded`, alle 31 Tests grün.

- [ ] **Step 4: Checkpoint.**

---

### Task 6: Editor-Befehl `LABuildBow` (Modelle und Materialien)

**Files:**
- Modify: `LastArrow.uproject` (Plugin `GeometryScripting` aktivieren)
- Modify: `Source/LastArrowEditor/LastArrowEditor.Build.cs`
- Create: `Source/LastArrowEditor/LABuildBowCommandlet.h`, `.cpp`

**Interfaces:**
- Consumes: `FLABowShape` (Task 4).
- Produces: Assets unter `/Game/LastArrow/Art/Bow/`: `SM_LABow` (Socket `Muzzle`), `SM_LABowString` (Zylinder, 100 hoch, entlang Z, Mitte im Ursprung), `SM_LAArrowNocked` (Schwanz im Ursprung, Spitze bei +X 70), Materialien `M_LAWood`, `M_LALeather`, `M_LAMetal`, `M_LAFeather`, `M_LAString`.

- [ ] **Step 1: Plugin und Module eintragen**

In `LastArrow.uproject` im Array `Plugins` einen Eintrag ergänzen:

```json
		{
			"Name": "GeometryScripting",
			"Enabled": true
		},
```
In `LastArrowEditor.Build.cs` die Modulliste erweitern um `"GeometryScriptingCore", "GeometryScriptingEditor", "GeometryCore", "DynamicMesh", "MaterialEditor"`.

- [ ] **Step 2: Header**

`Source/LastArrowEditor/LABuildBowCommandlet.h`:

```cpp
#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "LABuildBowCommandlet.generated.h"

/**
 * Erzeugt Bogen, Sehne, Pfeil und Materialien unter /Game/LastArrow/Art/Bow (Architektur 7.2).
 * Aufruf: UnrealEditor-Cmd LastArrow.uproject -run=LABuildBow
 */
UCLASS()
class ULABuildBowCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};
```

- [ ] **Step 3: Implementierung**

`Source/LastArrowEditor/LABuildBowCommandlet.cpp`:

```cpp
#include "LABuildBowCommandlet.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "GeometryScript/MeshAssetFunctions.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "MaterialEditingLibrary.h"
#include "Factories/MaterialFactoryNew.h"
#include "Misc/PackageName.h"
#include "UDynamicMesh.h"
#include "UObject/SavePackage.h"
#include "Weapons/LABowViewMath.h"

DEFINE_LOG_CATEGORY_STATIC(LogDDBow, Log, All);

namespace
{
	const FString Root = TEXT("/Game/LastArrow/Art/Bow/");

	bool SaveAsset(UObject* Asset)
	{
		UPackage* Package = Asset->GetOutermost();
		Package->MarkPackageDirty();
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, Asset, *File, Args);
	}

	UMaterial* MakeMaterial(const FString& Name, const FLinearColor& Color, float Roughness, float Metallic)
	{
		UPackage* Package = CreatePackage(*(Root + Name));
		UMaterial* Material = FindObject<UMaterial>(Package, *Name);
		if (!Material)
		{
			Material = LoadObject<UMaterial>(nullptr, *(Root + Name + TEXT(".") + Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
		}
		if (!Material)
		{
			UMaterialFactoryNew* Factory = NewObject<UMaterialFactoryNew>();
			Material = Cast<UMaterial>(Factory->FactoryCreateNew(UMaterial::StaticClass(), Package, *Name, RF_Public | RF_Standalone, nullptr, GWarn));
			FAssetRegistryModule::AssetCreated(Material);
		}
		UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material);

		auto* ColorParam = Cast<UMaterialExpressionVectorParameter>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionVectorParameter::StaticClass(), -400, 0));
		ColorParam->ParameterName = TEXT("Color");
		ColorParam->DefaultValue = Color;
		UMaterialEditingLibrary::ConnectMaterialProperty(ColorParam, FString(), MP_BaseColor);

		auto* RoughnessValue = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant::StaticClass(), -400, 200));
		RoughnessValue->R = Roughness;
		UMaterialEditingLibrary::ConnectMaterialProperty(RoughnessValue, FString(), MP_Roughness);

		auto* MetallicValue = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant::StaticClass(), -400, 400));
		MetallicValue->R = Metallic;
		UMaterialEditingLibrary::ConnectMaterialProperty(MetallicValue, FString(), MP_Metallic);

		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}

	UStaticMesh* CreateStaticMesh(const FString& Name, UDynamicMesh* Mesh, const TArray<UMaterialInterface*>& Materials)
	{
		UPackage* Package = CreatePackage(*(Root + Name));
		UStaticMesh* StaticMesh = FindObject<UStaticMesh>(Package, *Name);
		if (!StaticMesh)
		{
			StaticMesh = LoadObject<UStaticMesh>(nullptr, *(Root + Name + TEXT(".") + Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
		}
		if (!StaticMesh)
		{
			StaticMesh = NewObject<UStaticMesh>(Package, *Name, RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(StaticMesh);
		}

		FGeometryScriptCopyMeshToAssetOptions Options;
		Options.bEnableRecomputeNormals = true;
		Options.bEnableRecomputeTangents = true;
		Options.bReplaceMaterials = true;
		Options.NewMaterials = Materials;
		FGeometryScriptMeshWriteLOD LOD;
		EGeometryScriptOutcomePins Outcome = EGeometryScriptOutcomePins::Failure;
		UGeometryScriptLibrary_StaticMeshFunctions::CopyMeshToStaticMesh(Mesh, StaticMesh, Options, LOD, Outcome);
		if (Outcome != EGeometryScriptOutcomePins::Success)
		{
			UE_LOG(LogDDBow, Error, TEXT("%s: Mesh konnte nicht geschrieben werden"), *Name);
			return nullptr;
		}
		return StaticMesh;
	}

	FGeometryScriptPrimitiveOptions WithMaterial(int32 MaterialID)
	{
		FGeometryScriptPrimitiveOptions Options;
		Options.MaterialID = MaterialID;
		return Options;
	}

	/** Holzbogen: gebogene Arme aus Zylinder-Stücken, Ledergriff, Nocken, Pfeilauflage. Material 0 = Holz, 1 = Leder. */
	void BuildBow(UDynamicMesh* Mesh, const FLABowShape& Shape)
	{
		constexpr int32 Segments = 14;
		for (int32 Index = 0; Index < Segments; ++Index)
		{
			const float T0 = -1.f + 2.f * Index / Segments;
			const float T1 = -1.f + 2.f * (Index + 1) / Segments;
			const FVector P0(-Shape.Sag * T0 * T0, 0.f, Shape.HalfHeight * T0);
			const FVector P1(-Shape.Sag * T1 * T1, 0.f, Shape.HalfHeight * T1);
			const FVector Direction = P1 - P0;
			const float Radius = FMath::Lerp(2.4f, 1.0f, FMath::Abs((T0 + T1) * 0.5f));
			const FQuat Rotation = FRotationMatrix::MakeFromZ(Direction).ToQuat();
			UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCylinder(Mesh, WithMaterial(0),
				FTransform(Rotation, (P0 + P1) * 0.5f), Radius, Direction.Size() * 1.05f, 8, 0, true,
				EGeometryScriptPrimitiveOriginMode::Center);
		}
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCylinder(Mesh, WithMaterial(1),
			FTransform(FVector::ZeroVector), 3.3f, 14.f, 10, 0, true, EGeometryScriptPrimitiveOriginMode::Center);
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendSphereBox(Mesh, WithMaterial(0),
			FTransform(LABowView::TipLocal(Shape, true)), 1.8f);
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendSphereBox(Mesh, WithMaterial(0),
			FTransform(LABowView::TipLocal(Shape, false)), 1.8f);
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendBox(Mesh, WithMaterial(1),
			FTransform(FVector(3.f, 0.f, 2.f)), 3.f, 2.f, 4.f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Center);
	}

	/** Pfeil mit Schwanz im Ursprung, Spitze bei +X. Material 0 = Holz, 1 = Metall, 2 = Federn. */
	void BuildArrow(UDynamicMesh* Mesh, const FLABowShape& Shape)
	{
		const FQuat ToForward = FQuat::FindBetweenNormals(FVector::UpVector, FVector::ForwardVector);
		const float HeadLength = 8.f;
		const float ShaftLength = Shape.ArrowLength - HeadLength;

		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCylinder(Mesh, WithMaterial(0),
			FTransform(ToForward, FVector::ZeroVector), 0.5f, ShaftLength, 6, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCone(Mesh, WithMaterial(1),
			FTransform(ToForward, FVector(ShaftLength, 0.f, 0.f)), 1.4f, 0.05f, HeadLength, 8, 1, true,
			EGeometryScriptPrimitiveOriginMode::Base);
		for (int32 Feather = 0; Feather < 3; ++Feather)
		{
			const FQuat Roll(FVector::XAxisVector, FMath::DegreesToRadians(120.f * Feather));
			const FVector Offset = Roll.RotateVector(FVector(7.f, 0.f, 1.8f));
			UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendBox(Mesh, WithMaterial(2),
				FTransform(Roll, Offset), 10.f, 0.15f, 3.2f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Center);
		}
	}
}

int32 ULABuildBowCommandlet::Main(const FString& Params)
{
	const FLABowShape Shape;

	UMaterial* Wood = MakeMaterial(TEXT("M_LAWood"), FLinearColor(0.32f, 0.17f, 0.07f), 0.6f, 0.f);
	UMaterial* Leather = MakeMaterial(TEXT("M_LALeather"), FLinearColor(0.12f, 0.06f, 0.03f), 0.85f, 0.f);
	UMaterial* Metal = MakeMaterial(TEXT("M_LAMetal"), FLinearColor(0.55f, 0.57f, 0.6f), 0.35f, 1.f);
	UMaterial* Feather = MakeMaterial(TEXT("M_LAFeather"), FLinearColor(0.9f, 0.88f, 0.8f), 0.9f, 0.f);
	UMaterial* StringMaterial = MakeMaterial(TEXT("M_LAString"), FLinearColor(0.8f, 0.75f, 0.6f), 0.9f, 0.f);
	for (UMaterial* Material : { Wood, Leather, Metal, Feather, StringMaterial })
	{
		if (!Material || !SaveAsset(Material))
		{
			UE_LOG(LogDDBow, Error, TEXT("Material konnte nicht gespeichert werden"));
			return 1;
		}
	}

	UDynamicMesh* BowGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	BuildBow(BowGeometry, Shape);
	UStaticMesh* Bow = CreateStaticMesh(TEXT("SM_LABow"), BowGeometry, { Wood, Leather });

	UDynamicMesh* StringGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCylinder(StringGeometry, WithMaterial(0),
		FTransform::Identity, 0.35f, 100.f, 6, 0, true, EGeometryScriptPrimitiveOriginMode::Center);
	UStaticMesh* String = CreateStaticMesh(TEXT("SM_LABowString"), StringGeometry, { StringMaterial });

	UDynamicMesh* ArrowGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	BuildArrow(ArrowGeometry, Shape);
	UStaticMesh* Arrow = CreateStaticMesh(TEXT("SM_LAArrowNocked"), ArrowGeometry, { Wood, Metal, Feather });

	if (!Bow || !String || !Arrow)
	{
		return 2;
	}

	// Socket "Muzzle" an der Pfeilauflage: Hier starten die Pfeile (ULABowComponent::SetMuzzle)
	Bow->Sockets.Empty();
	UStaticMeshSocket* Muzzle = NewObject<UStaticMeshSocket>(Bow);
	Muzzle->SocketName = TEXT("Muzzle");
	Muzzle->RelativeLocation = FVector(6.f, 0.f, 2.f);
	Bow->AddSocket(Muzzle);

	for (UStaticMesh* Mesh : { Bow, String, Arrow })
	{
		if (!SaveAsset(Mesh))
		{
			UE_LOG(LogDDBow, Error, TEXT("%s konnte nicht gespeichert werden"), *Mesh->GetName());
			return 3;
		}
	}
	UE_LOG(LogDDBow, Display, TEXT("Bogen, Sehne, Pfeil und Materialien gebaut"));
	return 0;
}
```

- [ ] **Step 4: Bauen.** Erwartet: `Result: Succeeded`. Wahrscheinliche Anpassungen bei Compilerfehlern: Namen und Header der Geometry-Scripting-Klassen (`UGeometryScriptLibrary_MeshPrimitiveFunctions`, `UGeometryScriptLibrary_StaticMeshFunctions`, Header unter `Engine/Plugins/Runtime/GeometryScripting/Source/GeometryScriptingCore/Public/GeometryScript/`); `Bow->Sockets` und `AddSocket` gegen `Engine/Classes/Engine/StaticMesh.h`.

- [ ] **Step 5: Befehl ausführen** (Editor geschlossen):

```powershell
& "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "C:\Unreal Projects\DuckDefense\LastArrow.uproject" -run=LABuildBow -unattended -nullrhi -nosplash -nosound -log=LABuildBow.log
```
Erwartet: Exit-Code 0 und im Log `LogDDBow: Display: Bogen, Sehne, Pfeil und Materialien gebaut`; auf der Platte liegen die 8 Dateien unter `Content/LastArrow/Art/Bow/`.

- [ ] **Step 6: Alle Tests ausführen.** Erwartet: 31/31 grün.

- [ ] **Step 7: Checkpoint.**

---

### Task 7: Sichtprüfung und Feinschliff im Editor

**Files:** keine festen; Anpassungen betreffen die Startwerte in `FLABowPoseSettings` (`Weapons/LABowViewMath.h`) und das Material.

- [ ] **Step 1: Editor starten, `Lvl_LATest` laden, PIE starten.** Mit `EditorToolset.EditorAppToolset.CaptureEditorImage` einen Screenshot machen (die Ausgabe ist groß: in eine Datei speichern lassen, mit Python als PNG dekodieren und ansehen).

- [ ] **Step 2: Prüfen:** Der Bogen ist rechts unten im Bild sichtbar, aus Holz mit Ledergriff; die Sehne verläuft zwischen den Spitzen. Ist er zu groß, zu klein, verdeckt er das Ziel oder fehlt er: `RestLocation`, `AimLocation` bzw. die Größe anpassen, neu bauen (Editor schließen), erneut prüfen. Jede Anpassung nur an den Zahlen in `FLABowPoseSettings`/`FLABowShape`.

- [ ] **Step 3: Bewegung und Spannen im PIE prüfen** (der Nutzer führt Eingaben aus; Claude kann keine senden): Liste in Step 4. Claude prüft per Log, dass keine Fehler und keine Korrekturen-Warnungen (`LogNetPlayerMovement`) auftreten.

- [ ] **Step 4: Abnahmeliste an den Nutzer** (Listen Server, 2 Spieler):
  1. Laufen, Sprinten und Springen fühlen sich straff an, kein Rückspringen beim Client.
  2. Leertaste halten = fortlaufendes Hüpfen ohne Tempoverlust; das Tempo wächst nicht über den Deckel.
  3. Kurz vor der Landung getippt springt noch; kurz nach der Kante springt noch.
  4. Der Bogen ist sichtbar; Spannen zieht die Sehne zurück, ein Pfeil liegt auf, Loslassen schnellt sie zurück.
  5. Zielen rückt den Bogen in die Mitte; Sprinten senkt ihn.
  6. Pfeile starten am Muzzle; Treffer funktionieren wie vorher; der Goldwürfel blockiert Enten und Pfeile nicht mehr.

- [ ] **Step 5: Dokumentation:** Abweichungen und Zahlen, die sich aus dem Feinschliff ergeben haben, in Architektur 7 nachtragen; Memory-Datei und Ledger aktualisieren.

- [ ] **Step 6: Checkpoint – Plan abgeschlossen.**
