#include "LABuildSwampCommandlet.h"
#include "LAAssetUtils.h"
#include "UDynamicMesh.h"

namespace
{
	const FString WorldFolder = TEXT("/Game/LastArrow/Art/World/");

	/** Toter Baum: schiefer, sich verjüngender Stamm, knorrige Äste mit Gabelungen, ohne Laub. 0 = Rinde. */
	void BuildDeadTree(UDynamicMesh* Mesh)
	{
		FRandomStream Random(901);
		// Stamm in vier Stücken, leicht gebogen
		FVector Prev(0.f, 0.f, 0.f);
		const float Radii[] = { 24.f, 19.f, 14.f, 9.f };
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector Next = Prev + FVector(14.f * (i % 2 ? 1.f : -0.6f), 8.f * (i == 2 ? 1.f : -0.5f), 70.f);
			LAAsset::AppendTube(Mesh, 0, Prev, Next, Radii[i], 7);
			Prev = Next;
		}
		const FVector Top = Prev;
		LAAsset::AppendTube(Mesh, 0, Top, Top + FVector(-6.f, 4.f, 55.f), 6.f, 6);
		// Wurzeln
		for (int32 Root = 0; Root < 5; ++Root)
		{
			const float A = UE_TWO_PI * (Root + Random.FRand() * 0.4f) / 5.f;
			LAAsset::AppendTube(Mesh, 0, FVector(0.f, 0.f, 26.f), FVector(FMath::Cos(A) * 46.f, FMath::Sin(A) * 46.f, 0.f), 8.f, 5);
		}
		// Äste mit Gabeln
		struct FBranch { float Height; float Angle; float Length; float Rise; };
		const FBranch Branches[] = { { 110.f, 0.4f, 120.f, 60.f }, { 150.f, 2.2f, 135.f, 70.f }, { 190.f, 3.9f, 105.f, 55.f }, { 225.f, 5.3f, 90.f, 60.f }, { 175.f, 1.3f, 80.f, 40.f } };
		for (const FBranch& B : Branches)
		{
			const float Fraction = FMath::Clamp(B.Height / 280.f, 0.f, 1.f);
			const FVector Start = FVector(FMath::Lerp(0.f, 14.f, Fraction), FMath::Lerp(0.f, -4.f, Fraction), B.Height);
			const FVector Dir(FMath::Cos(B.Angle), FMath::Sin(B.Angle), 0.f);
			const FVector Mid = Start + Dir * (B.Length * 0.55f) + FVector(0.f, 0.f, B.Rise * 0.5f);
			const FVector End = Start + Dir * B.Length + FVector(0.f, 0.f, B.Rise);
			LAAsset::AppendTube(Mesh, 0, Start, Mid, 7.f, 6);
			LAAsset::AppendTube(Mesh, 0, Mid, End, 4.5f, 5);
			// Gabel: zwei Zweige
			for (const float Side : { -1.f, 1.f })
			{
				const FVector Twig = End + FVector(-Dir.Y * Side * 28.f, Dir.X * Side * 28.f, 30.f) + Dir * 14.f;
				LAAsset::AppendTube(Mesh, 0, Mid + Dir * 10.f, Twig, 3.2f, 5);
			}
		}
	}

	/** Trauerweide: kurzer, krummer Stamm, ausladende Krone aus Kugeln und lange hängende Zweige. 0 = Rinde, 1 = Laub. */
	void BuildWillow(UDynamicMesh* Mesh)
	{
		FRandomStream Random(902);
		LAAsset::AppendTube(Mesh, 0, FVector(0.f, 0.f, 0.f), FVector(10.f, 0.f, 90.f), 26.f, 8);
		LAAsset::AppendTube(Mesh, 0, FVector(10.f, 0.f, 90.f), FVector(-6.f, 8.f, 170.f), 18.f, 8);
		LAAsset::AppendTube(Mesh, 0, FVector(-6.f, 8.f, 150.f), FVector(70.f, 30.f, 225.f), 9.f, 6);
		LAAsset::AppendTube(Mesh, 0, FVector(-6.f, 8.f, 150.f), FVector(-70.f, -40.f, 215.f), 9.f, 6);
		const FVector Blobs[] = { FVector(0.f, 0.f, 250.f), FVector(80.f, 30.f, 235.f), FVector(-75.f, -40.f, 230.f), FVector(20.f, -80.f, 225.f), FVector(-20.f, 85.f, 232.f) };
		const float BlobSize[] = { 95.f, 70.f, 72.f, 62.f, 64.f };
		for (int32 i = 0; i < 5; ++i)
		{
			LAAsset::AppendEllipsoid(Mesh, 1, Blobs[i], FVector(BlobSize[i], BlobSize[i], BlobSize[i] * 0.55f), FQuat::Identity, 9);
		}
		// Hängende Zweige rund um die Krone
		for (int32 Strand = 0; Strand < 34; ++Strand)
		{
			const float A = UE_TWO_PI * (Strand + Random.FRand() * 0.8f) / 34.f;
			const float Reach = Random.FRandRange(70.f, 150.f);
			const FVector Top(FMath::Cos(A) * Reach + 6.f, FMath::Sin(A) * Reach, Random.FRandRange(200.f, 240.f));
			const float Length = Random.FRandRange(110.f, 190.f);
			const FVector Mid = Top + FVector(FMath::Cos(A) * 14.f, FMath::Sin(A) * 14.f, -Length * 0.5f);
			LAAsset::AppendTube(Mesh, 1, Top, Mid, 5.5f, 4);
			LAAsset::AppendTube(Mesh, 1, Mid, Mid + FVector(FMath::Cos(A) * 6.f, FMath::Sin(A) * 6.f, -Length * 0.5f), 3.2f, 4);
		}
	}

	/** Schilfbüschel mit Rohrkolben, etwa 45 bis 85 hoch. 0 = Halm, 1 = Kolben. */
	void BuildReed(UDynamicMesh* Mesh)
	{
		FRandomStream Random(903);
		for (int32 Stalk = 0; Stalk < 8; ++Stalk)
		{
			const float A = UE_TWO_PI * Random.FRand();
			const float Offset = Random.FRandRange(0.f, 14.f);
			const FVector Base(FMath::Cos(A) * Offset, FMath::Sin(A) * Offset, 0.f);
			const float Height = Random.FRandRange(45.f, 85.f);
			const float Lean = Random.FRandRange(4.f, 14.f);
			const float LeanAngle = UE_TWO_PI * Random.FRand();
			const FVector Tip = Base + FVector(FMath::Cos(LeanAngle) * Lean, FMath::Sin(LeanAngle) * Lean, Height);
			LAAsset::AppendTube(Mesh, 0, Base, Base + (Tip - Base) * 0.55f, 1.5f, 4);
			LAAsset::AppendTube(Mesh, 0, Base + (Tip - Base) * 0.55f, Tip, 1.0f, 4);
			if (Stalk % 3 == 0)
			{
				LAAsset::AppendEllipsoid(Mesh, 1, Tip - FVector(0.f, 0.f, 6.f), FVector(3.4f, 3.4f, 11.f), FQuat::Identity, 5);
			}
		}
	}

	template <typename TFill>
	bool Build(const TCHAR* Name, const TArray<UMaterialInterface*>& Materials, TFill Fill, bool bSolid)
	{
		UDynamicMesh* Geometry = NewObject<UDynamicMesh>(GetTransientPackage());
		Fill(Geometry);
		UStaticMesh* Mesh = LAAsset::CreateStaticMesh(WorldFolder, Name, Geometry, Materials);
		if (!Mesh)
		{
			return false;
		}
		if (bSolid)
		{
			LAAsset::UseComplexCollision(Mesh);
		}
		return LAAsset::Save(Mesh);
	}
}

int32 ULABuildSwampCommandlet::Main(const FString& Params)
{
	using LAAsset::MakeNoiseMaterial;
	using LAAsset::MakeMaterial;
	TArray<UMaterial*> All;

	// Gelände und Wege: Moos, Schlammflecken und glatte Pfützen; Wege als nasser Schlamm
	All.Add(LAAsset::MakeSwampGroundMaterial(WorldFolder, TEXT("M_LASwampMoss"), FLinearColor(0.07f, 0.13f, 0.04f), FLinearColor(0.2f, 0.27f, 0.07f),
		FLinearColor(0.09f, 0.065f, 0.04f), FLinearColor(0.015f, 0.06f, 0.05f)));
	All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LASwampMud"), FLinearColor(0.07f, 0.05f, 0.03f), FLinearColor(0.17f, 0.12f, 0.07f), 0.9f, 0.012f));
	All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LASwampMudRut"), FLinearColor(0.035f, 0.026f, 0.016f), FLinearColor(0.09f, 0.065f, 0.04f), 0.8f, 0.02f));

	// Wasser trüb und grün, langsamer; Schaum als Algenteppich
	LAAsset::FFlowLook Murk;
	Murk.Deep = FLinearColor(0.012f, 0.07f, 0.05f);
	Murk.Shallow = FLinearColor(0.09f, 0.21f, 0.1f);
	Murk.Light = FLinearColor(0.45f, 0.6f, 0.3f);
	Murk.Foam = FLinearColor(0.55f, 0.7f, 0.32f);
	Murk.SpeedScale = 0.45f;
	Murk.StreakCut = 0.54f;
	Murk.Roughness = 0.25f;
	All.Add(LAAsset::MakeFlowMaterial(WorldFolder, TEXT("M_LASwampWater"), false, Murk));
	All.Add(LAAsset::MakeFlowMaterial(WorldFolder, TEXT("M_LASwampFoam"), true, Murk));

	// Pflanzen und Holz
	All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LASwampBark"), FLinearColor(0.035f, 0.028f, 0.025f), FLinearColor(0.11f, 0.085f, 0.065f), 0.9f, 0.04f));
	All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LASwampLeaf"), FLinearColor(0.07f, 0.17f, 0.05f), FLinearColor(0.22f, 0.32f, 0.09f), 0.85f, 0.025f));
	All.Add(MakeMaterial(WorldFolder, TEXT("M_LASwampMushCap"), FLinearColor(0.1f, 0.65f, 0.55f), 0.5f, 0.f, FLinearColor(0.1f, 1.4f, 1.1f)));
	All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LASwampReedBlade"), FLinearColor(0.24f, 0.26f, 0.08f), FLinearColor(0.55f, 0.5f, 0.2f), 0.9f, 0.08f));
	All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LASwampBushLeaf"), FLinearColor(0.04f, 0.14f, 0.07f), FLinearColor(0.13f, 0.26f, 0.1f), 0.85f, 0.03f));
	All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LASwampWood"), FLinearColor(0.12f, 0.09f, 0.06f), FLinearColor(0.27f, 0.2f, 0.12f), 0.85f, 0.05f));
	All.Add(MakeMaterial(WorldFolder, TEXT("M_LASwampWisp"), FLinearColor(0.4f, 1.f, 0.8f), 0.4f, 0.f, FLinearColor(0.6f, 3.f, 2.2f)));
	All.Add(MakeMaterial(WorldFolder, TEXT("M_LACattail"), FLinearColor(0.22f, 0.09f, 0.04f), 0.9f, 0.f));

	// Koboldburg im Sumpf: moosiger Stein, Schleim, Strohdach
	All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LASwampStone"), FLinearColor(0.05f, 0.07f, 0.05f), FLinearColor(0.16f, 0.2f, 0.13f), 0.95f, 0.03f));
	All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LASwampStone2"), FLinearColor(0.08f, 0.09f, 0.07f), FLinearColor(0.22f, 0.25f, 0.17f), 0.95f, 0.035f));
	All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LASwampSlime"), FLinearColor(0.12f, 0.26f, 0.05f), FLinearColor(0.34f, 0.5f, 0.1f), 0.5f, 0.05f));
	All.Add(LAAsset::MakeBandedMaterial(WorldFolder, TEXT("M_LASwampThatch"), FLinearColor(0.2f, 0.16f, 0.07f), 0.9f, 0.32f));

	for (UMaterial* Material : All)
	{
		if (!Material || !LAAsset::Save(Material))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Sumpf-Material konnte nicht gebaut oder gespeichert werden"));
			return 3;
		}
	}
	auto Mat = [](const TCHAR* Name) { return LoadObject<UMaterialInterface>(nullptr, *(WorldFolder + Name + TEXT(".") + Name)); };
	if (!Build(TEXT("SM_LATreeDead"), { Mat(TEXT("M_LASwampBark")) }, BuildDeadTree, true)
		|| !Build(TEXT("SM_LATreeWillow"), { Mat(TEXT("M_LASwampBark")), Mat(TEXT("M_LASwampLeaf")) }, BuildWillow, true)
		|| !Build(TEXT("SM_LAReed"), { Mat(TEXT("M_LASwampReedBlade")), Mat(TEXT("M_LACattail")) }, BuildReed, false))
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Sumpf-Meshes konnten nicht gebaut werden"));
		return 4;
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Sumpf-Ausstattung gebaut"));
	return 0;
}
