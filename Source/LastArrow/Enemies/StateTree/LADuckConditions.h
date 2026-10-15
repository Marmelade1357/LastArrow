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
