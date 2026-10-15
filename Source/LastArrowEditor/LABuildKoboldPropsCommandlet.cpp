#include "LABuildKoboldPropsCommandlet.h"
#include "LAAssetUtils.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "GeometryScript/MeshAssetFunctions.h"
#include "GeometryScript/MeshPrimitiveFunctions.h"
#include "UDynamicMesh.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"

namespace
{
	const FString PropFolder = TEXT("/Game/LastArrow/Art/Props/");

	// Materialplätze aller Teile: 0 Holz, 1 Stahl, 2 Gold, 3 Stoff, 4 Leder, 5 Leuchten, 6 Knochen
	enum EMat { Wood = 0, Steel = 1, Gold = 2, Cloth = 3, Leather = 4, Glow = 5, Bone = 6, CrownGold = 7, CrownRim = 8, Cardboard = 9, Tape = 10, Marker = 11 };

	using Prim = UGeometryScriptLibrary_MeshPrimitiveFunctions;

	void Ell(UDynamicMesh* M, EMat Mat, const FVector& C, const FVector& R, const FRotator& Rot = FRotator::ZeroRotator, int32 Steps = 6)
	{
		LAAsset::AppendEllipsoid(M, Mat, C, R, Rot.Quaternion(), Steps);
	}

	void Tube(UDynamicMesh* M, EMat Mat, const FVector& A, const FVector& B, float R, int32 Sides = 8)
	{
		LAAsset::AppendTube(M, Mat, A, B, R, Sides);
	}

	/** Kegelstumpf von A nach B (Radius an A und an B). */
	void Frustum(UDynamicMesh* M, EMat Mat, const FVector& A, const FVector& B, float RA, float RB, int32 Sides = 8)
	{
		const FVector D = B - A;
		Prim::AppendCone(M, LAAsset::WithMaterial(Mat), FTransform(FRotationMatrix::MakeFromZ(D).ToQuat(), A), RA, RB, D.Size(), Sides, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
	}

	void Box(UDynamicMesh* M, EMat Mat, const FVector& C, const FVector& Size, const FRotator& Rot = FRotator::ZeroRotator)
	{
		Prim::AppendBox(M, LAAsset::WithMaterial(Mat), FTransform(Rot.Quaternion(), C), Size.X, Size.Y, Size.Z, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Center);
	}

	/** Ring (Reifen, Rand, Band) um die Achse Normal aus Röhrenstücken. */
	void Ring(UDynamicMesh* M, EMat Mat, const FVector& C, const FVector& Normal, float Radius, float TubeR, int32 Segments = 24)
	{
		const FQuat Q = FRotationMatrix::MakeFromZ(Normal).ToQuat();
		for (int32 i = 0; i < Segments; ++i)
		{
			const float A0 = UE_TWO_PI * float(i) / Segments;
			const float A1 = UE_TWO_PI * float(i + 1) / Segments;
			Tube(M, Mat, C + Q.RotateVector(FVector(Radius * FMath::Cos(A0), Radius * FMath::Sin(A0), 0.f)), C + Q.RotateVector(FVector(Radius * FMath::Cos(A1), Radius * FMath::Sin(A1), 0.f)), TubeR, 5);
		}
	}

	// ----------------------------------------------------------------------------------------------- Waffen (Griff im Ursprung, zeigen nach +X)

	void BuildClub(UDynamicMesh* M)
	{
		Frustum(M, Wood, FVector(-10.f, 0.f, 0.f), FVector(46.f, 0.f, 0.f), 1.8f, 3.2f, 10);
		Tube(M, Leather, FVector(-8.f, 0.f, 0.f), FVector(8.f, 0.f, 0.f), 2.3f, 10);
		Ring(M, Leather, FVector(-9.f, 0.f, 0.f), FVector::XAxisVector, 2.3f, 0.8f, 10);
		Ell(M, Wood, FVector(53.f, 0.f, 0.f), FVector(11.f, 8.f, 8.f), FRotator::ZeroRotator, 8);
		for (int32 i = 0; i < 6; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 6.f;
			Ell(M, Steel, FVector(50.f + 5.f * (i % 2), 7.2f * FMath::Cos(A), 7.2f * FMath::Sin(A)), FVector(2.2f), FRotator::ZeroRotator, 4);
		}
		Ell(M, Steel, FVector(63.f, 0.f, 0.f), FVector(2.4f), FRotator::ZeroRotator, 4);
		for (int32 i = 0; i < 4; ++i)
		{
			Ring(M, Leather, FVector(-6.f + 4.f * i, 0.f, 0.f), FVector::XAxisVector, 2.5f, 0.55f, 10);   // Griffwicklung
		}
		for (int32 i = 0; i < 5; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 5.f + 0.3f;
			Box(M, Leather, FVector(52.f + 3.f * (i % 2), 9.f * FMath::Cos(A), 9.f * FMath::Sin(A)), FVector(1.2f, 1.6f, 1.6f), FRotator(0.f, 0.f, FMath::RadiansToDegrees(A)));   // Kerben im Holz
		}
		Ring(M, Steel, FVector(46.f, 0.f, 0.f), FVector::XAxisVector, 4.6f, 0.8f, 12);               // Eisenband unter dem Kopf
	}

	void BuildAxe(UDynamicMesh* M)
	{
		Frustum(M, Wood, FVector(-10.f, 0.f, 0.f), FVector(64.f, 0.f, 0.f), 1.8f, 2.2f, 10);
		Tube(M, Leather, FVector(-8.f, 0.f, 0.f), FVector(10.f, 0.f, 0.f), 2.3f, 10);
		Tube(M, Steel, FVector(54.f, 0.f, 0.f), FVector(64.f, 0.f, 0.f), 3.4f, 10);
		Ell(M, Steel, FVector(60.f, 0.f, 9.f), FVector(6.f, 2.6f, 14.f), FRotator::ZeroRotator, 8);   // Klinge
		Box(M, Steel, FVector(57.f, 0.f, 3.f), FVector(6.f, 3.f, 8.f));
		Frustum(M, Steel, FVector(60.f, 0.f, -4.f), FVector(60.f, 0.f, -15.f), 3.f, 0.4f, 6);            // Bart nach unten
		Ell(M, Gold, FVector(66.f, 0.f, 0.f), FVector(2.4f), FRotator::ZeroRotator, 4);
		for (int32 i = 0; i < 5; ++i)
		{
			Ring(M, Leather, FVector(-8.f + 3.4f * i, 0.f, 0.f), FVector::XAxisVector, 2.35f, 0.55f, 10);   // Griffwicklung
		}
		Ell(M, Steel, FVector(-11.f, 0.f, 0.f), FVector(1.6f, 2.4f, 2.4f), FRotator::ZeroRotator, 4);     // Stielkappe
		for (int32 i = 0; i < 4; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 4.f;
			Ell(M, Gold, FVector(57.f, 3.7f * FMath::Cos(A), 3.7f * FMath::Sin(A)), FVector(0.9f), FRotator::ZeroRotator, 3);   // Nieten an der Tülle
		}
		for (int32 i = 0; i < 3; ++i)
		{
			Box(M, Wood, FVector(65.5f, 0.f, 2.f + 6.f * i), FVector(2.4f, 3.4f, 2.2f), FRotator(0.f, 0.f, 20.f));   // Scharten in der Schneide
		}
		Ring(M, Steel, FVector(48.f, 0.f, 0.f), FVector::XAxisVector, 2.5f, 0.7f, 8);                    // Eisenring am Schaft
	}

	void BuildSpear(UDynamicMesh* M)
	{
		Frustum(M, Wood, FVector(-30.f, 0.f, 0.f), FVector(100.f, 0.f, 0.f), 1.7f, 1.4f, 8);
		Tube(M, Leather, FVector(-8.f, 0.f, 0.f), FVector(8.f, 0.f, 0.f), 2.2f, 8);
		Tube(M, Steel, FVector(96.f, 0.f, 0.f), FVector(104.f, 0.f, 0.f), 2.6f, 8);
		Ell(M, Steel, FVector(116.f, 0.f, 0.f), FVector(17.f, 1.6f, 4.8f), FRotator::ZeroRotator, 8);
		Ring(M, Cloth, FVector(98.f, 0.f, 0.f), FVector::XAxisVector, 2.8f, 1.2f, 8);
		for (int32 i = 0; i < 5; ++i)
		{
			Ring(M, Leather, FVector(-8.f + 3.6f * i, 0.f, 0.f), FVector::XAxisVector, 2.25f, 0.55f, 8);   // Griffwicklung
		}
		for (int32 i = 0; i < 4; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 4.f + 0.4f;
			Tube(M, Cloth, FVector(98.f, 2.8f * FMath::Cos(A), 2.8f * FMath::Sin(A)), FVector(92.f, 3.4f * FMath::Cos(A), 3.4f * FMath::Sin(A) - 6.f), 0.5f, 4);   // Quaste
		}
		Ell(M, Steel, FVector(116.f, 0.f, 0.f), FVector(15.f, 2.3f, 1.2f), FRotator::ZeroRotator, 6);   // Mittelgrat der Klinge
		for (const float Side : { -1.f, 1.f })
		{
			Frustum(M, Steel, FVector(104.f, 0.f, 3.f * Side), FVector(100.f, 0.f, 8.f * Side), 1.3f, 0.3f, 5);   // Widerhaken
		}
		Ring(M, Steel, FVector(106.f, 0.f, 0.f), FVector::XAxisVector, 2.4f, 0.6f, 8);
		Ring(M, Wood, FVector(60.f, 0.f, 0.f), FVector::XAxisVector, 1.6f, 0.5f, 8);                      // Kerbe im Schaft
	}

	// ----------------------------------------------------------------------------------------------- Schild, Bogen, Stab

	void BuildShield(UDynamicMesh* M)
	{
		const FQuat ToX = FRotationMatrix::MakeFromZ(FVector::XAxisVector).ToQuat();
		Prim::AppendCylinder(M, LAAsset::WithMaterial(Wood), FTransform(ToX, FVector(0.f, 0.f, 0.f)), 25.f, 4.f, 28, 0, true, EGeometryScriptPrimitiveOriginMode::Center);
		Ring(M, Steel, FVector(2.2f, 0.f, 0.f), FVector::XAxisVector, 25.f, 1.3f, 28);
		Ring(M, Steel, FVector(2.2f, 0.f, 0.f), FVector::XAxisVector, 17.f, 0.7f, 20);
		Box(M, Leather, FVector(2.6f, 0.f, 0.f), FVector(1.2f, 4.f, 46.f));
		Box(M, Leather, FVector(2.6f, 0.f, 0.f), FVector(1.2f, 46.f, 4.f));
		Ell(M, Steel, FVector(4.f, 0.f, 0.f), FVector(4.5f, 8.f, 8.f), FRotator::ZeroRotator, 6);
		for (int32 i = 0; i < 8; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 8.f;
			Ell(M, Gold, FVector(3.2f, 21.f * FMath::Cos(A), 21.f * FMath::Sin(A)), FVector(1.1f), FRotator::ZeroRotator, 3);
		}
		Tube(M, Leather, FVector(-4.f, 0.f, -9.f), FVector(-4.f, 0.f, 9.f), 1.4f, 6);   // Haltegriff auf der Rückseite
		for (const float Seam : { -16.f, -8.f, 8.f, 16.f })
		{
			Box(M, Leather, FVector(2.35f, Seam, 0.f), FVector(0.5f, 0.7f, 44.f * FMath::Sqrt(1.f - FMath::Square(Seam / 25.f)) ));   // Plankenfugen
		}
		for (int32 i = 0; i < 12; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 12.f + 0.13f;
			Box(M, Leather, FVector(2.4f, 24.2f * FMath::Cos(A), 24.2f * FMath::Sin(A)), FVector(1.1f, 2.4f, 1.6f), FRotator(0.f, 0.f, FMath::RadiansToDegrees(A)));   // Kerben im Rand
		}
		Frustum(M, Steel, FVector(8.f, 0.f, 0.f), FVector(15.f, 0.f, 0.f), 2.2f, 0.4f, 8);                 // Dorn auf dem Buckel
		for (int32 i = 0; i < 6; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 6.f;
			Ell(M, Gold, FVector(7.2f, 6.2f * FMath::Cos(A), 6.2f * FMath::Sin(A)), FVector(0.9f), FRotator::ZeroRotator, 3);   // Nieten am Buckel
		}
	}

	void BuildBow(UDynamicMesh* M)
	{
		// Wurfarme zeigen nach hinten zum Schützen (-X), die Sehne spannt zwischen den Spitzen; Griff im Ursprung
		const float R = 40.f;
		const float Max = FMath::DegreesToRadians(62.f);
		FVector Prev = FVector::ZeroVector;
		FVector Tip0 = FVector::ZeroVector;
		FVector Tip1 = FVector::ZeroVector;
		constexpr int32 N = 14;
		for (int32 i = -N; i <= N; ++i)
		{
			const float T = Max * float(i) / N;
			const FVector P(R * (FMath::Cos(T) - 1.f), 0.f, R * FMath::Sin(T));
			if (i > -N)
			{
				const float W = 1.f - FMath::Abs(float(i)) / (N + 4.f);
				Tube(M, Wood, Prev, P, 0.8f + 1.1f * W, 7);
			}
			else { Tip0 = P; }
			Prev = P;
			if (i == N) { Tip1 = P; }
		}
		Tube(M, Leather, FVector(0.f, 0.f, -7.f), FVector(0.f, 0.f, 7.f), 2.2f, 8);
		Tube(M, Leather, Tip0, Tip1, 0.28f, 4);
		Ell(M, Bone, Tip0, FVector(1.6f), FRotator::ZeroRotator, 3);
		Ell(M, Bone, Tip1, FVector(1.6f), FRotator::ZeroRotator, 3);
		for (int32 i = 0; i < 5; ++i)
		{
			Ring(M, Leather, FVector(0.f, 0.f, -5.f + 2.5f * i), FVector::ZAxisVector, 2.4f, 0.5f, 8);   // Griffwicklung
		}
		for (const int32 Index : { -10, -6, 6, 10 })
		{
			const float T = Max * float(Index) / N;
			const FVector P(R * (FMath::Cos(T) - 1.f), 0.f, R * FMath::Sin(T));
			Ring(M, Leather, P, FVector(-FMath::Sin(T), 0.f, FMath::Cos(T)), 1.5f + 0.6f * (1.f - FMath::Abs(float(Index)) / (N + 4.f)), 0.45f, 8);   // Wicklungen an den Wurfarmen
		}
		Ring(M, Gold, Tip0, FVector(FMath::Sin(-Max), 0.f, FMath::Cos(-Max)), 1.9f, 0.55f, 8);          // Goldkappen an den Spitzen
		Ring(M, Gold, Tip1, FVector(-FMath::Sin(Max), 0.f, FMath::Cos(Max)), 1.9f, 0.55f, 8);
		Box(M, Leather, FVector(0.5f, 0.f, 0.f), FVector(1.f, 3.f, 3.f));                                  // Pfeilauflage
	}

	void BuildStaff(UDynamicMesh* M)
	{
		Frustum(M, Wood, FVector(0.f, 0.f, -28.f), FVector(0.f, 0.f, 104.f), 2.1f, 1.5f, 8);
		Tube(M, Leather, FVector(0.f, 0.f, -6.f), FVector(0.f, 0.f, 8.f), 2.5f, 8);
		Ring(M, Leather, FVector(0.f, 0.f, 40.f), FVector::ZAxisVector, 2.0f, 0.8f, 8);
		Ring(M, Gold, FVector(0.f, 0.f, 100.f), FVector::ZAxisVector, 3.6f, 0.9f, 10);
		// Krone aus vier gebogenen Zinken um die leuchtende Kugel
		for (int32 i = 0; i < 4; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 4.f;
			const FVector D(FMath::Cos(A), FMath::Sin(A), 0.f);
			Tube(M, Wood, FVector(0.f, 0.f, 102.f) + D * 2.f, FVector(0.f, 0.f, 108.f) + D * 8.f, 1.0f, 5);
			Tube(M, Wood, FVector(0.f, 0.f, 108.f) + D * 8.f, FVector(0.f, 0.f, 118.f) + D * 6.5f, 0.8f, 5);
		}
		Ell(M, Glow, FVector(0.f, 0.f, 112.f), FVector(5.6f), FRotator::ZeroRotator, 8);
		for (int32 i = 0; i < 5; ++i)
		{
			Ring(M, Leather, FVector(0.f, 0.f, -4.f + 3.2f * i), FVector::ZAxisVector, 2.55f, 0.55f, 8);     // Griffwicklung
		}
		for (const float Z : { 52.f, 64.f })
		{
			Ring(M, Gold, FVector(0.f, 0.f, Z), FVector::ZAxisVector, 2.2f, 0.5f, 8);
		}
		for (int32 i = 0; i < 4; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 4.f + 0.5f;
			Ell(M, Glow, FVector(2.0f * FMath::Cos(A), 2.0f * FMath::Sin(A), 76.f + 7.f * i), FVector(0.7f, 0.7f, 1.4f), FRotator::ZeroRotator, 3);   // Runen im Holz
		}
		Tube(M, Leather, FVector(0.f, 2.2f, 96.f), FVector(0.f, 4.f, 84.f), 0.4f, 4);                      // Anhänger
		Ell(M, Bone, FVector(0.f, 4.f, 82.f), FVector(1.5f, 1.2f, 2.2f), FRotator::ZeroRotator, 4);
		Ell(M, Bone, FVector(0.f, 4.f, -29.f), FVector(1.6f, 1.6f, 1.6f), FRotator::ZeroRotator, 4);       // Fußkappe
	}

	// ----------------------------------------------------------------------------------------------- Rucksack-Teile (Ursprung am Rücken)

	void BuildSack(UDynamicMesh* M)
	{
		Ell(M, Leather, FVector(0.f, 0.f, 0.f), FVector(14.f, 13.f, 18.f), FRotator::ZeroRotator, 8);
		Ell(M, Leather, FVector(-2.f, 6.f, -7.f), FVector(10.f, 9.f, 11.f), FRotator::ZeroRotator, 6);
		Frustum(M, Cloth, FVector(0.f, 0.f, 14.f), FVector(0.f, 0.f, 24.f), 8.f, 3.2f, 10);
		Ring(M, Wood, FVector(0.f, 0.f, 15.f), FVector::ZAxisVector, 7.2f, 0.9f, 12);
		for (int32 i = 0; i < 4; ++i)
		{
			Ell(M, Gold, FVector(3.f + 2.f * i, -4.f + 3.f * i, 26.f + 1.5f * (i % 2)), FVector(2.4f, 2.4f, 0.8f), FRotator(0.f, 0.f, 20.f * i), 4);
		}
		Box(M, Cloth, FVector(11.f, -5.f, -2.f), FVector(1.2f, 8.f, 8.f));
		Tube(M, Leather, FVector(10.f, 0.f, 12.f), FVector(8.f, 15.f, 24.f), 1.2f, 6);   // Träger über die Schulter
		Tube(M, Leather, FVector(10.f, 0.f, 12.f), FVector(8.f, -15.f, 24.f), 1.2f, 6);
	}

	void BuildBarrel(UDynamicMesh* M)
	{
		Prim::AppendCylinder(M, LAAsset::WithMaterial(Wood), FTransform(FVector::ZeroVector), 13.f, 32.f, 16, 0, true, EGeometryScriptPrimitiveOriginMode::Center);
		Ell(M, Wood, FVector::ZeroVector, FVector(14.2f, 14.2f, 11.f), FRotator::ZeroRotator, 6);   // Bauch
		for (const float Z : { -11.f, 0.f, 11.f })
		{
			Ring(M, Steel, FVector(0.f, 0.f, Z), FVector::ZAxisVector, 13.6f + (Z == 0.f ? 1.f : 0.f), 1.0f, 18);
		}
		Prim::AppendCylinder(M, LAAsset::WithMaterial(Wood), FTransform(FVector(0.f, 0.f, 16.f)), 11.5f, 1.2f, 16, 0, true, EGeometryScriptPrimitiveOriginMode::Center);
		for (int32 i = 0; i < 4; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 4.f;
			Ell(M, Steel, FVector(10.f * FMath::Cos(A), 10.f * FMath::Sin(A), 16.8f), FVector(1.1f), FRotator::ZeroRotator, 3);
		}
		Tube(M, Leather, FVector(0.f, 0.f, 16.f), FVector(3.f, 0.f, 25.f), 0.7f, 5);
		Ell(M, Glow, FVector(3.4f, 0.f, 28.f), FVector(3.2f, 3.2f, 5.2f), FRotator::ZeroRotator, 6);
		Box(M, Leather, FVector(13.f, 0.f, 0.f), FVector(1.2f, 5.f, 30.f));   // Gurtband zur Brust
	}

	// ----------------------------------------------------------------------------------------------- Kopf und Schultern

	void BuildHelmet(UDynamicMesh* M)
	{
		// Ursprung: Scheitelpunkt des Kopfes
		Ell(M, Steel, FVector(0.f, 0.f, 0.f), FVector(19.f, 19.f, 13.f), FRotator::ZeroRotator, 8);
		Ring(M, Steel, FVector(0.f, 0.f, -8.f), FVector::ZAxisVector, 19.f, 1.5f, 24);
		Ring(M, Gold, FVector(0.f, 0.f, -4.f), FVector::ZAxisVector, 18.8f, 0.8f, 24);
		Box(M, Steel, FVector(18.5f, 0.f, -9.f), FVector(2.f, 3.f, 14.f));   // Nasenschutz
		Ell(M, Steel, FVector(0.f, 0.f, 12.f), FVector(2.6f, 2.6f, 4.f), FRotator::ZeroRotator, 4);
		// Nieten rund um den unteren Rand
		for (int32 i = 0; i < 18; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 18.f;
			Ell(M, Gold, FVector(19.6f * FMath::Cos(A), 19.6f * FMath::Sin(A), -8.f), FVector(1.1f), FRotator::ZeroRotator, 3);
		}
		// Mittelgrat von der Stirn über den Scheitel zum Nacken
		for (int32 i = 0; i < 10; ++i)
		{
			const float T0 = -1.4f + 2.8f * float(i) / 10.f;
			const float T1 = -1.4f + 2.8f * float(i + 1) / 10.f;
			auto Point = [](float T) { return FVector(19.3f * FMath::Sin(T), 0.f, 13.4f * FMath::Cos(T) - 0.4f); };
			Tube(M, Steel, Point(T0), Point(T1), 1.3f, 5);
		}
		// Nackenschutz: gebogene Plättchen, die hinten vom Rand herabhängen
		for (int32 i = 0; i < 7; ++i)
		{
			const float A = UE_PI + (float(i) - 3.f) * 0.2f;
			Box(M, Steel, FVector(19.f * FMath::Cos(A), 19.f * FMath::Sin(A), -14.f), FVector(1.4f, 7.f, 10.f), FRotator(0.f, FMath::RadiansToDegrees(A), 0.f));
		}
		for (const float Side : { -1.f, 1.f })
		{
			const FVector P0(0.f, Side * 17.f, -3.f), P1(0.f, Side * 27.f, 3.f), P2(0.f, Side * 32.f, 13.f), P3(0.f, Side * 30.f, 25.f);
			Frustum(M, Bone, P0, P1, 3.6f, 2.8f, 8);
			Frustum(M, Bone, P1, P2, 2.8f, 1.9f, 8);
			Frustum(M, Bone, P2, P3, 1.9f, 0.4f, 8);
		}
	}

	/** Ring aus einem Zylinder, dessen Wand nach Winkel und Höhe verformt wird: R(Winkel, v), Höhe(Winkel). Zylinder ohne Deckel, Ursprung unten. */
	template <typename TRadius, typename THeight>
	void Lathe(UDynamicMesh* M, EMat Mat, int32 RadialSteps, int32 HeightSteps, TRadius Radius, THeight Height)
	{
		Prim::AppendCylinder(M, LAAsset::WithMaterial(Mat), FTransform::Identity, 1.f, 1.f, RadialSteps, HeightSteps, false, EGeometryScriptPrimitiveOriginMode::Base);
		M->EditMesh([&](UE::Geometry::FDynamicMesh3& Dynamic)
		{
			for (const int32 VertexId : Dynamic.VertexIndicesItr())
			{
				const FVector3d P = Dynamic.GetVertex(VertexId);
				const double Theta = FMath::Atan2(P.Y, P.X);
				const double V = FMath::Clamp(P.Z, 0.0, 1.0);
				const double R = Radius(Theta, V);
				Dynamic.SetVertex(VertexId, FVector3d(R * FMath::Cos(Theta), R * FMath::Sin(Theta), V * Height(Theta)));
			}
		});
	}

	/**
	 * Goldkrone nach dem Vorbild eines glänzenden Trickfilm-Kronen-Symbols: ein weich nach außen schwingendes, geschlossenes Blech mit
	 * fünf Zacken (die mittlere höher, nach vorn), jede Zacke mit Perle, unten ein dicker, rotgoldener Wulst. Ursprung: Mitte des Reifs, Unterkante.
	 * Vorn ist +X.
	 */
	void BuildCrown(UDynamicMesh* M)
	{
		constexpr float Points = 5.f;
		auto PeakHeight = [](double Theta)
		{
			// Zacke 0 vorn (Theta 0), die vier anderen gleichmäßig verteilt; weiche Spitzen, flache Täler
			const double Wave = 0.5 + 0.5 * FMath::Cos(Theta * Points);
			const double Boost = 1.0 + 0.45 * FMath::Max(0.0, FMath::Cos(Theta)) * FMath::Max(0.0, FMath::Cos(Theta));
			return 8.0 + 8.5 * FMath::Pow(Wave, 1.15) * Boost;
		};
		Lathe(M, CrownGold, 60, 14,
			[](double, double V) { return 15.5 + 6.5 * FMath::Pow(V, 1.1); },
			PeakHeight);
		// Wulst: Rand unten, leicht nach außen gewölbt (dickes Rohr, rotgolden)
		Ring(M, CrownRim, FVector(0.f, 0.f, 1.4f), FVector::ZAxisVector, 15.9f, 2.3f, 40);
		Ring(M, CrownRim, FVector(0.f, 0.f, 4.6f), FVector::ZAxisVector, 17.0f, 1.2f, 40);
		// Perlen auf den Spitzen
		for (int32 i = 0; i < int32(Points); ++i)
		{
			const double Theta = UE_TWO_PI * double(i) / Points;
			const double R = 15.5 + 6.5;
			const double Height = PeakHeight(Theta);
			Ell(M, CrownGold, FVector(R * FMath::Cos(Theta), R * FMath::Sin(Theta), Height + 1.0f), FVector(i == 0 ? 3.9f : 3.3f), FRotator::ZeroRotator, 10);
		}
		// Edelstein vorn
		Ell(M, CrownRim, FVector(20.4f, 0.f, 8.5f), FVector(1.6f, 2.8f, 2.8f), FRotator::ZeroRotator, 6);
	}

	/**
	 * Papierkrone aus Pappe (Moorkönig): zackiger, ungleichmäßiger Rand mit spitzen Dreiecken in verschiedenen Höhen, Wellpappe-Struktur,
	 * leicht eingedellt und schief, an der Naht überlappend und mit Klebebandstücken zugeklebt, Schmierzeichen vorn. Ursprung wie bei der Goldkrone.
	 */
	void BuildPaperCrown(UDynamicMesh* M)
	{
		struct FPeak { double Angle; double Width; double Height; };
		const FPeak Peaks[] = { { 0.0, 0.62, 19.0 }, { 1.1, 0.55, 13.0 }, { 2.2, 0.6, 21.0 }, { 3.3, 0.5, 11.0 }, { 4.3, 0.58, 17.0 }, { 5.35, 0.45, 12.0 } };
		auto Edge = [&Peaks](double Theta)
		{
			double H = 6.5;
			for (const FPeak& Peak : Peaks)
			{
				double D = FMath::Abs(FMath::UnwindRadians(Theta - Peak.Angle));
				if (D < Peak.Width)
				{
					H = FMath::Max(H, 6.5 + (Peak.Height - 6.5) * (1.0 - D / Peak.Width));
				}
			}
			return H;
		};
		Lathe(M, Cardboard, 90, 12,
			[](double Theta, double V)
			{
				// Dellen und leichtes Aufweiten nach oben, eine flache Stelle hinten
				return 15.0 + 1.6 * V + 0.7 * FMath::Sin(Theta * 3.0 + 0.6) + 0.5 * FMath::Sin(Theta * 7.0 + V * 3.0);
			},
			Edge);
		// Überlappende Naht hinten links: ein zweites Stück Pappe liegt außen über der Verbindung (etwa 70 Grad breit)
		constexpr double PatchCenter = 2.75;
		constexpr double PatchHalf = 0.6;
		Prim::AppendRectangleXY(M, LAAsset::WithMaterial(Cardboard), FTransform::Identity, 2.f, 2.f, 14, 10);
		M->EditMesh([&Edge](UE::Geometry::FDynamicMesh3& Dynamic)
		{
			for (const int32 VertexId : Dynamic.VertexIndicesItr())
			{
				const FVector3d P = Dynamic.GetVertex(VertexId);
				if (FMath::Abs(P.X) > 1.001 || FMath::Abs(P.Y) > 1.001 || FMath::Abs(P.Z) > 0.001)
				{
					continue;   // nur die neu angelegten Gitterpunkte
				}
				const double Theta = PatchCenter + P.X * PatchHalf;
				const double V = (P.Y + 1.0) * 0.5;
				const double R = 16.3 + 1.7 * V + 0.5 * FMath::Sin(V * 5.0 + P.X * 2.0);
				const double Z = V * Edge(Theta) * 0.82;
				Dynamic.SetVertex(VertexId, FVector3d(R * FMath::Cos(Theta), R * FMath::Sin(Theta), Z));
			}
		});
		// Klebeband nur dort, wo die Pappe zusammengehalten werden muss: quer über beide Kanten der Naht
		auto TapeStrip = [M](double Theta, double Z, double Roll, double Length, double Width)
		{
			const double R = 17.5;
			const FVector Center(R * FMath::Cos(Theta), R * FMath::Sin(Theta), Z);
			Prim::AppendBox(M, LAAsset::WithMaterial(Tape), FTransform(FRotator(0.0, FMath::RadiansToDegrees(Theta), Roll), Center), 0.5f, Length, Width, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Center);
		};
		TapeStrip(PatchCenter - PatchHalf, 4.0, 8.0, 7.5, 3.4);
		TapeStrip(PatchCenter - PatchHalf + 0.02, 9.5, -10.0, 7.0, 3.2);
		TapeStrip(PatchCenter + PatchHalf, 5.5, -6.0, 7.5, 3.4);
		// "KING" hingekritzelt: wackelige Striche, die flach auf der Pappe liegen (Bänder, die der Wölbung folgen), Buchstaben mal größer, mal
		// schiefer, die Schrift driftet nach oben, einzelne Striche sind doppelt gezogen und schießen über.
		const auto RadiusAt = [](double Theta, double V)
		{
			return 15.0 + 1.6 * V + 0.7 * FMath::Sin(Theta * 3.0 + 0.6) + 0.5 * FMath::Sin(Theta * 7.0 + V * 3.0);
		};
		const auto SurfacePoint = [&Edge, &RadiusAt](double S, double Z)
		{
			constexpr double FrontRadius = 16.2;
			const double Theta = -S / FrontRadius;   // UE ist linkshändig: von vorn gelesen läuft die Schrift in -Y
			const double V = FMath::Clamp(Z / FMath::Max(Edge(Theta), 1.0), 0.0, 1.0);
			const double R = RadiusAt(Theta, V) + 0.16;   // knapp auf der Pappe, kein Teil, das darauf liegt
			return FVector(R * FMath::Cos(Theta), R * FMath::Sin(Theta), Z);
		};
		FRandomStream Ink(77);
		// Ein Band entlang der Punkte (S, Z) mit schwankender Breite
		auto Ribbon = [&](const TArray<FVector2D>& Points, double Width)
		{
			const int32 Count = Points.Num();
			if (Count < 2)
			{
				return;
			}
			TArray<FVector> Left, Right;
			for (int32 i = 0; i < Count; ++i)
			{
				const FVector2D Before = Points[FMath::Max(i - 1, 0)];
				const FVector2D After = Points[FMath::Min(i + 1, Count - 1)];
				FVector2D Tangent = (After - Before).GetSafeNormal();
				const FVector2D Normal(-Tangent.Y, Tangent.X);
				const double Half = 0.5 * Width * (0.8 + 0.4 * Ink.FRand());
				Left.Add(SurfacePoint(Points[i].X + Normal.X * Half, Points[i].Y + Normal.Y * Half));
				Right.Add(SurfacePoint(Points[i].X - Normal.X * Half, Points[i].Y - Normal.Y * Half));
			}
			for (int32 i = 0; i + 1 < Count; ++i)
			{
				TSet<int32> Existing;
				M->ProcessMesh([&Existing](const UE::Geometry::FDynamicMesh3& Dynamic)
				{
					for (const int32 VertexId : Dynamic.VertexIndicesItr())
					{
						Existing.Add(VertexId);
					}
				});
				Prim::AppendRectangleXY(M, LAAsset::WithMaterial(Marker), FTransform::Identity, 2.f, 2.f, 1, 1);
				M->EditMesh([&](UE::Geometry::FDynamicMesh3& Dynamic)
				{
					for (const int32 VertexId : Dynamic.VertexIndicesItr())
					{
						if (Existing.Contains(VertexId))
						{
							continue;
						}
						const FVector3d P = Dynamic.GetVertex(VertexId);
						const int32 Row = P.Y > 0.0 ? i + 1 : i;
						Dynamic.SetVertex(VertexId, P.X > 0.0 ? FVector3d(Left[Row]) : FVector3d(Right[Row]));
					}
				});
			}
		};
		// Strich von A nach B mit leichter Krümmung, Zittern und Überschuss an den Enden
		auto Stroke = [&](FVector2D A, FVector2D B, double Bulge, double Overshoot, double Width)
		{
			const FVector2D Dir = (B - A).GetSafeNormal();
			A -= Dir * Overshoot * Ink.FRand();
			B += Dir * Overshoot * Ink.FRand();
			const FVector2D Normal(-Dir.Y, Dir.X);
			TArray<FVector2D> Points;
			constexpr int32 N = 6;
			for (int32 k = 0; k <= N; ++k)
			{
				const double T = double(k) / N;
				Points.Add(FMath::Lerp(A, B, T) + Normal * (Bulge * FMath::Sin(T * UE_DOUBLE_PI) + 0.09 * (Ink.FRand() - 0.5)));
			}
			Ribbon(Points, Width);
		};
		// Buchstaben als Strichlisten in Einheitskoordinaten (x 0..1, y 0..1); jeder bekommt eigene Größe, Neigung und Grundlinie
		struct FGlyph { TArray<TPair<FVector2D, FVector2D>> Lines; bool bBowl = false; };
		auto Line = [](double X0, double Y0, double X1, double Y1) { return TPair<FVector2D, FVector2D>(FVector2D(X0, Y0), FVector2D(X1, Y1)); };
		FGlyph K, I, N;
		K.Lines = { Line(0.05, 1.0, 0.0, 0.0), Line(0.02, 0.38, 0.95, 1.0), Line(0.3, 0.62, 1.0, 0.0) };
		I.Lines = { Line(0.5, 1.0, 0.5, 0.0), Line(0.05, 1.0, 0.95, 0.97), Line(0.1, 0.0, 0.9, 0.04) };
		N.Lines = { Line(0.0, 0.0, 0.03, 1.0), Line(0.03, 1.0, 1.0, 0.0), Line(1.0, 0.0, 0.97, 1.0) };
		struct FPlace { double Left; double Width; double Height; double Tilt; double Base; };
		const FPlace Places[] = { { -9.2, 4.6, 6.6, -6.0, 3.0 }, { -3.8, 2.8, 6.2, 5.0, 3.5 }, { -0.1, 4.2, 7.0, -3.0, 3.1 }, { 5.0, 4.8, 6.4, 7.0, 3.9 } };
		auto Place = [&](const FPlace& P, const FVector2D& Unit)
		{
			const double X = (Unit.X - 0.5) * P.Width;
			const double Y = (Unit.Y - 0.5) * P.Height;
			const double C = FMath::Cos(FMath::DegreesToRadians(P.Tilt));
			const double Sn = FMath::Sin(FMath::DegreesToRadians(P.Tilt));
			return FVector2D(P.Left + P.Width * 0.5 + X * C - Y * Sn, P.Base + P.Height * 0.5 + X * Sn + Y * C);
		};
		const FGlyph* Simple[] = { &K, &I, &N };
		for (int32 g = 0; g < 3; ++g)
		{
			for (const TPair<FVector2D, FVector2D>& L : Simple[g]->Lines)
			{
				Stroke(Place(Places[g], L.Key), Place(Places[g], L.Value), 0.25 * (Ink.FRand() - 0.5), 0.5, 0.62);
			}
		}
		// Doppelt gezogene Striche, so wie man beim Kritzeln noch mal drüberfährt
		Stroke(Place(Places[0], FVector2D(0.05, 0.95)), Place(Places[0], FVector2D(0.0, 0.05)), 0.12, 0.2, 0.5);
		Stroke(Place(Places[2], FVector2D(0.03, 0.95)), Place(Places[2], FVector2D(1.0, 0.02)), -0.1, 0.3, 0.5);
		// G: Bogen um die Mitte, unten offen rechts, mit Querstrich
		{
			TArray<FVector2D> Bowl;
			for (int32 k = 0; k <= 12; ++k)
			{
				const double Angle = FMath::DegreesToRadians(FMath::Lerp(50.0, 330.0, double(k) / 12.0));
				Bowl.Add(Place(Places[3], FVector2D(0.5 + 0.52 * FMath::Cos(Angle) + 0.03 * (Ink.FRand() - 0.5), 0.5 + 0.5 * FMath::Sin(Angle) + 0.03 * (Ink.FRand() - 0.5))));
			}
			Ribbon(Bowl, 0.62);
			Stroke(Place(Places[3], FVector2D(1.0, 0.42)), Place(Places[3], FVector2D(0.52, 0.45)), 0.05, 0.1, 0.62);
			Stroke(Place(Places[3], FVector2D(1.0, 0.45)), Place(Places[3], FVector2D(1.02, 0.12)), 0.05, 0.1, 0.62);
		}
	}

	void BuildCape(UDynamicMesh* M)
	{
		// Ursprung: Nacken. Ein zusammenhängendes Tuch (Gitter): oben schmal an den Schultern, nach unten breiter, fällt leicht nach hinten
		// ab und legt sich in weichen Falten; der Saum ist wellig und hängt in der Mitte tiefer. Das Material ist zweiseitig.
		constexpr int32 StepsX = 16;
		constexpr int32 StepsY = 20;
		Prim::AppendRectangleXY(M, LAAsset::WithMaterial(Cloth), FTransform::Identity, 2.f, 2.f, StepsX, StepsY);
		M->EditMesh([](UE::Geometry::FDynamicMesh3& Dynamic)
		{
			constexpr double Length = 74.0;
			for (const int32 VertexId : Dynamic.VertexIndicesItr())
			{
				const FVector3d P = Dynamic.GetVertex(VertexId);
				const double U = P.X;                          // -1..1 quer
				const double V = (P.Y + 1.0) * 0.5;            // 0 oben .. 1 unten
				const double HalfWidth = 15.0 + 25.0 * FMath::Pow(V, 0.75);
				const double Edge = FMath::Abs(U);
				// Fall: nach hinten auswärts (der Rücken wölbt sich), die Ränder hängen etwas weiter hinten, oben liegt das Tuch an den Schultern an
				const double Back = -4.0 - 11.0 * FMath::Pow(V, 0.5) - 8.0 * FMath::Pow(V, 1.8) - 4.0 * Edge * Edge * FMath::Min(1.0, V * 3.0);
				const double ShoulderWrap = 7.0 * FMath::Max(0.0, 1.0 - V * 6.0) * Edge * Edge;
				// Falten: Wellen quer, nach unten stärker, leicht schräg laufend
				const double FoldAmp = 0.3 + 4.6 * FMath::Pow(V, 1.3);
				const double Fold = FoldAmp * FMath::Sin(U * UE_DOUBLE_PI * 2.4 + V * 1.3) * (1.0 - 0.3 * Edge);
				// Saum: wellig, in der Mitte am tiefsten
				const double Hem = V > 0.82 ? (V - 0.82) / 0.18 : 0.0;
				const double HemDrop = Hem * (2.5 * FMath::Sin(U * UE_DOUBLE_PI * 3.0) - 6.0 * Edge * Edge);
				const double Z = -Length * V * (1.0 - 0.05 * V) + HemDrop;
				Dynamic.SetVertex(VertexId, FVector3d(Back + ShoulderWrap + Fold, U * HalfWidth, Z));
			}
		});
		// Schließe und Kragen aus Gold
		Ell(M, Gold, FVector(3.f, 15.f, -1.f), FVector(2.8f), FRotator::ZeroRotator, 4);
		Ell(M, Gold, FVector(3.f, -15.f, -1.f), FVector(2.8f), FRotator::ZeroRotator, 4);
		Tube(M, Gold, FVector(3.f, -15.f, -1.f), FVector(3.f, 15.f, -1.f), 0.6f, 5);
		Ring(M, Cloth, FVector(-2.f, 0.f, 3.f), FVector::ZAxisVector, 14.f, 2.2f, 18);   // Stehkragen
	}

	void BuildPauldron(UDynamicMesh* M)
	{
		// Linke Schulter; die rechte entsteht durch Spiegeln (Maßstab Y = -1)
		Ell(M, Steel, FVector(0.f, 0.f, 0.f), FVector(10.f, 13.f, 8.f), FRotator::ZeroRotator, 7);
		Ring(M, Gold, FVector(0.f, 0.f, -3.f), FVector::ZAxisVector, 11.f, 0.8f, 16);
		Ell(M, Steel, FVector(0.f, 0.f, -2.f), FVector(12.5f, 15.f, 4.f), FRotator::ZeroRotator, 6);   // zweite, untere Platte
		for (int32 i = 0; i < 10; ++i)
		{
			const float A = UE_TWO_PI * float(i) / 10.f;
			Ell(M, Gold, FVector(10.f * FMath::Cos(A), 12.f * FMath::Sin(A), 3.f), FVector(1.1f), FRotator::ZeroRotator, 3);
		}
		for (int32 i = 0; i < 3; ++i)
		{
			const float Y = 6.f * (float(i) - 1.f);
			Frustum(M, Steel, FVector(0.f, Y, 6.f), FVector(0.f, Y, 12.f), 2.2f, 0.3f, 6);
		}
	}

	void BuildMohawk(UDynamicMesh* M)
	{
		// Koordinaten im Raum des Kopfknochens (Kopfknochen bei Modell x -2,7, z 100,65). Der Kamm folgt dem Scheitelbogen des
		// Schädels von hinten nach vorn: Modellprofil (x -> Oberkante z), gemessen am Kobold-Mesh.
		struct FPoint { float X; float Z; };
		static const FPoint Profile[] = { { -40.f, 139.3f }, { -32.f, 153.5f }, { -24.f, 158.7f }, { -16.f, 163.7f }, { -8.f, 164.9f }, { 0.f, 165.f },
			{ 8.f, 164.2f }, { 16.f, 161.5f }, { 24.f, 156.4f }, { 32.f, 144.5f } };
		auto Surface = [](float X)
		{
			for (int32 i = 0; i + 1 < UE_ARRAY_COUNT(Profile); ++i)
			{
				if (X <= Profile[i + 1].X)
				{
					const float T = (X - Profile[i].X) / (Profile[i + 1].X - Profile[i].X);
					return FMath::Lerp(Profile[i].Z, Profile[i + 1].Z, FMath::Clamp(T, 0.f, 1.f));
				}
			}
			return Profile[UE_ARRAY_COUNT(Profile) - 1].Z;
		};
		auto ToBone = [](float ModelX, float ModelZ) { return FVector(ModelX + 2.7f, 0.f, ModelZ - 100.65f); };

		// Wulst auf dem Schädel
		constexpr float FromX = -33.f;
		constexpr float ToX = 31.f;
		constexpr int32 Segments = 16;
		for (int32 i = 0; i < Segments; ++i)
		{
			const float X0 = FMath::Lerp(FromX, ToX, float(i) / Segments);
			const float X1 = FMath::Lerp(FromX, ToX, float(i + 1) / Segments);
			Tube(M, Leather, ToBone(X0, Surface(X0) - 1.f), ToBone(X1, Surface(X1) - 1.f), 2.6f, 6);
		}
		// Stacheln senkrecht zur Schädeloberfläche, in der Mitte am höchsten
		constexpr int32 Spikes = 11;
		for (int32 i = 0; i < Spikes; ++i)
		{
			const float T = float(i) / (Spikes - 1);
			const float X = FMath::Lerp(FromX, ToX, T);
			const float Slope = (Surface(X + 1.f) - Surface(X - 1.f)) * 0.5f;
			FVector Normal(-Slope, 0.f, 1.f);
			Normal.Normalize();
			Normal = (Normal + FVector(-0.25f, 0.f, 0.f)).GetSafeNormal();   // leicht nach hinten gekämmt
			const float Height = 9.f + 13.f * FMath::Sin(UE_PI * T);
			const FVector Base = ToBone(X, Surface(X) - 2.f);
			Frustum(M, Cloth, Base, Base + Normal * Height * 0.65f, 4.2f, 2.3f, 6);
			Frustum(M, Bone, Base + Normal * Height * 0.65f, Base + Normal * Height, 2.3f, 0.6f, 6);   // helle Spitzen
		}
	}

	template <typename TFill>
	bool MakeMesh(const FString& Name, const TArray<UMaterialInterface*>& Materials, TFill Fill)
	{
		UDynamicMesh* Geometry = NewObject<UDynamicMesh>(GetTransientPackage());
		Fill(Geometry);
		UStaticMesh* Mesh = LAAsset::CreateStaticMesh(PropFolder, Name, Geometry, Materials);
		if (!Mesh || !LAAsset::Save(Mesh))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("%s konnte nicht gebaut werden"), *Name);
			return false;
		}
		UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Teil: %s"), *Name);
		return true;
	}
}

int32 ULABuildKoboldPropsCommandlet::Main(const FString& Params)
{
	// Materialien (Parameter "Color"; Leuchten zusätzlich "Glow")
	TArray<UMaterialInterface*> Mats;
	// Mit Oberflächenmuster im Objektraum (Maserung, Körnung, Gewebe); Reihenfolge wie EMat
	Mats.Add(LAAsset::MakePatternMaterial(PropFolder, TEXT("M_LAPropWood"), FLinearColor(0.17f, 0.085f, 0.035f), 0.85f, 0.f, 0.25f, FVector(0.1, 1.0, 1.0), 0.f, 0.55f, 1.35f));
	Mats.Add(LAAsset::MakePatternMaterial(PropFolder, TEXT("M_LAPropSteel"), FLinearColor(0.13f, 0.135f, 0.16f), 0.38f, 0.55f, 0.5f, FVector(1.0, 1.0, 1.0), 0.f, 0.5f, 1.5f));
	Mats.Add(LAAsset::MakePatternMaterial(PropFolder, TEXT("M_LAPropGold"), FLinearColor(0.95f, 0.55f, 0.05f), 0.35f, 0.7f, 0.6f, FVector(1.0, 1.0, 1.0), 0.f, 0.7f, 1.25f));
	Mats.Add(LAAsset::MakePatternMaterial(PropFolder, TEXT("M_LAPropCloth"), FLinearColor(0.42f, 0.025f, 0.05f), 0.95f, 0.f, 0.3f, FVector(1.0, 1.0, 1.0), 2.2f, 0.55f, 1.4f));
	Mats.Add(LAAsset::MakePatternMaterial(PropFolder, TEXT("M_LAPropLeather"), FLinearColor(0.2f, 0.12f, 0.05f), 0.9f, 0.f, 0.35f, FVector(1.0, 1.0, 1.0), 0.f, 0.5f, 1.4f));
	Mats.Add(LAAsset::MakeMaterial(PropFolder, TEXT("M_LAPropGlow"), FLinearColor(0.3f, 1.f, 0.4f), 0.3f, 0.f, FLinearColor(0.9f, 3.f, 1.1f)));
	Mats.Add(LAAsset::MakePatternMaterial(PropFolder, TEXT("M_LAPropBone"), FLinearColor(0.85f, 0.8f, 0.65f), 0.7f, 0.f, 0.3f, FVector(0.4, 0.4, 0.4), 0.f, 0.75f, 1.15f));
	Mats.Add(LAAsset::MakeMaterial(PropFolder, TEXT("M_LACrownGold"), FLinearColor(1.f, 0.62f, 0.06f), 0.18f, 0.85f, FLinearColor(0.25f, 0.12f, 0.01f)));
	Mats.Add(LAAsset::MakeMaterial(PropFolder, TEXT("M_LACrownRim"), FLinearColor(0.95f, 0.26f, 0.04f), 0.2f, 0.7f, FLinearColor(0.2f, 0.04f, 0.0f)));
	Mats.Add(LAAsset::MakePatternMaterial(PropFolder, TEXT("M_LACardboard"), FLinearColor(0.5f, 0.3f, 0.08f), 0.95f, 0.f, 1.2f, FVector(1.0, 1.0, 0.03), 0.f, 0.35f, 1.5f));
	Mats.Add(LAAsset::MakeMaterial(PropFolder, TEXT("M_LADuctTape"), FLinearColor(0.62f, 0.64f, 0.67f), 0.3f, 0.7f));
	Mats.Add(LAAsset::MakeMaterial(PropFolder, TEXT("M_LAMarker"), FLinearColor(0.f, 0.f, 0.f), 1.0f, 0.f));
	for (const int32 Index : { int32(Cloth), int32(CrownRim), int32(Cardboard), int32(Gold), int32(Marker) })
	{
		if (UMaterial* TwoSided = Cast<UMaterial>(Mats[Index]))
		{
			TwoSided->TwoSided = true;   // Umhang, Kronen und Pappe sind dünne Flächen
			TwoSided->PostEditChange();
		}
	}
	for (UMaterialInterface* Material : Mats)
	{
		if (!Material || !LAAsset::Save(Material))
		{
			return 3;
		}
	}

	struct FEntry { const TCHAR* Name; TFunction<void(UDynamicMesh*)> Fill; };
	const FEntry Entries[] = {
		{ TEXT("SM_LAProp_Club"), BuildClub }, { TEXT("SM_LAProp_Axe"), BuildAxe }, { TEXT("SM_LAProp_Spear"), BuildSpear },
		{ TEXT("SM_LAProp_Shield"), BuildShield }, { TEXT("SM_LAProp_Bow"), BuildBow }, { TEXT("SM_LAProp_Staff"), BuildStaff },
		{ TEXT("SM_LAProp_Sack"), BuildSack }, { TEXT("SM_LAProp_Barrel"), BuildBarrel },
		{ TEXT("SM_LAProp_Helmet"), BuildHelmet }, { TEXT("SM_LAProp_Crown"), BuildCrown }, { TEXT("SM_LAProp_Cape"), BuildCape },
		{ TEXT("SM_LAProp_Pauldron"), BuildPauldron }, { TEXT("SM_LAProp_Mohawk"), BuildMohawk }, { TEXT("SM_LAProp_PaperCrown"), BuildPaperCrown },
	};
	for (const FEntry& Entry : Entries)
	{
		if (!MakeMesh(Entry.Name, Mats, Entry.Fill))
		{
			return 4;
		}
	}
	return 0;
}
