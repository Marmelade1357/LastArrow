#include "LASimplifyKoboldCommandlet.h"
#include "LAAssetUtils.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "GeometryScript/MeshSimplifyFunctions.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"

int32 ULASimplifyKoboldCommandlet::Main(const FString& Params)
{
	int32 TargetTriangles = 9000;
	FParse::Value(*Params, TEXT("tris="), TargetTriangles);

	TArray<uint8> Bytes;
	const FString Source = FPaths::ProjectDir() / TEXT("Art/KoboldImport/");
	if (!FFileHelper::LoadFileToArray(Bytes, *(Source + TEXT("kobold_full.bin"))) || Bytes.Num() < 32 || FMemory::Memcmp(Bytes.GetData(), "KOB1", 4) != 0)
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("kobold_full.bin fehlt: zuerst prepare_kobold.py ausführen"));
		return 1;
	}
	int32 Cursor = 8 + 16;   // Kopf, Teilanzahl, Name
	auto ReadU32 = [&]() { uint32 Value; FMemory::Memcpy(&Value, &Bytes[Cursor], 4); Cursor += 4; return Value; };
	auto ReadF32 = [&]() { float Value; FMemory::Memcpy(&Value, &Bytes[Cursor], 4); Cursor += 4; return Value; };
	const uint32 VertexCount = ReadU32();
	const uint32 TriangleCount = ReadU32();

	UE::Geometry::FDynamicMesh3 Dynamic;
	Dynamic.EnableAttributes();
	Dynamic.Attributes()->EnableMaterialID();
	for (uint32 Index = 0; Index < VertexCount; ++Index)
	{
		const double X = ReadF32();
		const double Y = ReadF32();
		const double Z = ReadF32();
		Dynamic.AppendVertex(FVector3d(X, Y, Z));
	}
	TArray<UE::Geometry::FIndex3i> Triangles;
	for (uint32 Index = 0; Index < TriangleCount; ++Index)
	{
		const int32 A = int32(ReadU32());
		const int32 B = int32(ReadU32());
		const int32 C = int32(ReadU32());
		Triangles.Add(UE::Geometry::FIndex3i(A, B, C));
	}
	for (uint32 Index = 0; Index < TriangleCount; ++Index)
	{
		int32 Triangle = Dynamic.AppendTriangle(Triangles[Index]);
		if (Triangle < 0)
		{
			const int32 A = Dynamic.AppendVertex(Dynamic.GetVertex(Triangles[Index].A));
			const int32 B = Dynamic.AppendVertex(Dynamic.GetVertex(Triangles[Index].B));
			const int32 C = Dynamic.AppendVertex(Dynamic.GetVertex(Triangles[Index].C));
			Triangle = Dynamic.AppendTriangle(UE::Geometry::FIndex3i(A, B, C));
		}
		const int32 Slot = Bytes[Cursor + Index];
		if (Triangle >= 0)
		{
			Dynamic.Attributes()->GetMaterialID()->SetValue(Triangle, &Slot);
		}
	}

	UDynamicMesh* Mesh = NewObject<UDynamicMesh>(GetTransientPackage());
	Mesh->SetMesh(MoveTemp(Dynamic));
	FGeometryScriptSimplifyMeshOptions Options;
	Options.Method = EGeometryScriptRemoveMeshSimplificationType::AttributeAware;
	UGeometryScriptLibrary_MeshSimplifyFunctions::ApplySimplifyToTriangleCount(Mesh, TargetTriangles, Options);

	// Zurückschreiben: kompakt (nur benutzte Eckpunkte), Material-ID je Dreieck
	TArray<uint8> Out;
	Out.Append(reinterpret_cast<const uint8*>("KOB1"), 4);
	const uint32 PartCount = 1;
	Out.Append(reinterpret_cast<const uint8*>(&PartCount), 4);
	uint8 Name[16] = {};
	FMemory::Memcpy(Name, "Simple", 6);
	Out.Append(Name, 16);
	int32 OutVertices = 0;
	int32 OutTriangles = 0;
	TArray<float> VertexData;
	TArray<uint32> TriangleData;
	TArray<uint8> SlotData;
	Mesh->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Simple)
	{
		TMap<int32, int32> Remap;
		for (const int32 Triangle : Simple.TriangleIndicesItr())
		{
			const UE::Geometry::FIndex3i Tri = Simple.GetTriangle(Triangle);
			for (int32 Corner = 0; Corner < 3; ++Corner)
			{
				if (!Remap.Contains(Tri[Corner]))
				{
					Remap.Add(Tri[Corner], Remap.Num());
					const FVector3d P = Simple.GetVertex(Tri[Corner]);
					VertexData.Add(float(P.X)); VertexData.Add(float(P.Y)); VertexData.Add(float(P.Z));
				}
			}
			TriangleData.Add(uint32(Remap[Tri.A])); TriangleData.Add(uint32(Remap[Tri.B])); TriangleData.Add(uint32(Remap[Tri.C]));
			int32 Slot = 0;
			Simple.Attributes()->GetMaterialID()->GetValue(Triangle, &Slot);
			SlotData.Add(uint8(Slot));
		}
		OutVertices = Remap.Num();
		OutTriangles = Simple.TriangleCount();
	});
	const uint32 VC = uint32(OutVertices);
	const uint32 TC = uint32(OutTriangles);
	Out.Append(reinterpret_cast<const uint8*>(&VC), 4);
	Out.Append(reinterpret_cast<const uint8*>(&TC), 4);
	Out.Append(reinterpret_cast<const uint8*>(VertexData.GetData()), VertexData.Num() * 4);
	Out.Append(reinterpret_cast<const uint8*>(TriangleData.GetData()), TriangleData.Num() * 4);
	Out.Append(SlotData);
	if (!FFileHelper::SaveArrayToFile(Out, *(Source + TEXT("kobold_simple.bin"))))
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("kobold_simple.bin konnte nicht geschrieben werden"));
		return 2;
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Kobold vereinfacht: %d Ecken, %d Dreiecke"), OutVertices, OutTriangles);
	return 0;
}
