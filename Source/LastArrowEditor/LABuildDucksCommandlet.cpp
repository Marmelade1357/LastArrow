#include "LABuildDucksCommandlet.h"
#include "LAAssetUtils.h"
#include "Data/LADuckTypeData.h"
#include "Misc/Paths.h"

namespace
{
	const FString DuckFolder = TEXT("/Game/LastArrow/Art/Ducks/");

	/*
	 * Low-Poly-Kobold in Teilen, damit Kopf, Arme und Beine einzeln animiert werden (Architektur 7.6). Die Klassen und
	 * Assets heißen aus historischen Gründen weiter "Duck"; gebaut wird seit 2026-10-08 ein Kobold.
	 * Modellraum: Blick nach +X, Füße bei Z = 0, Gesamthöhe etwa 160 (wie die Kapsel). Jedes Teil hat seinen
	 * Ursprung im Gelenk; LADuckBase setzt es dort an (Hals (10,0,90), Schultern (-4,±30,76), Hüften (2,±13,34)).
	 * Der Kopf sitzt im Modellraum bei (16, 0, 136): dort liegt auch die Kopftreffer-Zone.
	 */

	/** Glatte Kugel/Ellipse (mehr Unterteilung als die Standardhilfe, damit nichts blockig aussieht). */
	void Blob(UDynamicMesh* Mesh, int32 Material, const FVector& Center, const FVector& Radii, const FQuat& Rotation = FQuat::Identity)
	{
		LAAsset::AppendEllipsoid(Mesh, Material, Center, Radii, Rotation, 14);
	}

	/** Eiförmiger Körper (ein Oval) mit schlichtem, steifem Rock. Material 0 = Haut (getönt), 1 = Stoff (rotbraun). */
	void BuildTorso(UDynamicMesh* Mesh)
	{
		Blob(Mesh, 0, FVector(0.f, 0.f, 80.f), FVector(18.f, 17.f, 27.f));
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCone(Mesh, LAAsset::WithMaterial(1), FTransform(FVector(0.f, 0.f, 27.f)),
			31.f, 15.f, 38.f, 14, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
	}

	/**
	 * Ein Kreis: runder Kopf mit zwei kreisrunden Glubschaugen, spitz abstehenden Blattohren, Pünktchennase und
	 * kleinem Strichmund. Material 0 = Haut, 1 = Zahn, 2 = Augenweiß, 3 = Pupillen/Mund.
	 */
	void BuildHead(UDynamicMesh* Mesh)
	{
		Blob(Mesh, 0, FVector(6.f, 0.f, 40.f), FVector(29.f, 29.f, 29.f));
		Blob(Mesh, 0, FVector(34.f, 0.f, 36.f), FVector(4.f, 3.5f, 4.f));                                  // Pünktchennase
		Blob(Mesh, 3, FVector(33.f, 0.f, 22.f), FVector(2.f, 9.f, 1.1f));                                  // Strichmund
		for (const float Side : { -1.f, 1.f })
		{
			// Spitzes Blattohr: flacher Kegel, der seitlich vom Kopf absteht, die Spitze leicht nach oben
			UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCone(Mesh, LAAsset::WithMaterial(0),
				FTransform(FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-78.f * Side)), FVector(4.f, 24.f * Side, 44.f), FVector(0.26f, 1.f, 1.f)),
				16.f, 0.4f, 52.f, 12, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
			// Glubschaugen: ein Kreis aus Weiß, darin ein kleiner dunkler Kreis
			Blob(Mesh, 2, FVector(18.f, 14.f * Side, 50.f), FVector(11.f, 11.f, 11.f));
			Blob(Mesh, 3, FVector(28.f, 12.5f * Side, 49.f), FVector(3.6f, 3.6f, 3.6f));
		}
	}

	/** Linker Arm: nur ein dünner Strich mit winziger Hand; Ursprung im Schultergelenk, der rechte ist gespiegelt. Material 0 = Haut. */
	void BuildWing(UDynamicMesh* Mesh)
	{
		LAAsset::AppendTube(Mesh, 0, FVector(0.f, -13.f, 0.f), FVector::ZeroVector, 2.4f, 8);   // Ansatz zum schmalen Rumpf
		LAAsset::AppendTube(Mesh, 0, FVector::ZeroVector, FVector(4.f, 8.f, -44.f), 2.4f, 8);
		Blob(Mesh, 0, FVector(5.f, 8.5f, -46.f), FVector(4.5f, 4.5f, 4.5f));
	}

	/** Bein: ein dünner Strich mit kleinem runden Fuß, hängt vom Hüftgelenk nach unten. Material 0 = Haut. */
	void BuildLeg(UDynamicMesh* Mesh)
	{
		LAAsset::AppendTube(Mesh, 0, FVector::ZeroVector, FVector(0.f, 0.f, -30.f), 2.5f, 8);
		Blob(Mesh, 0, FVector(4.f, 0.f, -31.f), FVector(8.f, 5.f, 3.5f));
	}
}

int32 ULABuildDucksCommandlet::Main(const FString& Params)
{
	UMaterial* Body = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LADuckBody"), FLinearColor(0.14f, 0.2f, 0.03f), 0.8f, 0.f);
	UMaterial* Beak = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LADuckBeak"), FLinearColor(0.08f, 0.012f, 0.022f), 0.9f, 0.f);
	UMaterial* EyeWhite = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LADuckEyeWhite"), FLinearColor(0.95f, 0.95f, 0.9f), 0.3f, 0.f);
	UMaterial* EyeBlack = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LADuckEyeBlack"), FLinearColor(0.02f, 0.02f, 0.03f), 0.2f, 0.f);
	UMaterial* Tusk = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LAKoboldTusk"), FLinearColor(0.9f, 0.85f, 0.65f), 0.6f, 0.f);
	UMaterial* Gold = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LAGold"), FLinearColor(1.f, 0.7f, 0.1f), 0.3f, 0.8f, FLinearColor(0.6f, 0.35f, 0.02f));
	for (UMaterial* Material : { Body, Beak, EyeWhite, EyeBlack, Tusk, Gold })
	{
		if (!Material || !LAAsset::Save(Material))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Material konnte nicht gespeichert werden"));
			return 1;
		}
	}

	auto Build = [&](const TCHAR* Name, void (*BuildFn)(UDynamicMesh*), const TArray<UMaterialInterface*>& Materials) -> bool
	{
		UDynamicMesh* Geometry = NewObject<UDynamicMesh>(GetTransientPackage());
		BuildFn(Geometry);
		UStaticMesh* Mesh = LAAsset::CreateStaticMesh(DuckFolder, Name, Geometry, Materials);
		return Mesh && LAAsset::Save(Mesh);
	};
	// Gibt es die Kobold-Vorlage des Nutzers (Art/KoboldImport), baut LABuildKobold die Meshes; dann bleiben sie unangetastet
	const bool bImportedKobold = FPaths::FileExists(FPaths::ProjectDir() / TEXT("Art/KoboldImport/kobold_parts.bin"));
	if (!bImportedKobold)
	{
		if (!Build(TEXT("SM_LADuckTorso"), &BuildTorso, { Body, Beak })
			|| !Build(TEXT("SM_LADuckHead"), &BuildHead, { Body, Tusk, EyeWhite, EyeBlack })
			|| !Build(TEXT("SM_LADuckWing"), &BuildWing, { Body })
			|| !Build(TEXT("SM_LADuckLeg"), &BuildLeg, { Body }))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Ein Entenmodell konnte nicht gebaut oder gespeichert werden"));
			return 2;
		}

	}

	// Aussehen der vier Arten
	struct FLook { const TCHAR* Asset; FLinearColor Tint; float Scale; };
	const FLook Looks[] = {
		{ TEXT("DA_Duck_Standard"),  FLinearColor(0.14f, 0.2f, 0.03f), 1.0f },
		{ TEXT("DA_Duck_Tank"),      FLinearColor(0.1f, 0.18f, 0.06f), 1.35f },
		{ TEXT("DA_Duck_Speed"),     FLinearColor(0.28f, 0.34f, 0.06f), 0.8f },
		{ TEXT("DA_Duck_Berserker"), FLinearColor(0.32f, 0.16f, 0.04f), 1.1f },
	};
	for (const FLook& Look : Looks)
	{
		const FString Path = FString(TEXT("/Game/LastArrow/Data/Ducks/")) + Look.Asset + TEXT(".") + Look.Asset;
		ULADuckTypeData* Data = LoadObject<ULADuckTypeData>(nullptr, *Path);
		if (!Data)
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("%s nicht gefunden"), *Path);
			return 3;
		}
		Data->BodyTint = Look.Tint;
		Data->BodyScale = Look.Scale;
		if (!LAAsset::Save(Data))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("%s konnte nicht gespeichert werden"), *Path);
			return 4;
		}
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Kobolde, Materialien und Arten gebaut"));
	return 0;
}
