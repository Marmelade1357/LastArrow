#include "LABuildKoboldCommandlet.h"
#include "LAAssetUtils.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "DynamicMesh/MeshNormals.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMeshSocket.h"
#include "GeometryScript/MeshNormalsFunctions.h"
#include "GeometryScript/MeshSimplifyFunctions.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	const FString DuckFolder = TEXT("/Game/LastArrow/Art/Ducks/");

	struct FPartData
	{
		FString Name;
		TArray<FVector3d> Vertices;
		TArray<FIntVector> Triangles;
		TArray<uint8> Slots;
	};

	bool ReadParts(const FString& Path, TArray<FPartData>& Out)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path) || Bytes.Num() < 8 || FMemory::Memcmp(Bytes.GetData(), "KOB1", 4) != 0)
		{
			return false;
		}
		int32 Cursor = 4;
		auto ReadU32 = [&]() { uint32 Value; FMemory::Memcpy(&Value, &Bytes[Cursor], 4); Cursor += 4; return Value; };
		auto ReadF32 = [&]() { float Value; FMemory::Memcpy(&Value, &Bytes[Cursor], 4); Cursor += 4; return Value; };
		const uint32 PartCount = ReadU32();
		for (uint32 PartIndex = 0; PartIndex < PartCount; ++PartIndex)
		{
			FPartData& Part = Out.AddDefaulted_GetRef();
			char Name[17] = {};
			FMemory::Memcpy(Name, &Bytes[Cursor], 16);
			Cursor += 16;
			Part.Name = ANSI_TO_TCHAR(Name);
			const uint32 VertexCount = ReadU32();
			const uint32 TriangleCount = ReadU32();
			Part.Vertices.Reserve(VertexCount);
			for (uint32 Index = 0; Index < VertexCount; ++Index)
			{
				const double X = ReadF32();
				const double Y = ReadF32();
				const double Z = ReadF32();
				Part.Vertices.Add(FVector3d(X, Y, Z));
			}
			Part.Triangles.Reserve(TriangleCount);
			for (uint32 Index = 0; Index < TriangleCount; ++Index)
			{
				const int32 A = int32(ReadU32());
				const int32 B = int32(ReadU32());
				const int32 C = int32(ReadU32());
				Part.Triangles.Add(FIntVector(A, B, C));
			}
			Part.Slots.Append(&Bytes[Cursor], TriangleCount);
			Cursor += TriangleCount;
		}
		return true;
	}

	/** Dynamisches Mesh mit Material-IDs aus den Rohdaten; nicht-mannigfaltige Dreiecke bekommen eigene Eckpunkte. */
	UDynamicMesh* BuildMesh(const FPartData& Part, int32& OutNonManifold)
	{
		UE::Geometry::FDynamicMesh3 Dynamic;
		Dynamic.EnableAttributes();
		Dynamic.Attributes()->EnableMaterialID();
		for (const FVector3d& Vertex : Part.Vertices)
		{
			Dynamic.AppendVertex(Vertex);
		}
		OutNonManifold = 0;
		for (int32 Index = 0; Index < Part.Triangles.Num(); ++Index)
		{
			const FIntVector& Tri = Part.Triangles[Index];
			int32 Triangle = Dynamic.AppendTriangle(UE::Geometry::FIndex3i(Tri.X, Tri.Y, Tri.Z));
			if (Triangle < 0)
			{
				++OutNonManifold;
				const int32 A = Dynamic.AppendVertex(Part.Vertices[Tri.X]);
				const int32 B = Dynamic.AppendVertex(Part.Vertices[Tri.Y]);
				const int32 C = Dynamic.AppendVertex(Part.Vertices[Tri.Z]);
				Triangle = Dynamic.AppendTriangle(UE::Geometry::FIndex3i(A, B, C));
			}
			if (Triangle >= 0)
			{
				const int32 Slot = Part.Slots[Index];
				Dynamic.Attributes()->GetMaterialID()->SetValue(Triangle, &Slot);
			}
		}
		UDynamicMesh* Mesh = NewObject<UDynamicMesh>(GetTransientPackage());
		Mesh->SetMesh(MoveTemp(Dynamic));
		return Mesh;
	}

	FVector ToVector(const TSharedPtr<FJsonObject>& Json, const TCHAR* Key)
	{
		const TArray<TSharedPtr<FJsonValue>>* Array = nullptr;
		if (Json->TryGetArrayField(Key, Array) && Array->Num() >= 3)
		{
			return FVector((*Array)[0]->AsNumber(), (*Array)[1]->AsNumber(), (*Array)[2]->AsNumber());
		}
		return FVector::ZeroVector;
	}

	void AddSocket(UStaticMesh* Mesh, const TCHAR* Name, const FVector& Location)
	{
		UStaticMeshSocket* Socket = NewObject<UStaticMeshSocket>(Mesh);
		Socket->SocketName = Name;
		Socket->RelativeLocation = Location;
		Mesh->AddSocket(Socket);
	}
}

int32 ULABuildKoboldCommandlet::Main(const FString& Params)
{
	const FString Source = FPaths::ProjectDir() / TEXT("Art/KoboldImport/");
	TArray<FPartData> Parts;
	if (!ReadParts(Source + TEXT("kobold_parts.bin"), Parts))
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("kobold_parts.bin fehlt oder ist ungültig: zuerst prepare_kobold.py ausführen"));
		return 1;
	}
	FString MetaText;
	TSharedPtr<FJsonObject> Meta;
	if (!FFileHelper::LoadFileToString(MetaText, *(Source + TEXT("kobold_meta.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(MetaText), Meta) || !Meta)
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("kobold_meta.json fehlt oder ist ungültig"));
		return 2;
	}

	// Farb-Slots: 0 Haut (getönt), 1 Rock, 2 Schwarz, 3 Weiß, 4 Zunge, 5 Braun
	UMaterial* Skin = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LADuckBody"), FLinearColor(0.17f, 0.22f, 0.04f), 0.8f, 0.f);
	UMaterial* Cloth = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LADuckBeak"), FLinearColor(0.08f, 0.012f, 0.022f), 0.9f, 0.f);
	UMaterial* Black = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LAKoboldBlack"), FLinearColor(0.01f, 0.01f, 0.01f), 0.6f, 0.f);
	UMaterial* White = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LADuckEyeWhite"), FLinearColor(0.95f, 0.93f, 0.85f), 0.3f, 0.f);
	UMaterial* Tongue = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LAKoboldTongue"), FLinearColor(0.82f, 0.74f, 0.4f), 0.5f, 0.f);
	UMaterial* Brown = LAAsset::MakeMaterial(DuckFolder, TEXT("M_LAKoboldBrown"), FLinearColor(0.1f, 0.05f, 0.02f), 0.85f, 0.f);
	TArray<UMaterialInterface*> Materials = { Skin, Cloth, Black, White, Tongue, Brown };
	for (UMaterial* Material : { Skin, Cloth, Black, White, Tongue, Brown })
	{
		if (!Material || !LAAsset::Save(Material))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Material konnte nicht gespeichert werden"));
			return 3;
		}
	}

	struct FTarget { const TCHAR* Part; const TCHAR* Asset; int32 Triangles; };
	const FTarget Targets[] = {
		{ TEXT("Torso"), TEXT("SM_LADuckTorso"), 2600 },
		{ TEXT("Head"), TEXT("SM_LADuckHead"), 4800 },
		{ TEXT("Arm"), TEXT("SM_LADuckWing"), 500 },
		{ TEXT("Leg"), TEXT("SM_LADuckLeg"), 700 },
	};
	for (const FTarget& Target : Targets)
	{
		const FPartData* Part = Parts.FindByPredicate([&](const FPartData& Candidate) { return Candidate.Name == Target.Part; });
		if (!Part)
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Teil %s fehlt"), Target.Part);
			return 4;
		}
		int32 NonManifold = 0;
		UDynamicMesh* Mesh = BuildMesh(*Part, NonManifold);

		FGeometryScriptSimplifyMeshOptions Options;
		Options.Method = EGeometryScriptRemoveMeshSimplificationType::AttributeAware;
		UGeometryScriptLibrary_MeshSimplifyFunctions::ApplySimplifyToTriangleCount(Mesh, Target.Triangles, Options);

		FGeometryScriptCalculateNormalsOptions NormalOptions;
		UGeometryScriptLibrary_MeshNormalsFunctions::RecomputeNormals(Mesh, NormalOptions);

		int32 Count = 0;
		TSet<int32> UsedSlots;
		Mesh->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Dynamic)
		{
			Count = Dynamic.TriangleCount();
			for (const int32 Triangle : Dynamic.TriangleIndicesItr())
			{
				int32 Slot = 0;
				Dynamic.Attributes()->GetMaterialID()->GetValue(Triangle, &Slot);
				UsedSlots.Add(Slot);
			}
		});
		UE_LOG(LAAsset::LogLAAsset, Display, TEXT("%s: %d Dreiecke nach Vereinfachung (nicht-mannigfaltig: %d), %d Farb-Slots"), Target.Part, Count, NonManifold, UsedSlots.Num());

		UStaticMesh* Asset = LAAsset::CreateStaticMesh(DuckFolder, Target.Asset, Mesh, Materials, /*bRecomputeNormals*/ false);
		if (!Asset)
		{
			return 5;
		}
		if (FString(Target.Part) == TEXT("Torso"))
		{
			// Gelenke als Sockets: LADuckBase liest sie, die Animation dreht die Teile um diese Punkte
			for (int32 Index = Asset->Sockets.Num() - 1; Index >= 0; --Index)
			{
				Asset->Sockets.RemoveAt(Index);
			}
			AddSocket(Asset, TEXT("Head"), ToVector(Meta, TEXT("joint_head")));
			AddSocket(Asset, TEXT("ArmL"), ToVector(Meta, TEXT("joint_arm_left")));
			AddSocket(Asset, TEXT("LegL"), ToVector(Meta, TEXT("joint_leg_left")));
			AddSocket(Asset, TEXT("HeadCenter"), ToVector(Meta, TEXT("head_center")));
			AddSocket(Asset, TEXT("HeadRadius"), FVector(Meta->GetNumberField(TEXT("head_radius")), 0.0, 0.0));
		}
		if (!LAAsset::Save(Asset))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("%s konnte nicht gespeichert werden"), Target.Asset);
			return 6;
		}
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Kobold aus der 3MF-Vorlage gebaut"));
	return 0;
}
