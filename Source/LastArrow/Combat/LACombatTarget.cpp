#include "Combat/LACombatTarget.h"
#include "Combat/LAHealthComponent.h"

bool ILACombatTarget::IsAlive() const
{
	const ULAHealthComponent* Health = GetHealthComponent();
	return Health && Health->IsAlive();
}
