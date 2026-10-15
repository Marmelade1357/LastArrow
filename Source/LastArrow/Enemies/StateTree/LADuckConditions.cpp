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
