#include "Arrows/LAWeaponCatalog.h"

const ULAWeaponCatalog* ULAWeaponCatalog::Get()
{
	return LoadObject<ULAWeaponCatalog>(nullptr, TEXT("/Game/LastArrow/Data/Arrows/DA_WeaponCatalog.DA_WeaponCatalog"), nullptr, LOAD_Quiet | LOAD_NoWarn);
}
