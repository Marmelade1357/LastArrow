#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LAEnemyArrow.generated.h"

class ALADefenseStructure;
class UProjectileMovementComponent;
class UStaticMeshComponent;

/**
 * Pfeil eines Bogenkobolds (Architektur 8.9): fliegt im Bogen auf das Tor und beschädigt es beim Einschlag. Trifft nur Bauwerke,
 * nie den Spieler (der hat kein Leben). Der Server rechnet die Flugzeit, die Bewegung wird repliziert.
 */
UCLASS()
class LASTARROW_API ALAEnemyArrow : public AActor
{
	GENERATED_BODY()

public:
	ALAEnemyArrow();

	/** Startgeschwindigkeit, mit der ein Wurf mit Schwerkraft nach Flugzeit T von From bei To landet. */
	static FVector LaunchVelocity(const FVector& From, const FVector& To, float FlightTime, float Gravity = 980.f);
	static float FlightTimeFor(float Distance);

	/** Nur Server. Schießt von From auf die Struktur; Damage wird beim Einschlag angerichtet. */
	static ALAEnemyArrow* Fire(UWorld* World, const FVector& From, ALADefenseStructure* Target, float Damage, AActor* Shooter);

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UProjectileMovementComponent> Movement;

	TWeakObjectPtr<ALADefenseStructure> Target;
	TWeakObjectPtr<AActor> Shooter;
	float Damage = 0.f;
	float FlightLeft = 0.f;
};
