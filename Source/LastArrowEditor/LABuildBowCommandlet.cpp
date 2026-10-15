#include "LABuildBowCommandlet.h"
#include "LAAssetUtils.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "GeometryScript/MeshAssetFunctions.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "MaterialEditingLibrary.h"
#include "Factories/MaterialFactoryNew.h"
#include "Misc/PackageName.h"
#include "UDynamicMesh.h"
#include "UObject/SavePackage.h"
#include "Weapons/LABowViewMath.h"

namespace
{
	const FString BowFolder = TEXT("/Game/LastArrow/Art/Bow/");

	/**
	 * Holzbogen in drei Teilen, damit sich die Wurfarme beim Spannen biegen koennen: Mitte (Griff, Nocken, Pfeilauflage und das
	 * mittlere Stueck der Arme) und ein oberer Wurfarm mit Spitze; der untere Wurfarm ist der gespiegelte obere. Material 0 = Holz, 1 = Leder.
	 * Segmente der Arme: 14, Mitte = 6 und 7, unten = 0 bis 5, oben = 8 bis 13.
	 */
	void AppendArmSegments(UDynamicMesh* Mesh, const FLABowShape& Shape, int32 First, int32 Last)
	{
		constexpr int32 Segments = 14;
		for (int32 Index = First; Index <= Last; ++Index)
		{
			const float T0 = -1.f + 2.f * Index / Segments;
			const float T1 = -1.f + 2.f * (Index + 1) / Segments;
			const FVector P0(-Shape.Sag * T0 * T0, 0.f, Shape.HalfHeight * T0);
			const FVector P1(-Shape.Sag * T1 * T1, 0.f, Shape.HalfHeight * T1);
			const FVector Direction = P1 - P0;
			const float Radius = FMath::Lerp(2.4f, 1.0f, FMath::Abs((T0 + T1) * 0.5f));
			const FQuat Rotation = FRotationMatrix::MakeFromZ(Direction).ToQuat();
			UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCylinder(Mesh, LAAsset::WithMaterial(0),
				FTransform(Rotation, (P0 + P1) * 0.5f), Radius, Direction.Size() * 1.05f, 8, 0, true,
				EGeometryScriptPrimitiveOriginMode::Center);
		}
	}

	void BuildBow(UDynamicMesh* Mesh, const FLABowShape& Shape)
	{
		AppendArmSegments(Mesh, Shape, 6, 7);
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCylinder(Mesh, LAAsset::WithMaterial(1),
			FTransform(FVector::ZeroVector), 3.3f, 14.f, 10, 0, true, EGeometryScriptPrimitiveOriginMode::Center);
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendBox(Mesh, LAAsset::WithMaterial(1),
			FTransform(FVector(3.f, 0.f, 2.f)), 3.f, 2.f, 4.f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Center);
	}

	void BuildBowLimb(UDynamicMesh* Mesh, const FLABowShape& Shape)
	{
		AppendArmSegments(Mesh, Shape, 8, 13);
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendSphereBox(Mesh, LAAsset::WithMaterial(0),
			FTransform(LABowView::TipLocal(Shape, true)), 1.8f);
	}

	/** Pfeil mit Schwanz im Ursprung, Spitze bei +X. Material 0 = Holz, 1 = Metall, 2 = Federn. */
	void BuildArrow(UDynamicMesh* Mesh, const FLABowShape& Shape)
	{
		const FQuat ToForward = FQuat::FindBetweenNormals(FVector::UpVector, FVector::ForwardVector);
		const float HeadLength = 8.f;
		const float ShaftLength = Shape.ArrowLength - HeadLength;

		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCylinder(Mesh, LAAsset::WithMaterial(0),
			FTransform(ToForward, FVector::ZeroVector), 0.5f, ShaftLength, 6, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCone(Mesh, LAAsset::WithMaterial(1),
			FTransform(ToForward, FVector(ShaftLength, 0.f, 0.f)), 1.4f, 0.05f, HeadLength, 8, 1, true,
			EGeometryScriptPrimitiveOriginMode::Base);
		for (int32 Feather = 0; Feather < 3; ++Feather)
		{
			const FQuat Roll(FVector::XAxisVector, FMath::DegreesToRadians(120.f * Feather));
			const FVector Offset = Roll.RotateVector(FVector(7.f, 0.f, 1.8f));
			UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendBox(Mesh, LAAsset::WithMaterial(2),
				FTransform(Roll, Offset), 10.f, 0.15f, 3.2f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Center);
		}
	}
}

int32 ULABuildBowCommandlet::Main(const FString& Params)
{
	const FLABowShape Shape;

	auto GetOrMake = [](const TCHAR* Name, const FLinearColor& Color, float Rough, float Metal) -> UMaterial*
	{
		// Vorhandene Materialien werden nur geladen (sie neu zu bauen bricht in der Engine ab); fehlende entstehen neu
		if (UMaterial* Existing = LoadObject<UMaterial>(nullptr, *(BowFolder + Name + TEXT(".") + Name), nullptr, LOAD_Quiet | LOAD_NoWarn))
		{
			return Existing;
		}
		return LAAsset::MakeMaterial(BowFolder, Name, Color, Rough, Metal);
	};
	UMaterial* Wood = GetOrMake(TEXT("M_LAWood"), FLinearColor(0.32f, 0.17f, 0.07f), 0.6f, 0.f);
	UMaterial* Leather = GetOrMake(TEXT("M_LALeather"), FLinearColor(0.12f, 0.06f, 0.03f), 0.85f, 0.f);
	UMaterial* Metal = GetOrMake(TEXT("M_LAMetal"), FLinearColor(0.55f, 0.57f, 0.6f), 0.35f, 1.f);
	UMaterial* Feather = GetOrMake(TEXT("M_LAFeather"), FLinearColor(0.9f, 0.88f, 0.8f), 0.9f, 0.f);
	UMaterial* StringMaterial = GetOrMake(TEXT("M_LAString"), FLinearColor(0.8f, 0.75f, 0.6f), 0.9f, 0.f);
	for (UMaterial* Material : { Wood, Leather, Metal, Feather, StringMaterial })
	{
		if (!Material || !LAAsset::Save(Material))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Material konnte nicht gespeichert werden"));
			return 1;
		}
	}

	UDynamicMesh* BowGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	BuildBow(BowGeometry, Shape);
	UStaticMesh* Bow = LAAsset::CreateStaticMesh(BowFolder, TEXT("SM_LABow"), BowGeometry, { Wood, Leather });

	UDynamicMesh* LimbGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	BuildBowLimb(LimbGeometry, Shape);
	UStaticMesh* Limb = LAAsset::CreateStaticMesh(BowFolder, TEXT("SM_LABowLimb"), LimbGeometry, { Wood, Leather });
	UDynamicMesh* StringGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCylinder(StringGeometry, LAAsset::WithMaterial(0),
		FTransform::Identity, 0.35f, 100.f, 6, 0, true, EGeometryScriptPrimitiveOriginMode::Center);
	UStaticMesh* String = LAAsset::CreateStaticMesh(BowFolder, TEXT("SM_LABowString"), StringGeometry, { StringMaterial });

	UDynamicMesh* ArrowGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	BuildArrow(ArrowGeometry, Shape);
	UStaticMesh* Arrow = LAAsset::CreateStaticMesh(BowFolder, TEXT("SM_LAArrowNocked"), ArrowGeometry, { Wood, Metal, Feather });

	if (!Bow || !String || !Arrow || !Limb)
	{
		return 2;
	}

	// Socket "Muzzle" an der Pfeilauflage: Hier starten die Pfeile (ULABowComponent::SetMuzzle)
	Bow->Sockets.Empty();
	UStaticMeshSocket* Muzzle = NewObject<UStaticMeshSocket>(Bow);
	Muzzle->SocketName = TEXT("Muzzle");
	Muzzle->RelativeLocation = FVector(6.f, 0.f, 2.f);
	Bow->AddSocket(Muzzle);

	for (UStaticMesh* Mesh : { Bow, String, Arrow, Limb })
	{
		if (!LAAsset::Save(Mesh))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("%s konnte nicht gespeichert werden"), *Mesh->GetName());
			return 3;
		}
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Bogen, Sehne, Pfeil und Materialien gebaut"));
	return 0;
}
