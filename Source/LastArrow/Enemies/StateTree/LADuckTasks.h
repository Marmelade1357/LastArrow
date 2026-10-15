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
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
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
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
