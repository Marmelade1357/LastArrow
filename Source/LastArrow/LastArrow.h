#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogLastArrow, Log, All);

// Object Channel aus DefaultEngine.ini ([/Script/Engine.CollisionProfile])
#define ECC_LA_Projectile ECC_GameTraceChannel1
// Eigener Objekttyp des Spielers, damit geschlossene Tore ihn durchlassen, aber Enten aufhalten
#define ECC_LA_Player ECC_GameTraceChannel2
