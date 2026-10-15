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
