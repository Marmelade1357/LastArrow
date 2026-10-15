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

	/** Faktor aus Upgrades (Architektur 8), auf Server und Client gleich zu setzen. */
	void SetSpeedUpgradeMultiplier(float Multiplier) { SpeedUpgradeMultiplier = FMath::Clamp(Multiplier, 0.5f, 3.f); }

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

private:
	float SpeedUpgradeMultiplier = 1.f;
};
