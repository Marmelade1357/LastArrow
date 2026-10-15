#pragma once

#include "CoreMinimal.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Factories/MaterialFactoryNew.h"
#include "GeometryScript/MeshAssetFunctions.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionFrac.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionMax.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionSine.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTransformPosition.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNoise.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "MaterialEditingLibrary.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "UDynamicMesh.h"
#include "UObject/SavePackage.h"

/** Gemeinsame Hilfen der Editor-Befehle, die Modelle und Materialien aus Code erzeugen (LABuildBow, LABuildDucks). */
namespace LAAsset
{
	DEFINE_LOG_CATEGORY_STATIC(LogLAAsset, Log, All);

	inline bool Save(UObject* Asset)
	{
		UPackage* Package = Asset->GetOutermost();
		Package->MarkPackageDirty();
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		return UPackage::SavePackage(Package, Asset, *File, Args);
	}

	/** Einfaches Material: Farbparameter "Color", Rauheit, Metall und optional Leuchten (Parameter "Glow"). */
	inline UMaterial* MakeMaterial(const FString& Folder, const FString& Name, const FLinearColor& Color,
		float Roughness, float Metallic, const FLinearColor& Emissive = FLinearColor::Black)
	{
		UPackage* Package = CreatePackage(*(Folder + Name));
		UMaterial* Material = FindObject<UMaterial>(Package, *Name);
		if (!Material)
		{
			Material = LoadObject<UMaterial>(nullptr, *(Folder + Name + TEXT(".") + Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
		}
		if (!Material)
		{
			UMaterialFactoryNew* Factory = NewObject<UMaterialFactoryNew>();
			Material = Cast<UMaterial>(Factory->FactoryCreateNew(UMaterial::StaticClass(), Package, *Name, RF_Public | RF_Standalone, nullptr, GWarn));
			FAssetRegistryModule::AssetCreated(Material);
		}
		UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material);
		Material->bUsedWithInstancedStaticMeshes = true;   // Bäume, Pilze, Glühwürmchen laufen als Instanzen
		Material->bUsedWithSkeletalMesh = true;            // geskinnter Kobold
		Material->bUsedWithNanite = true;                  // Nanite-Meshes: sonst Standardmaterial und Neukompilieren bei jedem Start

		auto* ColorParam = Cast<UMaterialExpressionVectorParameter>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionVectorParameter::StaticClass(), -400, 0));
		ColorParam->ParameterName = TEXT("Color");
		ColorParam->DefaultValue = Color;
		UMaterialEditingLibrary::ConnectMaterialProperty(ColorParam, FString(), MP_BaseColor);

		auto* RoughnessValue = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant::StaticClass(), -400, 200));
		RoughnessValue->R = Roughness;
		UMaterialEditingLibrary::ConnectMaterialProperty(RoughnessValue, FString(), MP_Roughness);

		auto* MetallicValue = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant::StaticClass(), -400, 400));
		MetallicValue->R = Metallic;
		UMaterialEditingLibrary::ConnectMaterialProperty(MetallicValue, FString(), MP_Metallic);

		if (!Emissive.Equals(FLinearColor::Black))
		{
			auto* Glow = Cast<UMaterialExpressionVectorParameter>(
				UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionVectorParameter::StaticClass(), -400, 600));
			Glow->ParameterName = TEXT("Glow");
			Glow->DefaultValue = Emissive;
			UMaterialEditingLibrary::ConnectMaterialProperty(Glow, FString(), MP_EmissiveColor);
		}

		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}

	/**
	 * Fahnentuch im Wind: Verschiebung quer zum Tuch als laufende Welle, die zum freien Ende (U = 1) hin stärker wird;
	 * die Stangenseite (U = 0) bleibt fest. Das Tuch ist beidseitig sichtbar.
	 */
	inline void AddFlagWave(UMaterial* Material, float Amplitude, float Speed, float Frequency)
	{
		auto Make = [Material](UClass* Class, int32 X, int32 Y) { return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y); };
		auto* Time = Cast<UMaterialExpressionTime>(Make(UMaterialExpressionTime::StaticClass(), -1400, 700));
		auto* TimeSpeed = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -1200, 700));
		TimeSpeed->ConstB = Speed;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Time, FString(), TimeSpeed, TEXT("A"));
		auto* Coord = Cast<UMaterialExpressionTextureCoordinate>(Make(UMaterialExpressionTextureCoordinate::StaticClass(), -1400, 900));
		auto* U = Cast<UMaterialExpressionComponentMask>(Make(UMaterialExpressionComponentMask::StaticClass(), -1200, 900));
		U->R = true;
		U->G = false;
		U->B = false;
		U->A = false;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Coord, FString(), U, TEXT(""));
		auto* UFreq = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -1000, 900));
		UFreq->ConstB = Frequency;
		UMaterialEditingLibrary::ConnectMaterialExpressions(U, FString(), UFreq, TEXT("A"));
		auto* Phase = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -800, 800));
		UMaterialEditingLibrary::ConnectMaterialExpressions(TimeSpeed, FString(), Phase, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(UFreq, FString(), Phase, TEXT("B"));
		auto* Wave = Cast<UMaterialExpressionSine>(Make(UMaterialExpressionSine::StaticClass(), -600, 800));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Phase, FString(), Wave, TEXT(""));
		auto* Weighted = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -400, 800));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Wave, FString(), Weighted, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(U, FString(), Weighted, TEXT("B"));
		auto* Scaled = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -200, 800));
		Scaled->ConstB = Amplitude;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Weighted, FString(), Scaled, TEXT("A"));
		auto* Axis = Cast<UMaterialExpressionConstant3Vector>(Make(UMaterialExpressionConstant3Vector::StaticClass(), -200, 950));
		Axis->Constant = FLinearColor(1.f, 0.f, 0.f);
		auto* Offset = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), 0, 850));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Scaled, FString(), Offset, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Axis, FString(), Offset, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Offset, FString(), MP_WorldPositionOffset);
		Material->TwoSided = true;
		UMaterialEditingLibrary::RecompileMaterial(Material);
	}

	/**
	 * Material mit lebendiger Farbe: ein mehrstufiges Rauschen Ã¼ber die Weltposition mischt zwischen zwei Farben
	 * (Gras mit helleren und dunkleren Flecken, Erde, Fahrspuren). Scale ist die Rauschfrequenz je Weltmeter-Einheit.
	 */
	inline UMaterial* MakeNoiseMaterial(const FString& Folder, const FString& Name, const FLinearColor& ColorA, const FLinearColor& ColorB,
		float Roughness, float Scale)
	{
		UMaterial* Material = MakeMaterial(Folder, Name, ColorA, Roughness, 0.f);
		if (!Material)
		{
			return nullptr;
		}
		auto* A = Cast<UMaterialExpressionConstant3Vector>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant3Vector::StaticClass(), -800, 0));
		A->Constant = ColorA;
		auto* B = Cast<UMaterialExpressionConstant3Vector>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant3Vector::StaticClass(), -800, 150));
		B->Constant = ColorB;
		auto* Position = Cast<UMaterialExpressionWorldPosition>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionWorldPosition::StaticClass(), -900, 400));
		auto* Noise = Cast<UMaterialExpressionNoise>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionNoise::StaticClass(), -650, 400));
		Noise->Scale = Scale;
		Noise->Quality = 1;
		Noise->NoiseFunction = NOISEFUNCTION_GradientALU;
		Noise->Levels = 2;
		Noise->LevelScale = 2.f;
		Noise->OutputMin = 0.f;
		Noise->OutputMax = 1.f;
		Noise->bTurbulence = false;
		auto* Mix = Cast<UMaterialExpressionLinearInterpolate>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionLinearInterpolate::StaticClass(), -400, 100));
		Noise->Position.Connect(0, Position);
		UMaterialEditingLibrary::ConnectMaterialExpressions(A, FString(), Mix, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(B, FString(), Mix, TEXT("B"));
		auto* Clamp = Cast<UMaterialExpressionSaturate>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionSaturate::StaticClass(), -520, 400));
		// Feine Körnung über dem groben Fleckenmuster: Stein und Boden wirken nicht mehr verwaschen
		auto* Grain = Cast<UMaterialExpressionNoise>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionNoise::StaticClass(), -650, 600));
		Grain->Scale = Scale * 9.f;
		Grain->Quality = 1;
		Grain->NoiseFunction = NOISEFUNCTION_GradientALU;
		Grain->Levels = 2;
		Grain->LevelScale = 2.f;
		Grain->OutputMin = 0.f;
		Grain->OutputMax = 1.f;
		Grain->bTurbulence = false;
		Grain->Position.Connect(0, Position);
		auto* CoarsePart = Cast<UMaterialExpressionMultiply>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionMultiply::StaticClass(), -560, 440));
		CoarsePart->ConstB = 0.7f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Noise, FString(), CoarsePart, TEXT("A"));
		auto* GrainPart = Cast<UMaterialExpressionMultiply>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionMultiply::StaticClass(), -560, 620));
		GrainPart->ConstB = 0.3f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Grain, FString(), GrainPart, TEXT("A"));
		auto* Blend = Cast<UMaterialExpressionAdd>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionAdd::StaticClass(), -470, 500));
		UMaterialEditingLibrary::ConnectMaterialExpressions(CoarsePart, FString(), Blend, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(GrainPart, FString(), Blend, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Blend, FString(), Clamp, TEXT(""));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Clamp, FString(), Mix, TEXT("Alpha"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Mix, FString(), MP_BaseColor);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}


	/**
	 * Material wie MakeMaterial, das sich über den Parameter "Fade" (1 = ganz sichtbar, 0 = weg) in Löcher auflöst (Masked, Rauschen im Weltraum).
	 * Masked statt durchscheinend, damit es auch auf Nanite-Meshes funktioniert; das Tor wird so beim Näherkommen durchlässig.
	 */
	inline UMaterial* MakeFadeMaterial(const FString& Folder, const FString& Name, const FLinearColor& Color, float Roughness, float Metallic, bool bSmooth = false)
	{
		UMaterial* Material = MakeMaterial(Folder, Name, Color, Roughness, Metallic);
		if (!Material)
		{
			return nullptr;
		}
		if (bSmooth)
		{
			// Weich durchscheinend: Der Parameter "Fade" ist die Deckkraft (nur für Meshes ohne Nanite)
			Material->BlendMode = BLEND_Translucent;
			Material->TwoSided = true;
			auto* Opacity = Cast<UMaterialExpressionScalarParameter>(UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionScalarParameter::StaticClass(), -1250, 1100));
			Opacity->ParameterName = TEXT("Fade");
			Opacity->DefaultValue = 1.f;
			UMaterialEditingLibrary::ConnectMaterialProperty(Opacity, FString(), MP_Opacity);
			UMaterialEditingLibrary::RecompileMaterial(Material);
			return Material;
		}
		Material->BlendMode = BLEND_Masked;
		Material->TwoSided = true;
		auto Make = [Material](UClass* Class, int32 X, int32 Y) { return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y); };
		auto* World = Cast<UMaterialExpressionWorldPosition>(Make(UMaterialExpressionWorldPosition::StaticClass(), -1500, 900));
		auto* Noise = Cast<UMaterialExpressionNoise>(Make(UMaterialExpressionNoise::StaticClass(), -1250, 900));
		Noise->Scale = 0.09f;
		Noise->Quality = 1;
		Noise->NoiseFunction = NOISEFUNCTION_GradientALU;
		Noise->Levels = 2;
		Noise->LevelScale = 2.f;
		Noise->OutputMin = 0.f;
		Noise->OutputMax = 1.f;
		Noise->bTurbulence = false;
		Noise->Position.Connect(0, World);
		auto* Fade = Cast<UMaterialExpressionScalarParameter>(Make(UMaterialExpressionScalarParameter::StaticClass(), -1250, 1100));
		Fade->ParameterName = TEXT("Fade");
		Fade->DefaultValue = 1.f;
		auto* One = Cast<UMaterialExpressionConstant>(Make(UMaterialExpressionConstant::StaticClass(), -1250, 1250));
		One->R = 1.f;
		auto* Threshold = Cast<UMaterialExpressionSubtract>(Make(UMaterialExpressionSubtract::StaticClass(), -1000, 1150));   // 1 - Fade
		UMaterialEditingLibrary::ConnectMaterialExpressions(One, FString(), Threshold, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Fade, FString(), Threshold, TEXT("B"));
		auto* Diff = Cast<UMaterialExpressionSubtract>(Make(UMaterialExpressionSubtract::StaticClass(), -780, 1000));        // Rauschen - Schwelle
		UMaterialEditingLibrary::ConnectMaterialExpressions(Noise, FString(), Diff, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Threshold, FString(), Diff, TEXT("B"));
		auto* Bias = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -600, 1000));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Diff, FString(), Bias, TEXT("A"));
		Bias->ConstB = 0.06f;
		auto* Steep = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -420, 1000));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Bias, FString(), Steep, TEXT("A"));
		Steep->ConstB = 40.f;
		auto* Clamp = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), -240, 1000));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Steep, FString(), Clamp, FString());
		UMaterialEditingLibrary::ConnectMaterialProperty(Clamp, FString(), MP_OpacityMask);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}

	/**
	 * Material mit Oberflächenmuster im Objektraum (Holzmaserung, Stahlkörnung, Stoffgewebe, Leder): das Muster bleibt am Teil,
	 * auch wenn es am Kobold mitläuft. Der Farbparameter "Color" bleibt die Grundfarbe und lässt sich einfärben; das Muster
	 * macht sie je nach Rauschen heller oder dunkler (Lo..Hi). Scale ist die Rauschfrequenz je Zentimeter, Stretch streckt das
	 * Rauschen je Achse (Maserung), Weave > 0 legt ein Gewebe aus Fäden darüber.
	 */
	inline UMaterial* MakePatternMaterial(const FString& Folder, const FString& Name, const FLinearColor& Color, float Roughness, float Metallic,
		float Scale, const FVector& Stretch, float Weave, float Lo, float Hi)
	{
		UMaterial* Material = MakeMaterial(Folder, Name, Color, Roughness, Metallic);
		if (!Material)
		{
			return nullptr;
		}
		auto Make = [Material](UClass* Class, int32 X, int32 Y) { return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y); };
		auto* World = Cast<UMaterialExpressionWorldPosition>(Make(UMaterialExpressionWorldPosition::StaticClass(), -1500, 300));
		auto* Local = Cast<UMaterialExpressionTransformPosition>(Make(UMaterialExpressionTransformPosition::StaticClass(), -1300, 300));
		Local->TransformSourceType = TRANSFORMPOSSOURCE_World;
		Local->TransformType = TRANSFORMPOSSOURCE_Local;
		UMaterialEditingLibrary::ConnectMaterialExpressions(World, FString(), Local, FString());
		auto* StretchValue = Cast<UMaterialExpressionConstant3Vector>(Make(UMaterialExpressionConstant3Vector::StaticClass(), -1300, 450));
		StretchValue->Constant = FLinearColor(Stretch.X, Stretch.Y, Stretch.Z);
		auto* Stretched = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -1100, 350));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Local, FString(), Stretched, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(StretchValue, FString(), Stretched, TEXT("B"));

		auto MakeNoise = [&](float Freq, int32 Y)
		{
			auto* Noise = Cast<UMaterialExpressionNoise>(Make(UMaterialExpressionNoise::StaticClass(), -900, Y));
			Noise->Scale = Freq;
			Noise->Quality = 1;
			Noise->NoiseFunction = NOISEFUNCTION_GradientALU;
			Noise->Levels = 2;
			Noise->LevelScale = 2.f;
			Noise->OutputMin = 0.f;
			Noise->OutputMax = 1.f;
			Noise->bTurbulence = false;
			Noise->Position.Connect(0, Stretched);
			return Noise;
		};
		auto* Coarse = MakeNoise(Scale, 300);
		auto* Fine = MakeNoise(Scale * 6.f, 500);
		auto* CoarsePart = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -700, 300));
		CoarsePart->ConstB = 0.6f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Coarse, FString(), CoarsePart, TEXT("A"));
		auto* FinePart = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -700, 500));
		FinePart->ConstB = 0.4f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Fine, FString(), FinePart, TEXT("A"));
		auto* Pattern = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -520, 400));
		UMaterialEditingLibrary::ConnectMaterialExpressions(CoarsePart, FString(), Pattern, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(FinePart, FString(), Pattern, TEXT("B"));
		UMaterialExpression* Shade = Pattern;

		if (Weave > 0.f)
		{
			// Fäden in zwei Richtungen: Produkt zweier Sinuswellen über X und Y des Teils
			auto WaveOf = [&](bool bX, int32 Y)
			{
				auto* Mask = Cast<UMaterialExpressionComponentMask>(Make(UMaterialExpressionComponentMask::StaticClass(), -1100, Y));
				Mask->R = bX; Mask->G = !bX; Mask->B = false; Mask->A = false;
				UMaterialEditingLibrary::ConnectMaterialExpressions(Local, FString(), Mask, FString());
				auto* Frequency = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -950, Y));
				Frequency->ConstB = Weave;
				UMaterialEditingLibrary::ConnectMaterialExpressions(Mask, FString(), Frequency, TEXT("A"));
				auto* Wave = Cast<UMaterialExpressionSine>(Make(UMaterialExpressionSine::StaticClass(), -800, Y));
				UMaterialEditingLibrary::ConnectMaterialExpressions(Frequency, FString(), Wave, FString());
				return Wave;
			};
			auto* WaveX = WaveOf(true, 700);
			auto* WaveY = WaveOf(false, 850);
			auto* Threads = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -650, 780));
			UMaterialEditingLibrary::ConnectMaterialExpressions(WaveX, FString(), Threads, TEXT("A"));
			UMaterialEditingLibrary::ConnectMaterialExpressions(WaveY, FString(), Threads, TEXT("B"));
			auto* ThreadsScaled = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -500, 780));
			ThreadsScaled->ConstB = 0.25f;
			UMaterialEditingLibrary::ConnectMaterialExpressions(Threads, FString(), ThreadsScaled, TEXT("A"));
			auto* WithThreads = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -350, 560));
			UMaterialEditingLibrary::ConnectMaterialExpressions(Pattern, FString(), WithThreads, TEXT("A"));
			UMaterialEditingLibrary::ConnectMaterialExpressions(ThreadsScaled, FString(), WithThreads, TEXT("B"));
			Shade = WithThreads;
		}
		auto* Clamped = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), -250, 460));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Shade, FString(), Clamped, FString());
		auto* Range = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -130, 460));
		Range->ConstB = Hi - Lo;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Clamped, FString(), Range, TEXT("A"));
		auto* Brightness = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -10, 460));
		Brightness->ConstB = Lo;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Range, FString(), Brightness, TEXT("A"));

		UMaterialExpressionVectorParameter* ColorParam = nullptr;
		for (UMaterialExpression* Expression : Material->GetExpressions())
		{
			if (auto* Param = Cast<UMaterialExpressionVectorParameter>(Expression); Param && Param->ParameterName == TEXT("Color"))
			{
				ColorParam = Param;
			}
		}
		if (!ColorParam)
		{
			return Material;
		}
		auto* Product = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), 130, 360));
		UMaterialEditingLibrary::ConnectMaterialExpressions(ColorParam, FString(), Product, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Brightness, FString(), Product, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Product, FString(), MP_BaseColor);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}


	/**
	 * Fließendes Wasser: zwei gestreckte Rauschschichten laufen mit der Zeit in Flussrichtung (Strom nach -Y, Quelle ist im
	 * Norden), helle Strömungsstreifen, flaches Wasser am Ufer (Quer-UV des Bandes) und tiefes in der Mitte.
	 * Foam = true: Schaumsaum als durchbrochene Spitze (Masked), die an den Rändern des Bandes ausläuft und mitströmt.
	 */
	/** Farben und Tempo des fließenden Wassers (Wald: klar und türkis, Sumpf: trüb und grün). */
	struct FFlowLook
	{
		FLinearColor Deep = FLinearColor(0.008f, 0.1f, 0.18f);
		FLinearColor Shallow = FLinearColor(0.06f, 0.33f, 0.36f);
		FLinearColor Light = FLinearColor(0.72f, 0.95f, 1.f);
		FLinearColor Foam = FLinearColor(0.95f, 0.99f, 1.f);
		float SpeedScale = 1.f;
		float StreakCut = 0.5f;
		float Roughness = 0.35f;
	};

	inline UMaterial* MakeFlowMaterial(const FString& Folder, const FString& Name, bool bFoam, const FFlowLook& Look = FFlowLook())
	{
		UMaterial* Material = MakeMaterial(Folder, Name, bFoam ? FLinearColor(0.9f, 0.97f, 1.f) : FLinearColor(0.06f, 0.4f, 0.55f), bFoam ? 0.5f : Look.Roughness, 0.f);
		if (!Material)
		{
			return nullptr;
		}
		auto Make = [Material](UClass* Class, int32 X, int32 Y) { return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y); };
		auto Link = [](UMaterialExpression* From, UMaterialExpression* To, const TCHAR* Input) { UMaterialEditingLibrary::ConnectMaterialExpressions(From, FString(), To, Input); };
		auto Vec = [&](float X, float Y, float Z, int32 PosX, int32 PosY)
		{
			auto* V = Cast<UMaterialExpressionConstant3Vector>(Make(UMaterialExpressionConstant3Vector::StaticClass(), PosX, PosY));
			V->Constant = FLinearColor(X, Y, Z);
			return V;
		};
		auto Scale = [&](UMaterialExpression* In, float Factor, int32 PosX, int32 PosY)
		{
			auto* M = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), PosX, PosY));
			M->ConstB = Factor;
			Link(In, M, TEXT("A"));
			return M;
		};

		// Strömung: Position, in Flussrichtung gestreckt, plus Zeit mal Geschwindigkeit entlang Y
		auto* World = Cast<UMaterialExpressionWorldPosition>(Make(UMaterialExpressionWorldPosition::StaticClass(), -2000, 0));
		auto* Stretch = bFoam ? Vec(1.f, 0.3f, 1.f, -2000, 150) : Vec(2.2f, 0.16f, 1.f, -2000, 150);   // Wasser: lange, schmale Strömungsstreifen
		auto* Stretched = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -1800, 50));
		Link(World, Stretched, TEXT("A"));
		Link(Stretch, Stretched, TEXT("B"));
		auto* Time = Cast<UMaterialExpressionTime>(Make(UMaterialExpressionTime::StaticClass(), -2000, 300));
		auto MakeLayer = [&](float Frequency, float Speed, int32 PosY)
		{
			auto* Distance = Scale(Time, Speed, -1800, PosY);
			auto* Direction = Vec(0.f, 1.f, 0.f, -1800, PosY + 80);
			auto* Offset = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -1600, PosY));
			Link(Direction, Offset, TEXT("A"));
			Link(Distance, Offset, TEXT("B"));
			auto* Moved = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -1400, PosY));
			Link(Stretched, Moved, TEXT("A"));
			Link(Offset, Moved, TEXT("B"));
			auto* Noise = Cast<UMaterialExpressionNoise>(Make(UMaterialExpressionNoise::StaticClass(), -1200, PosY));
			Noise->Scale = Frequency;
			Noise->Quality = 1;
			Noise->NoiseFunction = NOISEFUNCTION_GradientALU;
			Noise->Levels = 3;
			Noise->LevelScale = 2.f;
			Noise->OutputMin = 0.f;
			Noise->OutputMax = 1.f;
			Noise->bTurbulence = false;
			Noise->Position.Connect(0, Moved);
			return Noise;
		};
		auto* LayerA = MakeLayer(bFoam ? 0.012f : 0.004f, (bFoam ? 25.f : 17.f) * Look.SpeedScale, 400);
		auto* LayerB = MakeLayer(bFoam ? 0.03f : 0.012f, (bFoam ? 40.f : 30.f) * Look.SpeedScale, 700);

		// Quer über das Band: 1 in der Mitte, 0 am Rand
		auto* Coord = Cast<UMaterialExpressionTextureCoordinate>(Make(UMaterialExpressionTextureCoordinate::StaticClass(), -1200, 1000));
		auto* U = Cast<UMaterialExpressionComponentMask>(Make(UMaterialExpressionComponentMask::StaticClass(), -1000, 1000));
		U->R = true; U->G = false; U->B = false; U->A = false;
		Link(Coord, U, TEXT(""));
		auto* Doubled = Scale(U, 2.f, -820, 1000);
		auto* Centered = Cast<UMaterialExpressionSubtract>(Make(UMaterialExpressionSubtract::StaticClass(), -660, 1000));
		Centered->ConstB = 1.f;
		Link(Doubled, Centered, TEXT("A"));
		auto* Across = Cast<UMaterialExpressionAbs>(Make(UMaterialExpressionAbs::StaticClass(), -520, 1000));   // 0 Mitte, 1 Rand
		Link(Centered, Across, TEXT(""));

		auto* Mix = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -800, 550));
		Link(Scale(LayerA, 0.55f, -1000, 450), Mix, TEXT("A"));
		Link(Scale(LayerB, 0.45f, -1000, 700), Mix, TEXT("B"));

		if (bFoam)
		{
			// Schaum: Mitte sicher, Rand nur wo das Rauschen hoch ist; durchbrochene Spitze, die nach außen ausläuft
			auto* Inner = Cast<UMaterialExpressionSubtract>(Make(UMaterialExpressionSubtract::StaticClass(), -380, 1000));
			Inner->A.Expression = nullptr;
			Inner->ConstA = 1.f;
			Link(Across, Inner, TEXT("B"));
			auto* InnerBoost = Scale(Inner, 1.25f, -240, 1000);
			auto* Lace = Scale(Mix, 0.75f, -240, 700);
			auto* Sum = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -80, 850));
			Link(InnerBoost, Sum, TEXT("A"));
			Link(Lace, Sum, TEXT("B"));
			auto* Shifted = Cast<UMaterialExpressionSubtract>(Make(UMaterialExpressionSubtract::StaticClass(), 60, 850));
			Shifted->ConstB = 0.55f;
			Link(Sum, Shifted, TEXT("A"));
			Material->BlendMode = BLEND_Masked;
			Material->OpacityMaskClipValue = 0.3f;
			UMaterialEditingLibrary::ConnectMaterialProperty(Shifted, FString(), MP_OpacityMask);
			auto* Bright = Vec(Look.Foam.R, Look.Foam.G, Look.Foam.B, 60, 300);
			UMaterialEditingLibrary::ConnectMaterialProperty(Bright, FString(), MP_BaseColor);
			UMaterialEditingLibrary::ConnectMaterialProperty(Scale(Bright, 0.55f, 200, 300), FString(), MP_EmissiveColor);
			UMaterialEditingLibrary::RecompileMaterial(Material);
			return Material;
		}

		// Strömungsstreifen: nur die hellen Spitzen des Rauschens
		auto* Streak = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), -380, 600));
		auto* Cut = Cast<UMaterialExpressionSubtract>(Make(UMaterialExpressionSubtract::StaticClass(), -600, 600));
		Cut->ConstB = Look.StreakCut;
		Link(Mix, Cut, TEXT("A"));
		Link(Scale(Cut, 6.f, -500, 600), Streak, TEXT(""));
		// Wassertiefe: Rand flach und heller, Mitte tief und dunkel; das Rauschen bricht die Grenze auf
		auto* Depth = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), -300, 1000));
		auto* DepthSum = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -420, 900));
		Link(Scale(Across, 1.1f, -520, 930), DepthSum, TEXT("A"));
		Link(Scale(LayerA, 0.35f, -520, 840), DepthSum, TEXT("B"));
		Link(DepthSum, Depth, TEXT(""));
		auto* Deep = Vec(Look.Deep.R, Look.Deep.G, Look.Deep.B, -300, 1150);
		auto* Shallow = Vec(Look.Shallow.R, Look.Shallow.G, Look.Shallow.B, -300, 1250);
		auto* Body = Cast<UMaterialExpressionLinearInterpolate>(Make(UMaterialExpressionLinearInterpolate::StaticClass(), -100, 1100));
		Link(Deep, Body, TEXT("A"));
		Link(Shallow, Body, TEXT("B"));
		Link(Depth, Body, TEXT("Alpha"));
		auto* Light = Vec(Look.Light.R, Look.Light.G, Look.Light.B, -100, 1300);
		auto* Lit = Cast<UMaterialExpressionLinearInterpolate>(Make(UMaterialExpressionLinearInterpolate::StaticClass(), 100, 1100));
		Link(Body, Lit, TEXT("A"));
		Link(Light, Lit, TEXT("B"));
		Link(Scale(Streak, 0.5f, -100, 600), Lit, TEXT("Alpha"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Lit, FString(), MP_BaseColor);
		UMaterialEditingLibrary::ConnectMaterialProperty(Scale(Lit, 0.12f, 300, 1100), FString(), MP_EmissiveColor);
		auto* Gloss = Cast<UMaterialExpressionConstant>(Make(UMaterialExpressionConstant::StaticClass(), 300, 1300));
		Gloss->R = 0.3f;   // schwache Spiegelung: sonst zeichnen sich Wolken als weiße Flecken auf dem Wasser ab
		UMaterialEditingLibrary::ConnectMaterialProperty(Gloss, FString(), MP_Specular);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}


	/**
	 * Sumpfboden aus der Weltposition: Moos in zwei Tönen, dunkle Schlammflecken und glatte, dunkle Pfützen (Rauheit fällt dort ab).
	 * Die drei Rauschmuster laufen mit unterschiedlicher Größe und Verschiebung.
	 */
	inline UMaterial* MakeSwampGroundMaterial(const FString& Folder, const FString& Name, const FLinearColor& MossA, const FLinearColor& MossB,
		const FLinearColor& Mud, const FLinearColor& Puddle)
	{
		UMaterial* Material = MakeMaterial(Folder, Name, MossA, 0.9f, 0.f);
		if (!Material)
		{
			return nullptr;
		}
		auto Make = [Material](UClass* Class, int32 X, int32 Y) { return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y); };
		auto Link = [](UMaterialExpression* From, UMaterialExpression* To, const TCHAR* Input) { UMaterialEditingLibrary::ConnectMaterialExpressions(From, FString(), To, Input); };
		auto Vec = [&](const FLinearColor& C, int32 X, int32 Y)
		{
			auto* V = Cast<UMaterialExpressionConstant3Vector>(Make(UMaterialExpressionConstant3Vector::StaticClass(), X, Y));
			V->Constant = C;
			return V;
		};
		auto* World = Cast<UMaterialExpressionWorldPosition>(Make(UMaterialExpressionWorldPosition::StaticClass(), -1600, 0));
		auto Layer = [&](float Frequency, const FVector& Shift, int32 Y)
		{
			auto* Offset = Vec(FLinearColor(Shift.X, Shift.Y, Shift.Z), -1600, Y + 120);
			auto* Moved = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -1400, Y));
			Link(World, Moved, TEXT("A"));
			Link(Offset, Moved, TEXT("B"));
			auto* Noise = Cast<UMaterialExpressionNoise>(Make(UMaterialExpressionNoise::StaticClass(), -1200, Y));
			Noise->Scale = Frequency;
			Noise->Quality = 1;
			Noise->NoiseFunction = NOISEFUNCTION_GradientALU;
			Noise->Levels = 3;
			Noise->LevelScale = 2.f;
			Noise->OutputMin = 0.f;
			Noise->OutputMax = 1.f;
			Noise->bTurbulence = false;
			Noise->Position.Connect(0, Moved);
			return Noise;
		};
		auto Mask = [&](UMaterialExpression* Noise, float Threshold, float Sharpness, int32 Y)
		{
			auto* Cut = Cast<UMaterialExpressionSubtract>(Make(UMaterialExpressionSubtract::StaticClass(), -1000, Y));
			Cut->ConstB = Threshold;
			Link(Noise, Cut, TEXT("A"));
			auto* Hard = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -850, Y));
			Hard->ConstB = Sharpness;
			Link(Cut, Hard, TEXT("A"));
			auto* Clamp = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), -700, Y));
			Link(Hard, Clamp, TEXT(""));
			return Clamp;
		};
		auto Mix = [&](UMaterialExpression* A, UMaterialExpression* B, UMaterialExpression* Alpha, int32 X, int32 Y)
		{
			auto* L = Cast<UMaterialExpressionLinearInterpolate>(Make(UMaterialExpressionLinearInterpolate::StaticClass(), X, Y));
			Link(A, L, TEXT("A"));
			Link(B, L, TEXT("B"));
			Link(Alpha, L, TEXT("Alpha"));
			return L;
		};
		auto* MossNoise = Layer(0.0016f, FVector(0, 0, 0), 300);
		auto* MossGrain = Layer(0.014f, FVector(900, 400, 0), 600);
		auto* MossBlend = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -1000, 450));
		auto* CoarsePart = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -1150, 400));
		CoarsePart->ConstB = 0.7f;
		Link(MossNoise, CoarsePart, TEXT("A"));
		auto* GrainPart = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -1150, 600));
		GrainPart->ConstB = 0.3f;
		Link(MossGrain, GrainPart, TEXT("A"));
		Link(CoarsePart, MossBlend, TEXT("A"));
		Link(GrainPart, MossBlend, TEXT("B"));
		auto* MossAlpha = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), -850, 450));
		Link(MossBlend, MossAlpha, TEXT(""));
		auto* Moss = Mix(Vec(MossA, -700, 20), Vec(MossB, -700, 120), MossAlpha, -500, 80);

		auto* MudMask = Mask(Layer(0.0008f, FVector(7000, 2000, 0), 900), 0.52f, 5.f, 900);
		auto* PuddleMask = Mask(Layer(0.0011f, FVector(-3000, 6000, 0), 1200), 0.6f, 9.f, 1200);
		auto* WithMud = Mix(Moss, Vec(Mud, -700, 1000), MudMask, -300, 200);
		auto* Ground = Mix(WithMud, Vec(Puddle, -500, 1300), PuddleMask, -100, 300);
		UMaterialEditingLibrary::ConnectMaterialProperty(Ground, FString(), MP_BaseColor);
		// Pfützen glänzen, der Rest ist stumpf
		auto* Dry = Cast<UMaterialExpressionConstant>(Make(UMaterialExpressionConstant::StaticClass(), -300, 1400));
		Dry->R = 0.92f;
		auto* Wet = Cast<UMaterialExpressionConstant>(Make(UMaterialExpressionConstant::StaticClass(), -300, 1500));
		Wet->R = 0.28f;
		auto* Rough = Mix(Dry, Wet, PuddleMask, -100, 1400);
		UMaterialEditingLibrary::ConnectMaterialProperty(Rough, FString(), MP_Roughness);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}


	/**
	 * Metall mit Farbverlauf nach der Höhe im Objektraum: unterhalb von RimHeight (cm) geht die Farbe in RimColor über (Krone: rotgoldener
	 * Wulst unten), darüber gilt Color. Die Farbe bleibt "Color"-Parameter für das Einfärben.
	 */
	inline UMaterial* MakeHeightGradientMaterial(const FString& Folder, const FString& Name, const FLinearColor& Color, const FLinearColor& RimColor,
		float Roughness, float Metallic, float RimHeight)
	{
		UMaterial* Material = MakeMaterial(Folder, Name, Color, Roughness, Metallic, Color * 0.18f);
		if (!Material)
		{
			return nullptr;
		}
		auto Make = [Material](UClass* Class, int32 X, int32 Y) { return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y); };
		auto Link = [](UMaterialExpression* From, UMaterialExpression* To, const TCHAR* Input) { UMaterialEditingLibrary::ConnectMaterialExpressions(From, FString(), To, Input); };
		auto* World = Cast<UMaterialExpressionWorldPosition>(Make(UMaterialExpressionWorldPosition::StaticClass(), -1200, 300));
		auto* Local = Cast<UMaterialExpressionTransformPosition>(Make(UMaterialExpressionTransformPosition::StaticClass(), -1000, 300));
		Local->TransformSourceType = TRANSFORMPOSSOURCE_World;
		Local->TransformType = TRANSFORMPOSSOURCE_Local;
		Link(World, Local, TEXT(""));
		auto* Height = Cast<UMaterialExpressionComponentMask>(Make(UMaterialExpressionComponentMask::StaticClass(), -800, 300));
		Height->R = false; Height->G = false; Height->B = true; Height->A = false;
		Link(Local, Height, TEXT(""));
		auto* Down = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -620, 300));
		Down->ConstB = -1.f;
		Link(Height, Down, TEXT("A"));
		auto* Shift = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -440, 300));
		Shift->ConstB = RimHeight;
		Link(Down, Shift, TEXT("A"));
		auto* Sharp = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -260, 300));
		Sharp->ConstB = 1.2f;
		Link(Shift, Sharp, TEXT("A"));
		auto* Alpha = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), -100, 300));
		Link(Sharp, Alpha, TEXT(""));
		UMaterialExpressionVectorParameter* ColorParam = nullptr;
		for (UMaterialExpression* Expression : Material->GetExpressions())
		{
			if (auto* Param = Cast<UMaterialExpressionVectorParameter>(Expression); Param && Param->ParameterName == TEXT("Color"))
			{
				ColorParam = Param;
			}
		}
		auto* Rim = Cast<UMaterialExpressionConstant3Vector>(Make(UMaterialExpressionConstant3Vector::StaticClass(), -100, 480));
		Rim->Constant = RimColor;
		auto* Mix = Cast<UMaterialExpressionLinearInterpolate>(Make(UMaterialExpressionLinearInterpolate::StaticClass(), 100, 380));
		if (ColorParam)
		{
			Link(ColorParam, Mix, TEXT("A"));
		}
		Link(Rim, Mix, TEXT("B"));
		Link(Alpha, Mix, TEXT("Alpha"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Mix, FString(), MP_BaseColor);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}

	/**
	 * Leuchtendes, durchscheinendes Material ohne Beleuchtung (Leuchtspur, Einschlag-Effekte): Parameter "Color" (Farbe),
	 * "Opacity" (Deckkraft, zur Laufzeit gesetzt); Leuchten = Color mal Glow.
	 */
	inline UMaterial* MakeGlowMaterial(const FString& Folder, const FString& Name, const FLinearColor& Color, float Opacity, float Glow)
	{
		UPackage* Package = CreatePackage(*(Folder + Name));
		UMaterial* Material = FindObject<UMaterial>(Package, *Name);
		if (!Material)
		{
			Material = LoadObject<UMaterial>(nullptr, *(Folder + Name + TEXT(".") + Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
		}
		if (!Material)
		{
			UMaterialFactoryNew* Factory = NewObject<UMaterialFactoryNew>();
			Material = Cast<UMaterial>(Factory->FactoryCreateNew(UMaterial::StaticClass(), Package, *Name, RF_Public | RF_Standalone, nullptr, GWarn));
			FAssetRegistryModule::AssetCreated(Material);
		}
		UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material);
		Material->BlendMode = BLEND_Translucent;
		Material->SetShadingModel(MSM_Unlit);
		Material->TwoSided = true;

		auto* ColorParam = Cast<UMaterialExpressionVectorParameter>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionVectorParameter::StaticClass(), -600, 0));
		ColorParam->ParameterName = TEXT("Color");
		ColorParam->DefaultValue = Color;
		auto* GlowValue = Cast<UMaterialExpressionConstant>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionConstant::StaticClass(), -600, 200));
		GlowValue->R = Glow;
		auto* Product = Cast<UMaterialExpressionMultiply>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionMultiply::StaticClass(), -350, 80));
		UMaterialEditingLibrary::ConnectMaterialExpressions(ColorParam, FString(), Product, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(GlowValue, FString(), Product, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Product, FString(), MP_EmissiveColor);

		auto* OpacityParam = Cast<UMaterialExpressionScalarParameter>(
			UMaterialEditingLibrary::CreateMaterialExpression(Material, UMaterialExpressionScalarParameter::StaticClass(), -350, 300));
		OpacityParam->ParameterName = TEXT("Opacity");
		OpacityParam->DefaultValue = Opacity;
		UMaterialEditingLibrary::ConnectMaterialProperty(OpacityParam, FString(), MP_Opacity);

		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}

	/**
	 * Material mit waagerechten Ziegelreihen: Helligkeit schwankt mit der Weltmeter-Höhe (Dächer, Kegel). Freq = Reihen je
	 * Radiant der Höhe, etwa 0.3 ergibt Reihen alle 20 cm.
	 */
	inline UMaterial* MakeBandedMaterial(const FString& Folder, const FString& Name, const FLinearColor& Color, float Roughness, float Freq)
	{
		UMaterial* Material = MakeMaterial(Folder, Name, Color, Roughness, 0.f);
		if (!Material)
		{
			return nullptr;
		}
		auto Make = [Material](UClass* Class, int32 X, int32 Y) { return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y); };
		auto* Position = Cast<UMaterialExpressionWorldPosition>(Make(UMaterialExpressionWorldPosition::StaticClass(), -1200, 300));
		auto* Height = Cast<UMaterialExpressionComponentMask>(Make(UMaterialExpressionComponentMask::StaticClass(), -1000, 300));
		Height->R = false; Height->G = false; Height->B = true; Height->A = false;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Position, FString(), Height, TEXT(""));
		auto* Rows = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -820, 300));
		Rows->ConstB = Freq;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Height, FString(), Rows, TEXT("A"));
		auto* Wave = Cast<UMaterialExpressionSine>(Make(UMaterialExpressionSine::StaticClass(), -650, 300));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Rows, FString(), Wave, TEXT(""));
		auto* Sharp = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -500, 300));
		Sharp->ConstB = 1.6f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Wave, FString(), Sharp, TEXT("A"));
		auto* Clamp = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), -360, 300));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Sharp, FString(), Clamp, TEXT(""));
		auto* Depth = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -240, 300));
		Depth->ConstB = 0.28f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Clamp, FString(), Depth, TEXT("A"));
		auto* Base = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -100, 300));
		Base->ConstB = 0.72f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Depth, FString(), Base, TEXT("A"));
		auto* Tint = Cast<UMaterialExpressionConstant3Vector>(Make(UMaterialExpressionConstant3Vector::StaticClass(), -100, 450));
		Tint->Constant = Color;
		auto* Product = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), 60, 360));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Tint, FString(), Product, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Base, FString(), Product, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Product, FString(), MP_BaseColor);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}

	/**
	 * Schildkuppel des Feindes: durchscheinend, ohne Beleuchtung. Randleuchten (Fresnel), ein Raster aus Leuchtlinien in der
	 * Weltposition und langsames Pulsieren; der Parameter "Pulse" (0..1) lässt die Kuppel aufblitzen, wenn jemand anstößt.
	 */
	inline UMaterial* MakeShieldMaterial(const FString& Folder, const FString& Name, const FLinearColor& Color)
	{
		UMaterial* Material = MakeGlowMaterial(Folder, Name, Color, 0.3f, 1.f);
		if (!Material)
		{
			return nullptr;
		}
		UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material);
		Material->bDisableDepthTest = false;
		auto Make = [Material](UClass* Class, int32 X, int32 Y) { return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y); };
		auto Mul = [&](UMaterialExpression* A, float B, int32 X, int32 Y)
		{
			auto* Node = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), X, Y));
			Node->ConstB = B;
			UMaterialEditingLibrary::ConnectMaterialExpressions(A, FString(), Node, TEXT("A"));
			return Node;
		};
		auto AddConst = [&](UMaterialExpression* A, float B, int32 X, int32 Y)
		{
			auto* Node = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), X, Y));
			Node->ConstB = B;
			UMaterialEditingLibrary::ConnectMaterialExpressions(A, FString(), Node, TEXT("A"));
			return Node;
		};
		auto Sum = [&](UMaterialExpression* A, UMaterialExpression* B, int32 X, int32 Y)
		{
			auto* Node = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), X, Y));
			UMaterialEditingLibrary::ConnectMaterialExpressions(A, FString(), Node, TEXT("A"));
			UMaterialEditingLibrary::ConnectMaterialExpressions(B, FString(), Node, TEXT("B"));
			return Node;
		};
		auto Channel = [&](UMaterialExpression* From, bool R, bool G, bool B, int32 X, int32 Y)
		{
			auto* Node = Cast<UMaterialExpressionComponentMask>(Make(UMaterialExpressionComponentMask::StaticClass(), X, Y));
			Node->R = R; Node->G = G; Node->B = B; Node->A = false;
			UMaterialEditingLibrary::ConnectMaterialExpressions(From, FString(), Node, TEXT(""));
			return Node;
		};

		// Raster: Abstand zum Zellrand in allen drei Achsen, Linie wo er klein ist
		auto* Position = Cast<UMaterialExpressionWorldPosition>(Make(UMaterialExpressionWorldPosition::StaticClass(), -1600, 0));
		auto* Cells = Mul(Position, 1.f / 380.f, -1450, 0);
		auto* Fraction = Cast<UMaterialExpressionFrac>(Make(UMaterialExpressionFrac::StaticClass(), -1300, 0));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Cells, FString(), Fraction, TEXT(""));
		auto* Centered = Cast<UMaterialExpressionSubtract>(Make(UMaterialExpressionSubtract::StaticClass(), -1150, 0));
		Centered->ConstB = 0.5f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Fraction, FString(), Centered, TEXT("A"));
		auto* Distance = Cast<UMaterialExpressionAbs>(Make(UMaterialExpressionAbs::StaticClass(), -1000, 0));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Centered, FString(), Distance, TEXT(""));
		auto* Dx = Channel(Distance, true, false, false, -850, -80);
		auto* Dy = Channel(Distance, false, true, false, -850, 0);
		auto* Dz = Channel(Distance, false, false, true, -850, 80);
		auto* MaxXY = Cast<UMaterialExpressionMax>(Make(UMaterialExpressionMax::StaticClass(), -700, -40));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Dx, FString(), MaxXY, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Dy, FString(), MaxXY, TEXT("B"));
		auto* MaxXYZ = Cast<UMaterialExpressionMax>(Make(UMaterialExpressionMax::StaticClass(), -560, 0));
		UMaterialEditingLibrary::ConnectMaterialExpressions(MaxXY, FString(), MaxXYZ, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Dz, FString(), MaxXYZ, TEXT("B"));
		auto* Off = Cast<UMaterialExpressionSubtract>(Make(UMaterialExpressionSubtract::StaticClass(), -420, 0));
		Off->ConstB = 0.455f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(MaxXYZ, FString(), Off, TEXT("A"));
		auto* LineRaw = Mul(Off, 32.f, -280, 0);
		auto* Line = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), -140, 0));
		UMaterialEditingLibrary::ConnectMaterialExpressions(LineRaw, FString(), Line, TEXT(""));

		// Randleuchten
		auto* Edge = Cast<UMaterialExpressionFresnel>(Make(UMaterialExpressionFresnel::StaticClass(), -1000, 300));
		Edge->Exponent = 2.6f;
		Edge->BaseReflectFraction = 0.f;

		// Pulsieren und Aufblitzen
		auto* Time = Cast<UMaterialExpressionTime>(Make(UMaterialExpressionTime::StaticClass(), -1000, 520));
		auto* Slow = Mul(Time, 1.4f, -860, 520);
		auto* Sway = Cast<UMaterialExpressionSine>(Make(UMaterialExpressionSine::StaticClass(), -720, 520));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Slow, FString(), Sway, TEXT(""));
		auto* SwayScaled = Mul(Sway, 0.2f, -580, 520);
		auto* Breath = AddConst(SwayScaled, 0.8f, -440, 520);
		auto* Pulse = Cast<UMaterialExpressionScalarParameter>(Make(UMaterialExpressionScalarParameter::StaticClass(), -1000, 700));
		Pulse->ParameterName = TEXT("Pulse");
		Pulse->DefaultValue = 0.f;

		// Deckkraft
		auto* OpEdge = Mul(Edge, 0.7f, -300, 300);
		auto* OpLine = Mul(Line, 0.3f, -300, 380);
		auto* OpSum = Sum(OpEdge, OpLine, -160, 330);
		auto* OpBase = AddConst(OpSum, 0.04f, -20, 330);
		auto* OpBreath = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), 120, 380));
		UMaterialEditingLibrary::ConnectMaterialExpressions(OpBase, FString(), OpBreath, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Breath, FString(), OpBreath, TEXT("B"));
		auto* OpPulse = Mul(Pulse, 0.5f, -300, 700);
auto* OpAll = Sum(OpBreath, OpPulse, 260, 420);
		auto* Open = Cast<UMaterialExpressionScalarParameter>(Make(UMaterialExpressionScalarParameter::StaticClass(), 120, 900));
		Open->ParameterName = TEXT("Open");
		Open->DefaultValue = 0.f;
		auto* OpenScaled = Mul(Open, -0.88f, 260, 900);
		auto* Closed = AddConst(OpenScaled, 1.f, 400, 900);   // 1 geschlossen, 0,12 offen
		auto* OpFaded = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), 540, 440));
		UMaterialEditingLibrary::ConnectMaterialExpressions(OpAll, FString(), OpFaded, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Closed, FString(), OpFaded, TEXT("B"));
		auto* Opacity = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), 680, 440));
		UMaterialEditingLibrary::ConnectMaterialExpressions(OpFaded, FString(), Opacity, TEXT(""));
		UMaterialEditingLibrary::ConnectMaterialProperty(Opacity, FString(), MP_Opacity);

		// Leuchten
		auto* GlowEdge = Mul(Edge, 2.2f, -300, 560);
		auto* GlowLine = Mul(Line, 1.4f, -300, 640);
		auto* GlowSum = Sum(GlowEdge, GlowLine, -160, 600);
		auto* GlowBase = AddConst(GlowSum, 0.25f, -20, 600);
		auto* GlowPulse = Mul(Pulse, 2.f, -300, 780);
		auto* GlowAll = Sum(GlowBase, GlowPulse, 120, 640);
		auto* Tint = Cast<UMaterialExpressionConstant3Vector>(Make(UMaterialExpressionConstant3Vector::StaticClass(), 120, 760));
		Tint->Constant = Color;
		auto* Emissive = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), 280, 700));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Tint, FString(), Emissive, TEXT("A"));
		auto* GlowFaded = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), 200, 700));
		UMaterialEditingLibrary::ConnectMaterialExpressions(GlowAll, FString(), GlowFaded, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Closed, FString(), GlowFaded, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(GlowFaded, FString(), Emissive, TEXT("B"));
		UMaterialEditingLibrary::ConnectMaterialProperty(Emissive, FString(), MP_EmissiveColor);

		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}

	/**
	 * Regenvorhang: durchscheinende Streifen, die in der Weltposition nach unten laufen. Parameter "Intensity" (0..1) blendet ein.
	 * Gedacht für einen offenen Zylinder, der dem Spieler folgt.
	 */
	inline UMaterial* MakeRainMaterial(const FString& Folder, const FString& Name)
	{
		UMaterial* Material = MakeGlowMaterial(Folder, Name, FLinearColor(0.7f, 0.82f, 1.f), 0.3f, 1.f);
		if (!Material)
		{
			return nullptr;
		}
		UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material);
		auto Make = [Material](UClass* Class, int32 X, int32 Y) { return UMaterialEditingLibrary::CreateMaterialExpression(Material, Class, X, Y); };
		auto Mul = [&](UMaterialExpression* A, float B, int32 X, int32 Y)
		{
			auto* Node = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), X, Y));
			Node->ConstB = B;
			UMaterialEditingLibrary::ConnectMaterialExpressions(A, FString(), Node, TEXT("A"));
			return Node;
		};
		auto Channel = [&](UMaterialExpression* From, bool R, bool G, bool B, int32 X, int32 Y)
		{
			auto* Node = Cast<UMaterialExpressionComponentMask>(Make(UMaterialExpressionComponentMask::StaticClass(), X, Y));
			Node->R = R; Node->G = G; Node->B = B; Node->A = false;
			UMaterialEditingLibrary::ConnectMaterialExpressions(From, FString(), Node, TEXT(""));
			return Node;
		};
		auto Frac = [&](UMaterialExpression* A, int32 X, int32 Y)
		{
			auto* Node = Cast<UMaterialExpressionFrac>(Make(UMaterialExpressionFrac::StaticClass(), X, Y));
			UMaterialEditingLibrary::ConnectMaterialExpressions(A, FString(), Node, TEXT(""));
			return Node;
		};
		auto* Position = Cast<UMaterialExpressionWorldPosition>(Make(UMaterialExpressionWorldPosition::StaticClass(), -1800, 0));
		auto* Px = Channel(Position, true, false, false, -1650, -100);
		auto* Py = Channel(Position, false, true, false, -1650, 0);
		auto* Pz = Channel(Position, false, false, true, -1650, 100);
		// Senkrechte Linien: Spalte aus x und y, dünn
		auto* Across = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -1450, -50));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Mul(Px, 0.033f, -1550, -100), FString(), Across, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Mul(Py, 0.041f, -1550, 0), FString(), Across, TEXT("B"));
		auto* Column = Frac(Across, -1300, -50);
		auto* Centered = Cast<UMaterialExpressionSubtract>(Make(UMaterialExpressionSubtract::StaticClass(), -1150, -50));
		Centered->ConstB = 0.5f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(Column, FString(), Centered, TEXT("A"));
		auto* Line = Cast<UMaterialExpressionAbs>(Make(UMaterialExpressionAbs::StaticClass(), -1000, -50));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Centered, FString(), Line, TEXT(""));
		auto* LineScaled = Mul(Line, -14.f, -850, -50);
		auto* LineMask = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), -700, -50));
		auto* LineOne = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -780, -50));
		LineOne->ConstB = 1.f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(LineScaled, FString(), LineOne, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(LineOne, FString(), LineMask, TEXT(""));
		// Fallende Striche: Höhe plus Zeit, je Spalte versetzt
		auto* Time = Cast<UMaterialExpressionTime>(Make(UMaterialExpressionTime::StaticClass(), -1650, 300));
		auto* Fall = Mul(Time, 2.4f, -1500, 300);
		auto* Height = Mul(Pz, 0.0042f, -1500, 200);
		auto* Offset = Mul(Column, 7.3f, -1300, 380);
		auto* HeightPlusTime = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -1300, 250));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Height, FString(), HeightPlusTime, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Fall, FString(), HeightPlusTime, TEXT("B"));
		auto* Dashes = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -1120, 300));
		UMaterialEditingLibrary::ConnectMaterialExpressions(HeightPlusTime, FString(), Dashes, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Offset, FString(), Dashes, TEXT("B"));
		auto* DashFrac = Frac(Dashes, -960, 300);
		auto* DashScaled = Mul(DashFrac, -3.4f, -800, 300);
		auto* DashOne = Cast<UMaterialExpressionAdd>(Make(UMaterialExpressionAdd::StaticClass(), -650, 300));
		DashOne->ConstB = 1.f;
		UMaterialEditingLibrary::ConnectMaterialExpressions(DashScaled, FString(), DashOne, TEXT("A"));
		auto* DashMask = Cast<UMaterialExpressionSaturate>(Make(UMaterialExpressionSaturate::StaticClass(), -500, 300));
		UMaterialEditingLibrary::ConnectMaterialExpressions(DashOne, FString(), DashMask, TEXT(""));
		auto* Streaks = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -350, 150));
		UMaterialEditingLibrary::ConnectMaterialExpressions(LineMask, FString(), Streaks, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(DashMask, FString(), Streaks, TEXT("B"));
		auto* Intensity = Cast<UMaterialExpressionScalarParameter>(Make(UMaterialExpressionScalarParameter::StaticClass(), -350, 420));
		Intensity->ParameterName = TEXT("Intensity");
		Intensity->DefaultValue = 1.f;
		auto* Faded = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), -180, 250));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Streaks, FString(), Faded, TEXT("A"));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Intensity, FString(), Faded, TEXT("B"));
		auto* Opacity = Mul(Faded, 0.55f, -40, 250);
		UMaterialEditingLibrary::ConnectMaterialProperty(Opacity, FString(), MP_Opacity);
		auto* Tint = Cast<UMaterialExpressionConstant3Vector>(Make(UMaterialExpressionConstant3Vector::StaticClass(), -40, 400));
		Tint->Constant = FLinearColor(0.75f, 0.86f, 1.f);
		auto* Emissive = Cast<UMaterialExpressionMultiply>(Make(UMaterialExpressionMultiply::StaticClass(), 120, 420));
		UMaterialEditingLibrary::ConnectMaterialExpressions(Tint, FString(), Emissive, TEXT("A"));
		Emissive->ConstB = 1.1f;
		UMaterialEditingLibrary::ConnectMaterialProperty(Emissive, FString(), MP_EmissiveColor);
		UMaterialEditingLibrary::RecompileMaterial(Material);
		return Material;
	}

	inline UStaticMesh* CreateStaticMesh(const FString& Folder, const FString& Name, UDynamicMesh* Mesh,
		const TArray<UMaterialInterface*>& Materials, bool bRecomputeNormals = true)
	{
		UPackage* Package = CreatePackage(*(Folder + Name));
		UStaticMesh* StaticMesh = FindObject<UStaticMesh>(Package, *Name);
		if (!StaticMesh)
		{
			StaticMesh = LoadObject<UStaticMesh>(nullptr, *(Folder + Name + TEXT(".") + Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
		}
		if (!StaticMesh)
		{
			StaticMesh = NewObject<UStaticMesh>(Package, *Name, RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(StaticMesh);
		}

		FGeometryScriptCopyMeshToAssetOptions Options;
		Options.bEnableRecomputeNormals = bRecomputeNormals;
		Options.bEnableRecomputeTangents = true;
		Options.bReplaceMaterials = true;
		Options.NewMaterials = Materials;
		FGeometryScriptMeshWriteLOD LOD;
		EGeometryScriptOutcomePins Outcome = EGeometryScriptOutcomePins::Failure;
		UGeometryScriptLibrary_StaticMeshFunctions::CopyMeshToStaticMesh(Mesh, StaticMesh, Options, LOD, Outcome);
		if (Outcome != EGeometryScriptOutcomePins::Success)
		{
			UE_LOG(LogLAAsset, Error, TEXT("%s: Mesh konnte nicht geschrieben werden"), *Name);
			return nullptr;
		}
		// Nanite: sonst melden die virtuellen Schattenkarten bei vielen großen Nicht-Nanite-Meshes einen Job-Warteschlangen-Überlauf
		StaticMesh->NaniteSettings.bEnabled = true;
		StaticMesh->PostEditChange();
		return StaticMesh;
	}

	/** Nanite abschalten (nötig für durchscheinende Materialien). */
	inline void DisableNanite(UStaticMesh* Mesh)
	{
		if (Mesh)
		{
			Mesh->NaniteSettings.bEnabled = false;
			Mesh->PostEditChange();
		}
	}

	/** Die Dreiecke selbst dienen als Kollision (begehbar und blockierend), nÃ¶tig fÃ¼r Bauwerke, BÃ¤ume und Felsen. */
	inline void UseComplexCollision(UStaticMesh* Mesh)
	{
		if (UBodySetup* Body = Mesh->GetBodySetup())
		{
			Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
			Mesh->Build();
		}
	}

	inline FGeometryScriptPrimitiveOptions WithMaterial(int32 MaterialID)
	{
		FGeometryScriptPrimitiveOptions Options;
		Options.MaterialID = MaterialID;
		return Options;
	}

	/** Ellipsoid aus einer Kugel mit verschiedenen Radien je Achse und optionaler Drehung. */
	inline void AppendEllipsoid(UDynamicMesh* Mesh, int32 MaterialID, const FVector& Center, const FVector& Radii,
		const FQuat& Rotation = FQuat::Identity, int32 Steps = 5)
	{
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendSphereBox(Mesh, WithMaterial(MaterialID),
			FTransform(Rotation, Center, Radii), 1.f, Steps, Steps, Steps);
	}

	/** Zylinder von A nach B. */
	inline void AppendTube(UDynamicMesh* Mesh, int32 MaterialID, const FVector& A, const FVector& B, float Radius, int32 Sides = 8)
	{
		const FVector Direction = B - A;
		UGeometryScriptLibrary_MeshPrimitiveFunctions::AppendCylinder(Mesh, WithMaterial(MaterialID),
			FTransform(FRotationMatrix::MakeFromZ(Direction).ToQuat(), (A + B) * 0.5f), Radius, Direction.Size(), Sides, 0, true,
			EGeometryScriptPrimitiveOriginMode::Center);
	}
}

