#include "Enemies/LAKoboldProps.h"
#include "Misc/CommandLine.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const TCHAR* MeshName(ELAKoboldProp Prop)
	{
		static const TCHAR* Names[] = { TEXT("Club"), TEXT("Axe"), TEXT("Spear"), TEXT("Shield"), TEXT("Bow"), TEXT("Staff"), TEXT("Sack"),
			TEXT("Barrel"), TEXT("Helmet"), TEXT("Crown"), TEXT("Cape"), TEXT("Pauldron"), TEXT("Mohawk"), TEXT("PaperCrown") };
		return Names[int32(Prop)];
	}
}

const TCHAR* LAKoboldProps::DisplayName(ELAKoboldProp Prop)
{
	static const TCHAR* Names[] = { TEXT("Keule"), TEXT("Axt"), TEXT("Speer"), TEXT("Schild"), TEXT("Bogen"), TEXT("Stab"), TEXT("Beutesack"),
		TEXT("Pulverfass"), TEXT("Hornhelm"), TEXT("Krone"), TEXT("Umhang"), TEXT("Schulterpanzer"), TEXT("Irokese"), TEXT("Papierkrone") };
	return Names[int32(Prop)];
}

FName LAKoboldProps::DefaultBone(ELAKoboldProp Prop)
{
	switch (Prop)
	{
	case ELAKoboldProp::Club:
	case ELAKoboldProp::Axe:
	case ELAKoboldProp::Spear: return TEXT("hand_R");
	case ELAKoboldProp::Shield:
	case ELAKoboldProp::Bow:
	case ELAKoboldProp::Staff: return TEXT("hand_L");
	case ELAKoboldProp::Sack:
	case ELAKoboldProp::BombBarrel:
	case ELAKoboldProp::Cape: return TEXT("chest");
	case ELAKoboldProp::ShoulderPads: return TEXT("clav_L");
	default: return TEXT("head");
	}
}

void LAKoboldProps::DefaultPlacements(ELAKoboldProp Prop, TArray<FLAPropPlacement>& Out)
{
	// Haltung aus den gewünschten Achsen des Teils im Raum des Handknochens: (X = Längsachse des Teils, Y = zweite Achse). Im Stehen
	// zeigt die Knochen-X-Achse nach vorn, Z nach außen, bei der rechten Hand Y nach oben, bei der linken Y nach unten
	// (gemessen mit -LAPropLog). So liegen Waffen mit Absicht in der Faust statt nach Zufall.
	auto Held = [](const FVector& X, const FVector& Y) { return FRotationMatrix::MakeFromXY(X.GetSafeNormal(), Y.GetSafeNormal()).Rotator(); };
	auto Add = [&](const FVector& Loc, const FRotator& Rot = FRotator::ZeroRotator, const FVector& Scale = FVector::OneVector, FName Bone = NAME_None)
	{
		FLAPropPlacement P;
		P.Prop = Prop;
		P.Bone = Bone.IsNone() ? DefaultBone(Prop) : Bone;
		P.Location = Loc;
		P.Rotation = Rot;
		P.Scale = Scale;
		Out.Add(P);
	};
	switch (Prop)
	{
	case ELAKoboldProp::Club:
	case ELAKoboldProp::Axe:
		// Keule und Axt: schräg nach vorn oben, die Klinge zeigt nach vorn
		Add(FVector(1.6f, -13.6f, -1.6f), Held(FVector(0.64f, 0.77f, 0.f), FVector(0.f, 0.f, 1.f)));
		break;
	case ELAKoboldProp::Spear:
		// Speer: schräg nach vorn und seitlich nach außen getragen, die Spitze ragt am Kopf des Trägers vorbei (nicht durch ihn hindurch)
		Add(FVector(1.6f, -13.6f, -1.6f), Held(FVector(0.78f, 0.42f, 0.46f), FVector(0.f, 0.f, 1.f)));
		break;
	case ELAKoboldProp::Shield:
		// Schild am Körper: die Fläche zeigt nach außen, das Schild hängt flach an der Seite (Griff innen in der Faust) und schwingt beim
		// Gehen mit dem Arm mit. Achsen im Raum des Handknochens (gemessen mit -LAPropLog): Normale = Weltrichtung nach außen, oben = Welt oben.
		Add(FVector(3.f, 13.6f, 0.f), FRotationMatrix::MakeFromXZ(FVector(-0.19f, 0.36f, 0.91f), FVector(0.32f, -0.86f, 0.40f)).Rotator());
		break;
	case ELAKoboldProp::Bow:
		// Bogen: Griff in der Faust, Wurfarme nach oben, Bauch nach vorn (im Schuss; für den Gang siehe LAKoboldRig::BowHold)
		Add(FVector(0.f, 13.6f, 0.f), FRotator(0.f, 90.f, 0.f));
		break;
	case ELAKoboldProp::Staff:
		// Stab: nach vorn gerichtet, damit der Heiler damit auf Verbündete zeigen kann
		// (Vom Spieler im Builder abgestimmt: waagerecht nach vorn, die Spitze leicht erhoben; die Hand greift das hintere Drittel.)
		Add(FVector(0.f, 13.6f, 0.f), FRotationMatrix::MakeFromZ(FVector(0.982f, 0.103f, 0.165f)).Rotator());
		break;
	case ELAKoboldProp::Sack: Add(FVector(-28.f, 0.f, -4.f)); break;
	case ELAKoboldProp::BombBarrel: Add(FVector(-26.f, 0.f, -6.f)); break;
	case ELAKoboldProp::HornedHelmet: Add(FVector(2.5f, 0.f, 60.5f), FRotator::ZeroRotator, FVector(1.94f, 1.94f, 2.2f)); break;   // vom Spieler im Builder abgestimmt
	case ELAKoboldProp::Crown: Add(FVector(2.5f, 0.f, 50.f), FRotator::ZeroRotator, FVector(1.75f)); break;   // sitzt oben auf dem Kopf, Mitte über dem Schädel
	case ELAKoboldProp::Cape: Add(FVector(-9.f, 0.f, 8.f)); break;
	case ELAKoboldProp::ShoulderPads:
		Add(FVector(0.f, 14.f, 5.f), FRotator::ZeroRotator, FVector::OneVector, TEXT("clav_L"));
		Add(FVector(0.f, -14.f, 5.f), FRotator::ZeroRotator, FVector(1.f, -1.f, 1.f), TEXT("clav_R"));
		break;
	case ELAKoboldProp::PaperCrown: Add(FVector(2.5f, 0.f, 47.f), FRotator(0.f, 0.f, 4.f), FVector(2.1f)); break;   // schief aufgesetzt
	case ELAKoboldProp::Mohawk: Add(FVector::ZeroVector); break;   // Mesh liegt schon im Raum des Kopfknochens
	default: break;
	}
}

TArray<FLAPropPlacement> LAKoboldProps::PlacementsFromMask(int32 Mask)
{
	TArray<FLAPropPlacement> Out;
	for (int32 i = 0; i < int32(ELAKoboldProp::Count); ++i)
	{
		if (Has(Mask, ELAKoboldProp(i)))
		{
			DefaultPlacements(ELAKoboldProp(i), Out);
		}
	}
	return Out;
}

FString LAKoboldProps::Serialize(const TArray<FLAPropPlacement>& Placements)
{
	FString Text;
	for (const FLAPropPlacement& P : Placements)
	{
		Text += FString::Printf(TEXT("%d,%s,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f;"), int32(P.Prop), *P.Bone.ToString(),
			P.Location.X, P.Location.Y, P.Location.Z, P.Rotation.Pitch, P.Rotation.Yaw, P.Rotation.Roll, P.Scale.X, P.Scale.Y, P.Scale.Z,
			P.Tint.R, P.Tint.G, P.Tint.B, P.Tint.A);
	}
	return Text;
}

TArray<FLAPropPlacement> LAKoboldProps::Deserialize(const FString& Text)
{
	TArray<FLAPropPlacement> Out;
	TArray<FString> Items;
	Text.ParseIntoArray(Items, TEXT(";"));
	for (const FString& Item : Items)
	{
		TArray<FString> V;
		Item.ParseIntoArray(V, TEXT(","));
		if (V.Num() < 15)
		{
			continue;
		}
		const int32 PropIndex = FCString::Atoi(*V[0]);
		if (PropIndex < 0 || PropIndex >= int32(ELAKoboldProp::Count))
		{
			continue;
		}
		FLAPropPlacement P;
		P.Prop = ELAKoboldProp(PropIndex);
		P.Bone = FName(*V[1]);
		P.Location = FVector(FCString::Atod(*V[2]), FCString::Atod(*V[3]), FCString::Atod(*V[4]));
		P.Rotation = FRotator(FCString::Atod(*V[5]), FCString::Atod(*V[6]), FCString::Atod(*V[7]));
		P.Scale = FVector(FCString::Atod(*V[8]), FCString::Atod(*V[9]), FCString::Atod(*V[10]));
		P.Tint = FLinearColor(FCString::Atof(*V[11]), FCString::Atof(*V[12]), FCString::Atof(*V[13]), FCString::Atof(*V[14]));
		Out.Add(P);
	}
	return Out;
}

TArray<UStaticMeshComponent*> LAKoboldProps::Build(AActor* Owner, USkeletalMeshComponent* Mesh, const TArray<FLAPropPlacement>& Placements)
{
	TArray<UStaticMeshComponent*> Built;
	if (!Owner || !Mesh)
	{
		return Built;
	}
	for (const FLAPropPlacement& P : Placements)
	{
		const FString Path = FString::Printf(TEXT("/Game/LastArrow/Art/Props/SM_LAProp_%s.SM_LAProp_%s"), MeshName(P.Prop), MeshName(P.Prop));
		UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!Shape)
		{
			continue;
		}
		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
		Component->SetStaticMesh(Shape);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetupAttachment(Mesh, P.Bone.IsNone() ? DefaultBone(P.Prop) : P.Bone);
		Component->SetRelativeLocationAndRotation(P.Location, P.Rotation);
		Component->SetRelativeScale3D(P.Scale);
		Component->RegisterComponent();
		if (P.Tint.A > 0.f)
		{
			// Holz (Platz 0) und Stoff (Platz 3) bekommen die gewählte Farbe
			for (const int32 Slot : { 0, 3 })
			{
				if (UMaterialInterface* Base = Component->GetMaterial(Slot))
				{
					UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, Component);
					Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(P.Tint.R, P.Tint.G, P.Tint.B));
					Component->SetMaterial(Slot, Material);
				}
			}
		}
		Built.Add(Component);
#if !UE_BUILD_SHIPPING
		// Entwicklung: -LAPropLog schreibt nach 2 s die Weltrichtung des Knochens und des Teils (zum Abstimmen der Haltung)
		if (FParse::Param(FCommandLine::Get(), TEXT("LAPropLog")) && Owner->GetWorld())
		{
			const FName Bone = P.Bone.IsNone() ? DefaultBone(P.Prop) : P.Bone;
			FTimerHandle Handle;
			Owner->GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Mesh, [Mesh, Bone, Owner]()
			{
				const FRotator BoneRot = Mesh->GetSocketRotation(Bone);
				const FVector Fwd = BoneRot.RotateVector(FVector::XAxisVector);
				const FVector Right = BoneRot.RotateVector(FVector::YAxisVector);
				const FVector Up = BoneRot.RotateVector(FVector::ZAxisVector);
				UE_LOG(LogTemp, Display, TEXT("PROPLOG %s: Actor-Yaw %.0f | Knochen %s | X->%s Y->%s Z->%s"), *Bone.ToString(), Owner->GetActorRotation().Yaw, *BoneRot.ToCompactString(),
					*Fwd.ToCompactString(), *Right.ToCompactString(), *Up.ToCompactString());
			}), 2.f, false);
		}
#endif
	}
	return Built;
}
