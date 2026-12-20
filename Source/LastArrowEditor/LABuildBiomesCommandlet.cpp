#include "LABuildBiomesCommandlet.h"
#include "LAAssetUtils.h"

namespace
{
	const FString WorldFolder = TEXT("/Game/LastArrow/Art/World/");
	using LAAsset::MakeNoiseMaterial;
	using LAAsset::MakeMaterial;
	using C = FLinearColor;

	void Frost(TArray<UMaterial*>& All)
	{
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAFrostSnow"), C(0.55f, 0.62f, 0.74f), C(0.86f, 0.9f, 0.97f), 0.8f, 0.0016f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAFrostPath"), C(0.26f, 0.23f, 0.23f), C(0.5f, 0.45f, 0.42f), 0.9f, 0.012f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAFrostPathRut"), C(0.13f, 0.11f, 0.11f), C(0.28f, 0.24f, 0.23f), 0.8f, 0.02f));
		LAAsset::FFlowLook Ice;
		Ice.Deep = C(0.02f, 0.12f, 0.25f);
		Ice.Shallow = C(0.2f, 0.5f, 0.7f);
		Ice.Light = C(0.8f, 0.95f, 1.f);
		Ice.Foam = C(0.95f, 1.f, 1.f);
		Ice.SpeedScale = 0.6f;
		Ice.Roughness = 0.15f;
		All.Add(LAAsset::MakeFlowMaterial(WorldFolder, TEXT("M_LAFrostWater"), false, Ice));
		All.Add(LAAsset::MakeFlowMaterial(WorldFolder, TEXT("M_LAFrostFoam"), true, Ice));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAFrostBark"), C(0.04f, 0.03f, 0.03f), C(0.14f, 0.1f, 0.08f), 0.9f, 0.04f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAFrostLeaf"), C(0.25f, 0.38f, 0.35f), C(0.85f, 0.92f, 0.95f), 0.85f, 0.03f));
		All.Add(MakeMaterial(WorldFolder, TEXT("M_LAFrostCrystal"), C(0.5f, 0.9f, 1.f), 0.2f, 0.f, C(0.4f, 1.2f, 1.8f)));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAFrostBlade"), C(0.5f, 0.55f, 0.5f), C(0.85f, 0.9f, 0.85f), 0.9f, 0.08f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAFrostBushLeaf"), C(0.35f, 0.45f, 0.42f), C(0.8f, 0.88f, 0.9f), 0.85f, 0.03f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAFrostWood"), C(0.18f, 0.14f, 0.1f), C(0.38f, 0.3f, 0.22f), 0.85f, 0.05f));
		All.Add(MakeMaterial(WorldFolder, TEXT("M_LAFrostSpark"), C(0.7f, 0.9f, 1.f), 0.3f, 0.f, C(1.5f, 2.5f, 3.5f)));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAFrostStone"), C(0.2f, 0.24f, 0.3f), C(0.5f, 0.56f, 0.64f), 0.9f, 0.03f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAFrostStone2"), C(0.28f, 0.32f, 0.38f), C(0.62f, 0.68f, 0.76f), 0.9f, 0.035f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAFrostIce"), C(0.5f, 0.75f, 0.9f), C(0.8f, 0.95f, 1.f), 0.25f, 0.05f));
		All.Add(LAAsset::MakeBandedMaterial(WorldFolder, TEXT("M_LAFrostRoof"), C(0.72f, 0.78f, 0.88f), 0.8f, 0.32f));
	}

	void Ember(TArray<UMaterial*>& All)
	{
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAEmberAsh"), C(0.035f, 0.033f, 0.032f), C(0.1f, 0.09f, 0.085f), 0.95f, 0.0016f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAEmberPath"), C(0.02f, 0.015f, 0.015f), C(0.08f, 0.05f, 0.04f), 1.f, 0.012f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAEmberPathRut"), C(0.01f, 0.008f, 0.008f), C(0.04f, 0.025f, 0.02f), 0.9f, 0.02f));
		LAAsset::FFlowLook Lava;
		Lava.Deep = C(0.3f, 0.03f, 0.f);
		Lava.Shallow = C(1.f, 0.25f, 0.02f);
		Lava.Light = C(1.f, 0.7f, 0.1f);
		Lava.Foam = C(1.f, 0.5f, 0.1f);
		Lava.SpeedScale = 0.5f;
		Lava.Roughness = 0.6f;
		All.Add(LAAsset::MakeFlowMaterial(WorldFolder, TEXT("M_LAEmberLava"), false, Lava));
		All.Add(LAAsset::MakeFlowMaterial(WorldFolder, TEXT("M_LAEmberFoam"), true, Lava));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAEmberBark"), C(0.01f, 0.01f, 0.01f), C(0.05f, 0.04f, 0.035f), 0.95f, 0.04f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAEmberLeaf"), C(0.12f, 0.03f, 0.02f), C(0.4f, 0.1f, 0.03f), 0.9f, 0.03f));
		All.Add(MakeMaterial(WorldFolder, TEXT("M_LAEmberGlow"), C(1.f, 0.35f, 0.05f), 0.5f, 0.f, C(3.f, 1.f, 0.2f)));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAEmberBlade"), C(0.12f, 0.07f, 0.04f), C(0.35f, 0.18f, 0.08f), 0.9f, 0.08f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAEmberBushLeaf"), C(0.1f, 0.05f, 0.03f), C(0.3f, 0.12f, 0.05f), 0.9f, 0.03f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAEmberWood"), C(0.06f, 0.04f, 0.03f), C(0.15f, 0.1f, 0.08f), 0.9f, 0.05f));
		All.Add(MakeMaterial(WorldFolder, TEXT("M_LAEmberSpark"), C(1.f, 0.5f, 0.1f), 0.4f, 0.f, C(4.f, 1.5f, 0.3f)));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAEmberStone"), C(0.06f, 0.04f, 0.04f), C(0.2f, 0.1f, 0.08f), 0.95f, 0.03f));
		All.Add(MakeNoiseMaterial(WorldFolder, TEXT("M_LAEmberStone2"), C(0.1f, 0.05f, 0.04f), C(0.28f, 0.13f, 0.09f), 0.95f, 0.035f));
		All.Add(MakeMaterial(WorldFolder, TEXT("M_LAEmberMagma"), C(0.8f, 0.15f, 0.02f), 0.6f, 0.f, C(2.f, 0.4f, 0.05f)));
		All.Add(LAAsset::MakeBandedMaterial(WorldFolder, TEXT("M_LAEmberRoof"), C(0.3f, 0.08f, 0.04f), 0.85f, 0.32f));
	}
}

int32 ULABuildBiomesCommandlet::Main(const FString& Params)
{
	TArray<UMaterial*> All;
	Frost(All);
	Ember(All);
	for (UMaterial* Material : All)
	{
		if (!Material || !LAAsset::Save(Material))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Gebiets-Material konnte nicht gebaut oder gespeichert werden"));
			return 3;
		}
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Frostland und Aschland gebaut: %d Materialien"), All.Num());
	return 0;
}
