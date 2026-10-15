#pragma once

#include "CoreMinimal.h"
#include "LAKoboldProps.generated.h"

class AActor;
class UStaticMeshComponent;
class USkeletalMeshComponent;

/** Zubehör, an dem man die Koboldarten erkennt (Architektur 8.4). Meshes: /Game/LastArrow/Art/Props (Commandlet LABuildKoboldProps). */
UENUM(BlueprintType)
enum class ELAKoboldProp : uint8
{
	Club,           // Keule (rechte Hand)
	Axe,            // Axt (rechte Hand)
	Spear,          // Speer (rechte Hand)
	Shield,         // Rundschild (linke Hand)
	Bow,            // Bogen (linke Hand)
	Staff,          // Heilerstab (linke Hand)
	Sack,           // Beutesack auf dem Rücken
	BombBarrel,     // Pulverfass mit Lunte auf dem Rücken
	HornedHelmet,   // Gehörnter Stahlhelm
	Crown,          // Goldkrone
	Cape,           // Umhang
	ShoulderPads,   // Schulterpanzer (beide Seiten)
	Mohawk,         // Irokesenkamm
	PaperCrown,     // Papierkrone aus Pappe mit Klebeband (Moorkönig)
	Count UMETA(Hidden)
};

/** Wo ein Zubehör-Teil sitzt: Knochen-Raum (Bindepose, Modellmaß). Ist sie nicht angegeben, gilt die Standard-Platzierung. */
USTRUCT(BlueprintType)
struct FLAPropPlacement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop") ELAKoboldProp Prop = ELAKoboldProp::Club;
	/** Knochen; leer = Standard des Teils. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop") FName Bone;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop") FVector Location = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop") FRotator Rotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop") FVector Scale = FVector::OneVector;
	/** Farbe für Holz und Stoff des Teils; Alpha 0 = Standardfarbe. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop") FLinearColor Tint = FLinearColor(0.f, 0.f, 0.f, 0.f);
};

namespace LAKoboldProps
{
	inline int32 MaskOf(const TArray<ELAKoboldProp>& Props)
	{
		int32 Mask = 0;
		for (const ELAKoboldProp Prop : Props)
		{
			Mask |= 1 << int32(Prop);
		}
		return Mask;
	}

	inline bool Has(int32 Mask, ELAKoboldProp Prop)
	{
		return (Mask & (1 << int32(Prop))) != 0;
	}

	/** Anzeigename für Menüs. */
	const TCHAR* DisplayName(ELAKoboldProp Prop);
	/** Knochen, an dem das Teil standardmäßig hängt. */
	FName DefaultBone(ELAKoboldProp Prop);
	/** Standard-Platzierung(en) eines Teils (Schulterpanzer: zwei). */
	void DefaultPlacements(ELAKoboldProp Prop, TArray<FLAPropPlacement>& Out);
	/** Standard-Platzierungen aller Teile einer Maske. */
	TArray<FLAPropPlacement> PlacementsFromMask(int32 Mask);

	/** Platzierungen als kurzer Text (für die Replikation) und zurück. */
	FString Serialize(const TArray<FLAPropPlacement>& Placements);
	TArray<FLAPropPlacement> Deserialize(const FString& Text);

	/** Baut die Teile an die Knochen des Skeletts und gibt die Komponenten zurück (zum späteren Entfernen). */
	TArray<UStaticMeshComponent*> Build(AActor* Owner, USkeletalMeshComponent* Mesh, const TArray<FLAPropPlacement>& Placements);
}
