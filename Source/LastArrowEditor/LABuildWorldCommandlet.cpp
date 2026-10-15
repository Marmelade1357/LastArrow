#include "LABuildWorldCommandlet.h"
#include "LAAssetUtils.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "GeometryScript/MeshNormalsFunctions.h"
#include "World/LALayout.h"
#include "World/LATerrainMath.h"

namespace
{
	const FString WorldFolder = TEXT("/Game/LastArrow/Art/World/");

	using Prim = UGeometryScriptLibrary_MeshPrimitiveFunctions;

	/** Kegel mit FuÃŸ bei Base (Z nach oben). */
	void Cone(UDynamicMesh* Mesh, int32 Material, const FVector& Base, float BaseRadius, float TopRadius, float Height, int32 Sides)
	{
		Prim::AppendCone(Mesh, LAAsset::WithMaterial(Material), FTransform(Base), BaseRadius, TopRadius, Height, Sides, 1, true,
			EGeometryScriptPrimitiveOriginMode::Base);
	}

	/** Kiefer: Stamm und drei Ã¼bereinander gestapelte Kegel. 0 = Rinde, 1 = Nadeln. */
	void BuildPine(UDynamicMesh* Mesh)
	{
		LAAsset::AppendTube(Mesh, 0, FVector(0.f, 0.f, 0.f), FVector(0.f, 0.f, 170.f), 18.f, 7);
		Cone(Mesh, 1, FVector(0.f, 0.f, 110.f), 150.f, 6.f, 170.f, 7);
		Cone(Mesh, 1, FVector(0.f, 0.f, 210.f), 115.f, 6.f, 150.f, 7);
		Cone(Mesh, 1, FVector(0.f, 0.f, 300.f), 80.f, 4.f, 130.f, 7);
	}

	/** Eiche mit Kugelkrone, leicht schief gewachsen. 0 = Rinde, 1 = Laub. */
	void BuildOak(UDynamicMesh* Mesh)
	{
		LAAsset::AppendTube(Mesh, 0, FVector(0.f, 0.f, 0.f), FVector(10.f, 0.f, 190.f), 24.f, 7);
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(0.f, 0.f, 260.f), FVector(130.f, 125.f, 100.f));
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(-85.f, 45.f, 225.f), FVector(85.f, 75.f, 70.f));
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(80.f, -60.f, 235.f), FVector(80.f, 80.f, 70.f));
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(10.f, 10.f, 330.f), FVector(80.f, 75.f, 70.f));
	}

	/** Pilz mit groÃŸem, leuchtendem Hut. 0 = Stiel, 1 = Hut (leuchtet). */
	void BuildMushroom(UDynamicMesh* Mesh)
	{
		LAAsset::AppendTube(Mesh, 0, FVector::ZeroVector, FVector(0.f, 0.f, 40.f), 9.f, 7);
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(0.f, 0.f, 44.f), FVector(30.f, 30.f, 16.f));
	}

	/** Blume: grüner Stängel mit zwei Blättern, fünf Blütenblättern und gelber Mitte. 0 = Grün, 1 = Blüte (je Farbe), 2 = Mitte. */
	void BuildFlower(UDynamicMesh* Mesh)
	{
		LAAsset::AppendTube(Mesh, 0, FVector::ZeroVector, FVector(0.f, 0.f, 26.f), 1.6f, 5);
		LAAsset::AppendEllipsoid(Mesh, 0, FVector(5.f, 0.f, 9.f), FVector(6.f, 1.4f, 2.4f), FQuat(FVector::YAxisVector, FMath::DegreesToRadians(-25.f)), 8);
		LAAsset::AppendEllipsoid(Mesh, 0, FVector(-5.f, 0.f, 13.f), FVector(6.f, 1.4f, 2.4f), FQuat(FVector::YAxisVector, FMath::DegreesToRadians(25.f)), 8);
		for (int32 Petal = 0; Petal < 5; ++Petal)
		{
			const float Angle = UE_TWO_PI * Petal / 5.f;
			LAAsset::AppendEllipsoid(Mesh, 1, FVector(FMath::Cos(Angle) * 5.2f, FMath::Sin(Angle) * 5.2f, 28.f), FVector(4.6f, 4.6f, 2.2f), FQuat::Identity, 8);
		}
		LAAsset::AppendEllipsoid(Mesh, 2, FVector(0.f, 0.f, 29.f), FVector(3.2f, 3.2f, 2.6f), FQuat::Identity, 8);
	}

	/** Vogelkörper (Flügel kommen als eigene Teile): Rumpf, Kopf, Schnabel, Schwanz. 0 = Federn, 1 = Schnabel. Blick nach +X. */
	/**
	 * Vogel (Architektur 8.13, überarbeitet): schlanker Körper mit hellem Bauch, rundem Kopf, Schnabel, Augen und gefächertem Schwanz.
	 * +X ist vorn, +Z oben. 0 = Gefieder, 1 = Schnabel, 2 = Bauch, 3 = Auge.
	 */
	void BuildBirdBody(UDynamicMesh* Mesh)
	{
		LAAsset::AppendEllipsoid(Mesh, 0, FVector(3.f, 0.f, 0.5f), FVector(13.f, 6.2f, 5.6f), FQuat::Identity, 12);   // Brust und Rücken
		LAAsset::AppendEllipsoid(Mesh, 0, FVector(-10.f, 0.f, 0.f), FVector(11.f, 4.6f, 4.2f), FQuat::Identity, 10);   // Hinterleib
		LAAsset::AppendEllipsoid(Mesh, 2, FVector(4.f, 0.f, -2.6f), FVector(11.f, 4.8f, 3.2f), FQuat::Identity, 10);   // heller Bauch
		LAAsset::AppendEllipsoid(Mesh, 0, FVector(15.5f, 0.f, 3.2f), FVector(5.2f, 4.4f, 4.4f), FQuat::Identity, 10);   // Kopf
		Prim::AppendCone(Mesh, LAAsset::WithMaterial(1), FTransform(FRotationMatrix::MakeFromZ(FVector::XAxisVector).ToQuat(), FVector(19.5f, 0.f, 2.6f)), 2.0f, 0.3f, 6.5f, 8, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		for (const float Side : { -1.f, 1.f })
		{
			LAAsset::AppendEllipsoid(Mesh, 3, FVector(18.f, Side * 2.9f, 4.4f), FVector(0.9f), FQuat::Identity, 4);
		}
		// Schwanz: gefächertes Tuch, nach hinten breiter, Federspitzen am Ende
		Prim::AppendRectangleXY(Mesh, LAAsset::WithMaterial(0), FTransform::Identity, 2.f, 2.f, 8, 6);
		Mesh->EditMesh([](UE::Geometry::FDynamicMesh3& Dynamic)
		{
			for (const int32 VertexId : Dynamic.VertexIndicesItr())
			{
				const FVector3d P = Dynamic.GetVertex(VertexId);
				if (FMath::Abs(P.X) > 1.001 || FMath::Abs(P.Y) > 1.001 || FMath::Abs(P.Z) > 0.001)
				{
					continue;   // nur die neu angelegten Gitterpunkte
				}
				const double V = (P.Y + 1.0) * 0.5;                    // 0 am Körper, 1 am Ende
				const double Half = 2.4 + 6.5 * V;
				const double Tips = V > 0.85 ? 3.0 * FMath::Max(0.0, FMath::Sin(P.X * UE_DOUBLE_PI * 2.5)) * (V - 0.85) / 0.15 : 0.0;
				Dynamic.SetVertex(VertexId, FVector3d(-19.0 - 19.0 * V - Tips, P.X * Half, 0.4 - 1.2 * V));
			}
		});
	}

	/** Flügel von (u, v): u 0..1 entlang der Spannweite, v 0..1 von der Vorderkante zur Hinterkante. Zeigt nach +Y; der rechte Flügel entsteht durch Spiegeln. */
	template <typename TShape>
	void WingGrid(UDynamicMesh* Mesh, int32 SpanSteps, int32 ChordSteps, TShape Shape)
	{
		Prim::AppendRectangleXY(Mesh, LAAsset::WithMaterial(0), FTransform::Identity, 2.f, 2.f, SpanSteps, ChordSteps);
		Mesh->EditMesh([&Shape](UE::Geometry::FDynamicMesh3& Dynamic)
		{
			for (const int32 VertexId : Dynamic.VertexIndicesItr())
			{
				const FVector3d P = Dynamic.GetVertex(VertexId);
				if (FMath::Abs(P.X) > 1.001 || FMath::Abs(P.Y) > 1.001 || FMath::Abs(P.Z) > 0.001)
				{
					continue;
				}
				Dynamic.SetVertex(VertexId, Shape((P.X + 1.0) * 0.5, (P.Y + 1.0) * 0.5));
			}
		});
	}

	/** Armflügel: breit an der Schulter, Vorderkante leicht nach hinten gepfeilt, Hinterkante mit Federn. */
	void BuildBirdWing(UDynamicMesh* Mesh)
	{
		WingGrid(Mesh, 10, 8, [](double U, double V)
		{
			const double Span = 22.0 * U;
			const double Lead = 5.0 - 0.1 * Span;
			const double Chord = 23.0 - 6.0 * U;
			const double Scallop = V > 0.7 ? 1.4 * FMath::Max(0.0, FMath::Sin(U * UE_DOUBLE_PI * 3.0)) * (V - 0.7) / 0.3 : 0.0;
			return FVector3d(Lead - Chord * V - Scallop, Span, 0.7 * FMath::Sin(V * UE_DOUBLE_PI) - 1.2 * U * U);
		});
	}

	/** Handflügel: schmaler, spitz zulaufend, nach hinten gepfeilt, mit vier abgesetzten Schwungfedern. */
	void BuildBirdWingTip(UDynamicMesh* Mesh)
	{
		WingGrid(Mesh, 12, 8, [](double U, double V)
		{
			const double Span = 21.0 * U;
			const double Lead = 4.2 - 0.38 * Span;
			const double Chord = FMath::Max(1.2, 15.0 * (1.0 - FMath::Pow(U, 0.85)));
			const double Fingers = V > 0.55 ? 3.2 * FMath::Pow(FMath::Max(0.0, FMath::Sin(U * UE_DOUBLE_PI * 4.0)), 0.8) * (V - 0.55) / 0.45 * (1.0 - U * 0.5) : 0.0;
			return FVector3d(Lead - Chord * V - Fingers, Span, 0.5 * FMath::Sin(V * UE_DOUBLE_PI) - 0.9 * U * U);
		});
	}

	/** Offener Zylinder (Regenvorhang): Radius 1500, Höhe 1800, mit dem Spieler mitbewegt. */
	void BuildRainCurtain(UDynamicMesh* Mesh)
	{
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(0), FTransform(FVector(0.f, 0.f, -400.f)), 1500.f, 1800.f, 32, 0, false, EGeometryScriptPrimitiveOriginMode::Base);
	}

	/** Grasbüschel: sieben dünne, nach außen geneigte Halme. 0 = Gras. */
	void BuildTuft(UDynamicMesh* Mesh)
	{
		FRandomStream Random(8);
		for (int32 Blade = 0; Blade < 7; ++Blade)
		{
			const float Angle = UE_TWO_PI * Blade / 7.f + Random.FRand() * 0.5f;
			const float Lean = Random.FRandRange(10.f, 24.f);
			const float Height = Random.FRandRange(16.f, 30.f);
			Prim::AppendCone(Mesh, LAAsset::WithMaterial(0), FTransform(FQuat(FVector(-FMath::Sin(Angle), FMath::Cos(Angle), 0.f), FMath::DegreesToRadians(Lean)), FVector(FMath::Cos(Angle) * 2.f, FMath::Sin(Angle) * 2.f, 0.f)),
				2.2f, 0.15f, Height, 4, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		}
	}

	/** Busch aus vier Laubkugeln und kurzem Stamm. 0 = Rinde, 1 = Laub. */
	void BuildBush(UDynamicMesh* Mesh)
	{
		LAAsset::AppendTube(Mesh, 0, FVector::ZeroVector, FVector(0.f, 0.f, 18.f), 5.f, 6);
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(0.f, 0.f, 36.f), FVector(40.f, 38.f, 30.f), FQuat::Identity, 10);
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(30.f, 8.f, 28.f), FVector(26.f, 24.f, 22.f), FQuat::Identity, 8);
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(-26.f, -10.f, 30.f), FVector(28.f, 26.f, 24.f), FQuat::Identity, 8);
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(4.f, -28.f, 26.f), FVector(22.f, 22.f, 20.f), FQuat::Identity, 8);
	}

	/** Zaunfeld, 300 lang entlang X: zwei Pfosten, zwei Latten, eine Strebe. 0 = Holz. */
	void BuildFence(UDynamicMesh* Mesh)
	{
		auto B = [Mesh](float X, float Y, float Z, float SX, float SY, float SZ, float Roll = 0.f)
		{
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(0), FTransform(FRotator(0.f, 0.f, Roll), FVector(X, Y, Z)), SX, SY, SZ, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Base);
		};
		for (const float X : { 0.f, 150.f })
		{
			B(X, 0.f, 0.f, 12.f, 12.f, 118.f);                 // Pfosten
			B(X, 0.f, 118.f, 15.f, 15.f, 6.f);                 // Kappe
		}
		B(150.f, 0.f, 40.f, 310.f, 6.f, 9.f);                  // untere Latte (läuft ins nächste Feld)
		B(150.f, 0.f, 84.f, 310.f, 6.f, 9.f);                  // obere Latte
		B(75.f, 5.f, 48.f, 7.f, 4.f, 56.f, 0.f);               // kurze Strebe
	}

	/** Kristallgruppe aus drei schiefen SÃ¤ulen mit Spitze (leuchtet). */
	void BuildCrystal(UDynamicMesh* Mesh)
	{
		struct FSpike { FVector Base; FQuat Tilt; float Height; };
		const FSpike Spikes[] = {
			{ FVector(0.f, 0.f, 0.f), FQuat::Identity, 90.f },
			{ FVector(18.f, 6.f, 0.f), FQuat(FVector::XAxisVector, FMath::DegreesToRadians(16.f)), 68.f },
			{ FVector(-14.f, -10.f, 0.f), FQuat(FVector::YAxisVector, FMath::DegreesToRadians(-14.f)), 54.f },
		};
		for (const FSpike& Spike : Spikes)
		{
			const FVector Up = Spike.Tilt.RotateVector(FVector::UpVector);
			Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(0), FTransform(Spike.Tilt, Spike.Base), 12.f, Spike.Height * 0.6f, 5, 0, true,
				EGeometryScriptPrimitiveOriginMode::Base);
			Prim::AppendCone(Mesh, LAAsset::WithMaterial(0), FTransform(Spike.Tilt, Spike.Base + Up * Spike.Height * 0.6f), 12.f, 0.5f,
				Spike.Height * 0.4f, 5, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		}
	}

	/** Felsbrocken aus drei zusammengedrÃ¼ckten Kugeln. */
	void BuildRock(UDynamicMesh* Mesh)
	{
		LAAsset::AppendEllipsoid(Mesh, 0, FVector(0.f, 0.f, 25.f), FVector(60.f, 48.f, 38.f));
		LAAsset::AppendEllipsoid(Mesh, 0, FVector(40.f, 25.f, 18.f), FVector(36.f, 30.f, 24.f));
		LAAsset::AppendEllipsoid(Mesh, 0, FVector(-40.f, -20.f, 15.f), FVector(30.f, 28.f, 20.f));
	}

	/** Berg: drei Gipfel, der hÃ¶chste mit Schneekappe. 0 = Fels, 1 = Schnee. */
	void BuildMountain(UDynamicMesh* Mesh)
	{
		struct FPeak { float X, Y, Radius, Height; int32 Sides; float Yaw; };
		const FPeak Peaks[] = {
			{ 0.f, 0.f, 2000.f, 1900.f, 7, 10.f }, { 900.f, 300.f, 1100.f, 1150.f, 6, 25.f }, { -1000.f, -500.f, 1300.f, 1350.f, 6, 5.f },
			{ 500.f, -900.f, 800.f, 820.f, 5, 40.f }, { -500.f, 950.f, 900.f, 980.f, 5, 15.f }, { 1450.f, -250.f, 700.f, 620.f, 5, 30.f },
			{ -1550.f, 350.f, 700.f, 660.f, 5, 0.f } };
		FRandomStream Random(55);
		auto Peak = [&](const FPeak& P, int32 Material, float BaseZ, float BaseRadius, float TopRadius, float Height)
		{
			Prim::AppendCone(Mesh, LAAsset::WithMaterial(Material), FTransform(FRotator(0.f, P.Yaw, 0.f), FVector(P.X, P.Y, BaseZ)),
				BaseRadius, TopRadius, Height, P.Sides, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		};
		for (const FPeak& P : Peaks)
		{
			Peak(P, 0, 0.f, P.Radius, P.Radius * 0.04f, P.Height);
			// Ausläufer: kleine Grate an den Flanken geben dem Berg Rippen statt einer glatten Kegelfläche
			for (int32 Spur = 0; Spur < 4; ++Spur)
			{
				const float Angle = Random.FRand() * UE_TWO_PI;
				const float Distance = P.Radius * Random.FRandRange(0.38f, 0.58f);
				const float SpurHeight = P.Height * Random.FRandRange(0.38f, 0.58f);
				const float SpurRadius = P.Radius * Random.FRandRange(0.3f, 0.45f);
				Prim::AppendCone(Mesh, LAAsset::WithMaterial(0), FTransform(FRotator(0.f, Random.FRand() * 90.f, 0.f), FVector(P.X + FMath::Cos(Angle) * Distance, P.Y + FMath::Sin(Angle) * Distance, -40.f)),
					SpurRadius, SpurRadius * 0.06f, SpurHeight, 5, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
			}
			// Schneekappe nur auf hohen Gipfeln, mit gezackter Untergrenze (zwei versetzte Kegel)
			if (P.Height > 1000.f)
			{
				const float CapStart = P.Height * 0.7f;
				const float RadiusAtCap = FMath::Lerp(P.Radius, P.Radius * 0.04f, CapStart / P.Height);
				Peak(P, 1, CapStart, RadiusAtCap + 30.f, P.Radius * 0.04f + 4.f, P.Height - CapStart);
				Prim::AppendCone(Mesh, LAAsset::WithMaterial(1), FTransform(FRotator(0.f, P.Yaw + 30.f, 0.f), FVector(P.X, P.Y, CapStart - P.Height * 0.06f)),
					RadiusAtCap * 0.8f, RadiusAtCap * 0.1f, P.Height * 0.2f, P.Sides + 1, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
			}
		}
	}

	/**
	 * GelÃ¤nde: ein Gitter aus 400er-Zellen Ã¼ber das ganze Spielgebiet, jeder Punkt auf die HÃ¶he aus LATerrain::Height
	 * gesetzt. Flache Dreiecke mit harten Kanten ergeben den gewollten Low-Poly-Look.
	 */
	void BuildTerrain(UDynamicMesh* Mesh)
	{
		constexpr float MinX = -20000.f;
		constexpr float MaxX = 12000.f;
		constexpr float HalfY = 14000.f;
		constexpr float Cell = 125.f;   // fein genug, dass Uferboeschung und Wege dieselbe Flaeche beschreiben (kein Gras ueber dem Weg)
		Prim::AppendRectangleXY(Mesh, LAAsset::WithMaterial(0), FTransform(FVector((MinX + MaxX) * 0.5f, 0.f, 0.f)),
			MaxX - MinX, HalfY * 2.f, FMath::RoundToInt((MaxX - MinX) / Cell), FMath::RoundToInt(HalfY * 2.f / Cell));
		Mesh->EditMesh([](UE::Geometry::FDynamicMesh3& Dynamic)
		{
			for (const int32 VertexId : Dynamic.VertexIndicesItr())
			{
				FVector3d Position = Dynamic.GetVertex(VertexId);
				Position.Z = LATerrain::Height(Position.X, Position.Y);
				Dynamic.SetVertex(VertexId, Position);
			}
		});
		UGeometryScriptLibrary_MeshNormalsFunctions::SetPerFaceNormals(Mesh);
	}

	/**
	 * Band entlang einer Punktfolge: ein Gitter mit einer Zelle in der Breite und einer je Punkt in der LÃ¤nge, dessen Knoten
	 * auf die Kurve gesetzt werden (so stimmt die Dreiecksrichtung, und die Kurve bleibt ohne LÃ¼cken und Stufen glatt).
	 * Die Breite ist je Punkt einstellbar (Weg: konstant; Fluss: lÃ¤uft zur Quelle hin spitz zu).
	 */
	void AppendStrip(UDynamicMesh* Mesh, const TArray<FVector>& Centers, const TArray<float>& HalfWidths, int32 Material = 0, const TArray<float>* Shift = nullptr)
	{
		const int32 Count = Centers.Num();
		if (Count < 2)
		{
			return;
		}
		constexpr float RowStep = 100.f;
		const float Length = RowStep * (Count - 1);
		// Das neue Gitter belegt Y von -Length/2 bis +Length/2; vorhandene Knoten merken, um nur die neuen zu verschieben
		TSet<int32> Existing;
		Mesh->ProcessMesh([&Existing](const UE::Geometry::FDynamicMesh3& Dynamic)
		{
			for (const int32 VertexId : Dynamic.VertexIndicesItr())
			{
				Existing.Add(VertexId);
			}
		});
		Prim::AppendRectangleXY(Mesh, LAAsset::WithMaterial(Material), FTransform::Identity, 2.f, Length, 1, Count - 1);
		Mesh->EditMesh([&](UE::Geometry::FDynamicMesh3& Dynamic)
		{
			for (const int32 VertexId : Dynamic.VertexIndicesItr())
			{
				if (Existing.Contains(VertexId))
				{
					continue;
				}
				const FVector3d Position = Dynamic.GetVertex(VertexId);
				const int32 Row = FMath::Clamp(FMath::RoundToInt((Position.Y + Length * 0.5) / RowStep), 0, Count - 1);
				const FVector& Here = Centers[Row];
				const FVector2D Before(Centers[FMath::Max(Row - 1, 0)]);
				const FVector2D After(Centers[FMath::Min(Row + 1, Count - 1)]);
				const FVector2D Tangent = (After - Before).GetSafeNormal();
				const FVector2D Normal(Tangent.Y, -Tangent.X);   // dreht die Y-Achse des Gitters auf die Laufrichtung, die Orientierung bleibt erhalten
				const double Side = (Position.X > 0.0 ? 1.0 : -1.0) * HalfWidths[Row] + (Shift ? (*Shift)[Row] : 0.f);
				Dynamic.SetVertex(VertexId, FVector3d(Here.X + Normal.X * Side, Here.Y + Normal.Y * Side, Here.Z));
			}
		});
	}

	/** Erdwege als glatte BÃ¤nder entlang der Lanes; an BrÃ¼cke und Furten unterbrochen, direkt davor und danach geschlossen. */
	void BuildRoadsFor(UDynamicMesh* Mesh, const TArray<int32>& Sides);
	void BuildRoads(UDynamicMesh* Mesh) { BuildRoadsFor(Mesh, { -1, 0, 1 }); }
	void BuildRoadsStage1(UDynamicMesh* Mesh) { BuildRoadsFor(Mesh, { -2, 2 }); }
	void BuildRoadsStage2(UDynamicMesh* Mesh) { BuildRoadsFor(Mesh, { -3, 3 }); }
	void BuildRoadsFor(UDynamicMesh* Mesh, const TArray<int32>& Sides)
	{
		// Abstand zur Wasserzone (negativ = in der Zone): BrÃ¼cke um y = 0 deckt Â±700, die Furten Â±480 um die Flussmitte
		auto Excess = [](const FVector2D& P)
		{
			// Der Weg endet an beiden Ufern: im Wasser liegt keine Wegtextur (die Flaeche daneben ist ein Fluss, kein Weg). Die Bruecke um
			// y = 0 deckt +-700, die Furten bleiben mit Trittsteinen. Das Wasser reicht bis etwa 480 von der Flussmitte.
			const double Zone = FMath::Abs(P.Y) < 400.0 ? 640.0 : 500.0;
			return FMath::Abs(P.X - LATerrain::RiverCenterX(P.Y)) - Zone;
		};
		for (const int32 Side : Sides)
		{
			TArray<FVector2D> Points = LALayout::Lane(Side);
			Points.Add(FVector2D(-8470.0, LALayout::GateY(Side)));   // bis an das Burgtor heranfÃ¼hren

			TArray<FVector> Run;
			auto Add = [&Run, Side](const FVector2D& P)
			{
				Run.Add(FVector(P.X, P.Y, float(LATerrain::Height(P.X, P.Y)) + 4.f + 0.6f * (Side + 3) + 10.f * float(LATerrain::RiverWeight(P.X, P.Y))));   // an der Uferboeschung etwas hoeher   // jede Lane minimal hÃ¶her: keine Z-KÃ¤mpfe
			};
			auto Flush = [&]()
			{
				// Festgetretene Erde: Rand wellig und je Seite verschieden breit (Rauschen Ã¼ber die Weltposition,
				// damit sich Ã¼bereinanderliegende Lanes am Anfang exakt decken)
				TArray<float> Widths;
				TArray<float> Shifts;
				TArray<float> RutWidths;
				TArray<float> RutLeft;
				TArray<float> RutRight;
				TArray<FVector> Raised;
				// Enden an der Bruecke laufen schmaler zu (Brueckenbreite), statt als Rechteck zu enden
				const bool bStartAtBridge = Run.Num() > 1 && Excess(FVector2D(Run[0])) < 5.0;
				const bool bEndAtBridge = Run.Num() > 1 && Excess(FVector2D(Run.Last())) < 5.0;
				TArray<float> AlongRun;
				float Travelled = 0.f;
				for (int32 Index = 0; Index < Run.Num(); ++Index)
				{
					Travelled += Index > 0 ? FVector2D::Distance(FVector2D(Run[Index]), FVector2D(Run[Index - 1])) : 0.f;
					AlongRun.Add(Travelled);
				}
				for (int32 PointIndex = 0; PointIndex < Run.Num(); ++PointIndex)
				{
					const FVector& Point = Run[PointIndex];
					const FVector2D P(Point.X, Point.Y);
					float Taper = 1.f;
					if (bStartAtBridge)
					{
						Taper = FMath::Min(Taper, FMath::Lerp(0.62f, 1.f, float(LATerrain::Smooth(AlongRun[PointIndex] / 420.f))));
					}
					if (bEndAtBridge)
					{
						Taper = FMath::Min(Taper, FMath::Lerp(0.62f, 1.f, float(LATerrain::Smooth((Travelled - AlongRun[PointIndex]) / 420.f))));
					}
					const float Wobble = FMath::PerlinNoise2D(P * 0.0045f + FVector2D(3.1f, 9.7f));
					const float Drift = FMath::PerlinNoise2D(P * 0.0030f + FVector2D(-7.3f, 1.9f));
					Widths.Add((float(LALayout::RoadWidth * 0.5) + 38.f * Wobble) * Taper);
					Shifts.Add(30.f * Drift);
					RutWidths.Add(17.f + 6.f * FMath::PerlinNoise2D(P * 0.01f + FVector2D(5.f, 5.f)));
					RutLeft.Add(-58.f + 8.f * Drift);
					RutRight.Add(58.f + 8.f * Drift);
					Raised.Add(Point + FVector(0.f, 0.f, 1.5f));
				}
				AppendStrip(Mesh, Run, Widths, 0, &Shifts);
				AppendStrip(Mesh, Raised, RutWidths, 1, &RutLeft);
				AppendStrip(Mesh, Raised, RutWidths, 1, &RutRight);

				// Kiesel am Wegrand
				for (int32 Index = 0; Index + 1 < Run.Num(); ++Index)
				{
					const FVector2D P(Run[Index].X, Run[Index].Y);
					FRandomStream Random(FMath::FloorToInt(P.X * 0.37f) * 7919 + FMath::FloorToInt(P.Y * 0.37f));
					if (Random.FRand() > 0.45f)
					{
						continue;
					}
					const FVector2D Tangent = FVector2D(Run[Index + 1].X - Run[Index].X, Run[Index + 1].Y - Run[Index].Y).GetSafeNormal();
					const FVector2D Normal(Tangent.Y, -Tangent.X);
					const float Lateral = (Random.FRand() < 0.5f ? -1.f : 1.f) * Random.FRandRange(Widths[Index] * 0.7f, Widths[Index] + 30.f) + Shifts[Index];
					const FVector2D Spot = P + Normal * Lateral;
					const float Size = Random.FRandRange(9.f, 22.f);
					LAAsset::AppendEllipsoid(Mesh, 2, FVector(Spot.X, Spot.Y, LATerrain::Height(Spot.X, Spot.Y) + 4.f), FVector(Size, Size * 0.8f, Size * 0.45f),
						FQuat(FVector::ZAxisVector, Random.FRandRange(0.f, 3.14f)));
				}
				Run.Reset();
			};
			// Schnittpunkt der Strecke Q -> P mit dem Rand der Wasserzone
			auto OnEdge = [&](const FVector2D& Q, const FVector2D& P)
			{
				const double EQ = Excess(Q);
				const double EP = Excess(P);
				return Q + (P - Q) * (EQ / (EQ - EP));
			};
			for (int32 Index = 0; Index < Points.Num(); ++Index)
			{
				const FVector2D& P = Points[Index];
				if (Excess(P) >= 0.0)
				{
					if (Index > 0 && Run.IsEmpty() && Excess(Points[Index - 1]) < 0.0)
					{
						Add(OnEdge(Points[Index - 1], P));   // Austritt aus der Wasserzone
					}
					Add(P);
				}
				else if (!Run.IsEmpty())
				{
					Add(OnEdge(Points[Index - 1], P));   // Eintritt: am Rand abschlieÃŸen
					Flush();
				}
			}
			Flush();
		}
		// Furtsteine dort, wo die äußeren Wege den Fluss queren (die inneren haben eine Furt als eigenes Teil im Level)
		for (const int32 Side : Sides)
		{
			if (FMath::Abs(Side) < 2)
			{
				continue;
			}
			const TArray<FVector2D> Path = LALayout::Lane(Side);
			for (int32 Index = 0; Index + 1 < Path.Num(); ++Index)
			{
				const double A = Path[Index].X - LATerrain::RiverCenterX(Path[Index].Y);
				const double B = Path[Index + 1].X - LATerrain::RiverCenterX(Path[Index + 1].Y);
				if (A * B > 0.0 || Path[Index].Y * LALayout::GateY(Side) < 0.0)
				{
					continue;
				}
				const double T = A / (A - B);
				const FVector2D Center = Path[Index] + (Path[Index + 1] - Path[Index]) * T;
				const FVector2D Tangent = (Path[Index + 1] - Path[Index]).GetSafeNormal();
				const FVector2D Normal(-Tangent.Y, Tangent.X);
				FRandomStream Random(11 + Side);
				for (int32 Stone = 0; Stone < 7; ++Stone)
				{
					const FVector2D Spot = Center + Tangent * (-480.0 + 160.0 * Stone) + Normal * ((Stone % 2 ? 55.0 : -55.0) + Random.FRandRange(-20.0, 20.0));
					LAAsset::AppendEllipsoid(Mesh, 2, FVector(Spot.X, Spot.Y, LATerrain::RiverBedZ(Spot.Y) + 3.f), FVector(78.f, 62.f, 22.f), FQuat(FVector::ZAxisVector, Random.FRandRange(0.f, 3.14f)), 8);
				}
				for (int32 Stone = 0; Stone < 3; ++Stone)
				{
					const FVector2D Spot = Center + Tangent * (-380.0 + 380.0 * Stone) + Normal * (Stone % 2 ? -190.0 : 190.0);
					LAAsset::AppendEllipsoid(Mesh, 2, FVector(Spot.X, Spot.Y, LATerrain::RiverBedZ(Spot.Y) + 3.f), FVector(40.f, 34.f, 18.f), FQuat::Identity, 8);
				}
				break;
			}
		}
	}

	/** Fluss: ein Band entlang der Flusskurve, WasseroberflÃ¤che 16 Ã¼ber dem Bett; zur Quelle am Berg lÃ¤uft es spitz zu. 0 = Wasser. */
	void BuildRiver(UDynamicMesh* Mesh)
	{
		TArray<FVector> Centers;
		TArray<float> Widths;
		for (double Y = -14000.0; Y <= 12400.0; Y += 100.0)
		{
			Centers.Add(FVector(LATerrain::RiverCenterX(Y), Y, float(LATerrain::RiverBedZ(Y)) + 16.f));
			const double Taper = 1.0 - LATerrain::Smooth((Y - 11000.0) / 1400.0);
			Widths.Add(float(530.0 * Taper + 20.0));
		}
		AppendStrip(Mesh, Centers, Widths);

		// Schaumsaum: an jedem Ufer ein durchbrochenes Schaumband genau dort, wo das Gelände die Wasserfläche schneidet.
		// Die Uferlinie wird gleitend gemittelt, damit die Dreiecke des Geländes keine Zacken in den Saum zeichnen.
		for (const double Side : { -1.0, 1.0 })
		{
			TArray<double> Edges;
			TArray<float> Zs;
			TArray<double> Ys;
			for (double Y = -11000.0; Y <= 10800.0; Y += 100.0)
			{
				const double CenterX = LATerrain::RiverCenterX(Y);
				const float WaterZ = float(LATerrain::RiverBedZ(Y)) + 16.f;
				double Edge = CenterX + Side * 520.0;
				for (double Offset = 0.0; Offset < 1200.0; Offset += 4.0)
				{
					if (LATerrain::Height(CenterX + Side * Offset, Y) >= WaterZ)
					{
						Edge = CenterX + Side * Offset;
						break;
					}
				}
				Edges.Add(Edge);
				Zs.Add(WaterZ);
				Ys.Add(Y);
			}
			TArray<FVector> Foam;
			TArray<float> FoamWidths;
			for (int32 Index = 0; Index < Edges.Num(); ++Index)
			{
				double Sum = 0.0;
				int32 Count = 0;
				for (int32 Near = FMath::Max(0, Index - 3); Near <= FMath::Min(Edges.Num() - 1, Index + 3); ++Near)
				{
					Sum += Edges[Near];
					++Count;
				}
				const float Wobble = FMath::PerlinNoise2D(FVector2D(Ys[Index] * 0.012 + Side * 7.0, 3.3));
				// Mitte des Bandes leicht ins Wasser gerückt: die landseitige Hälfte verschwindet unter dem Gelände
				Foam.Add(FVector(Sum / Count - Side * 22.0, Ys[Index], Zs[Index] + 3.f));
				FoamWidths.Add(70.f + 22.f * Wobble);
			}
			AppendStrip(Mesh, Foam, FoamWidths, 1);
		}
	}


	// ----------------------------------------------------------------------------------------------- Mauerwerk der Koboldburg
	FRandomStream FortRng(777);

	/** Quader mit Mittelpunkt der Grundfläche, gedreht um Z. */
	void FortBox(UDynamicMesh* Mesh, int32 Material, const FVector& Base, float Yaw, float X, float Y, float Z)
	{
		Prim::AppendBox(Mesh, LAAsset::WithMaterial(Material), FTransform(FRotator(0.f, Yaw, 0.f), Base), X, Y, Z, 0, 0, 0,
			EGeometryScriptPrimitiveOriginMode::Base);
	}

	/** Steinsorte: schwarz, bläulich, selten grünes Moos (unten häufiger). 0 = schwarz, 8 = blaugrau, 9 = Moos. */
	int32 FortStone(float Height01)
	{
		const float R = FortRng.FRand();
		if (R < (1.f - Height01) * 0.2f)
		{
			return 9;
		}
		return R < 0.55f ? 0 : 8;
	}

	/** Schichten unregelmäßiger Quader auf einer Seite eines gedrehten Wandstücks (wie bei der Menschenburg, dunkle Steine). */
	void FortCourse(UDynamicMesh* Mesh, const FVector& Origin, float Yaw, float Length, float Height, float FaceY)
	{
		const float Sign = FaceY >= 0.f ? 1.f : -1.f;
		const FRotator Rotation(0.f, Yaw, 0.f);
		float Z = 0.f;
		int32 Row = 0;
		while (Z < Height - 2.f)
		{
			const float CourseHeight = FMath::Min(34.f + FortRng.FRand() * 14.f, Height - Z);
			float X = -Length * 0.5f - (Row % 2 == 0 ? 0.f : 30.f + FortRng.FRand() * 30.f);
			while (X < Length * 0.5f - 2.f)
			{
				const float BlockLength = 52.f + FortRng.FRand() * 56.f;
				const float X0 = FMath::Max(X, -Length * 0.5f);
				const float X1 = FMath::Min(X + BlockLength, Length * 0.5f);
				if (X1 - X0 > 10.f)
				{
					const float Jitter = FortRng.FRand() * 8.f;
					const float Depth = 16.f + Jitter;
					const float CenterY = FaceY + Sign * (Jitter - 16.f) * 0.5f;
					const FVector Position = Origin + Rotation.RotateVector(FVector((X0 + X1) * 0.5f, CenterY, 0.f)) + FVector(0.f, 0.f, Z + 1.f);
					FortBox(Mesh, FortStone(Z / FMath::Max(Height, 1.f)), Position, Yaw, X1 - X0 - 3.f, Depth, CourseHeight - 3.f);
				}
				X += BlockLength;
			}
			Z += CourseHeight;
			++Row;
		}
	}

	/** Mauerstück von A nach B: dunkler Kern, Mauerwerk auf beiden Seiten, Sockelband. */
	void FortWall(UDynamicMesh* Mesh, const FVector2D& A, const FVector2D& B, float Thickness, float Height)
	{
		const FVector2D Delta = B - A;
		const float Length = Delta.Size();
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
		const FVector2D Middle = (A + B) * 0.5f;
		const FVector Origin(Middle.X, Middle.Y, 0.f);
		FortBox(Mesh, 0, Origin, Yaw, Length, Thickness - 10.f, Height);
		FortCourse(Mesh, Origin, Yaw, Length, Height, Thickness * 0.5f);
		FortCourse(Mesh, Origin, Yaw, Length, Height, -Thickness * 0.5f);
	}

	/** Quader mit Mauerwerk auf allen vier Seiten. */
	void FortMasonryBox(UDynamicMesh* Mesh, const FVector2D& Center, float SizeX, float SizeY, float Height)
	{
		const FVector Base(Center.X, Center.Y, 0.f);
		FortBox(Mesh, 0, Base, 0.f, SizeX - 8.f, SizeY - 8.f, Height);
		FortCourse(Mesh, Base, 0.f, SizeX, Height, SizeY * 0.5f);
		FortCourse(Mesh, Base, 0.f, SizeX, Height, -SizeY * 0.5f);
		FortCourse(Mesh, Base, 90.f, SizeY, Height, -SizeX * 0.5f);
		FortCourse(Mesh, Base, 90.f, SizeY, Height, SizeX * 0.5f);
	}

	/** Rundturm: Kern und Ringe aus Quadern. */
	void FortTower(UDynamicMesh* Mesh, const FVector2D& Center, float Radius, float Height)
	{
		const FVector Base(Center.X, Center.Y, 0.f);
		LAAsset::AppendTube(Mesh, 0, Base, Base + FVector(0.f, 0.f, Height), Radius - 8.f, 14);
		const int32 Around = FMath::CeilToInt(UE_TWO_PI * Radius / 70.f);
		float Z = 0.f;
		int32 Row = 0;
		while (Z < Height - 2.f)
		{
			const float CourseHeight = FMath::Min(34.f + FortRng.FRand() * 14.f, Height - Z);
			for (int32 Index = 0; Index < Around; ++Index)
			{
				const float Angle = UE_TWO_PI * (Index + (Row % 2) * 0.5f) / Around;
				const float Jitter = FortRng.FRand() * 8.f;
				const float Depth = 16.f + Jitter;
				const FVector Position = Base + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * (Radius - 16.f + Depth * 0.5f) + FVector(0.f, 0.f, Z + 1.f);
				FortBox(Mesh, FortStone(Z / Height), Position, FMath::RadiansToDegrees(Angle) + 90.f, UE_TWO_PI * Radius / Around - 3.f, Depth, CourseHeight - 3.f);
			}
			Z += CourseHeight;
			++Row;
		}
	}

	/** Schildkuppel des Feindes: Halbkugel um die Koboldburg. Mittelpunkt und Radius müssen zu LALayout::ShieldCenter/ShieldRadius passen. */
	void BuildShieldDome(UDynamicMesh* Mesh)
	{
		Prim::AppendSphereLatLong(Mesh, LAAsset::WithMaterial(0), FTransform(FVector(LALayout::ShieldCenterX, 0.0, 0.0)), float(LALayout::ShieldRadius), 72, 40);
	}

	/**
	 * Die Koboldburg im Osten: schwarzer Stein mit violetten DÃ¤chern und grÃ¼nem Leuchten (GegenstÃ¼ck zur Menschenburg).
	 * Mauerring mit einem Tor nach Westen (dort treten die Kobolde heraus), SchÃ¤del am Torbogen, vier EcktÃ¼rme mit Stachelhelmen,
	 * in der Mitte der Thronturm mit der Statue des KoboldkÃ¶nigs, HÃ¼tten, Lagerfeuer. Weltkoordinaten, der Actor liegt im Ursprung.
	 * 0 = schwarzer Stein, 1 = Dach (violett), 2 = grÃ¼nes Leuchten, 3 = Knochen, 4 = Holz, 5 = Koboldhaut, 6 = Gold, 7 = Fahnentuch.
	 */
	void BuildEnemyFort(UDynamicMesh* Mesh)
	{
		auto Box = [Mesh](int32 Material, double Cx, double Cy, double Z, double Sx, double Sy, double Height)
		{
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(Material), FTransform(FVector(Cx, Cy, Z)), Sx, Sy, Height, 0, 0, 0,
				EGeometryScriptPrimitiveOriginMode::Base);
		};
		auto Blob = [Mesh](int32 Material, const FVector& Center, const FVector& Radii, const FQuat& Rotation = FQuat::Identity)
		{
			LAAsset::AppendEllipsoid(Mesh, Material, Center, Radii, Rotation, 12);
		};
		const double X0 = 2800.0;
		const double X1 = 4700.0;
		const double Y1 = 1450.0;
		const double Wall = 100.0;
		const double WallHeight = 340.0;

		// Hofboden und Mauern (TorlÃ¼cke im Westen bei y -330..330), Sockel und Strebepfeiler
		Box(4, (X0 + X1) * 0.5, 0.0, 0.0, X1 - X0, Y1 * 2.0, 6.0);   // Hofboden aus Holz: heller als der schwarze Stein
		FortWall(Mesh, FVector2D(X0, -Y1), FVector2D(X1, -Y1), Wall, WallHeight);
		FortWall(Mesh, FVector2D(X0, Y1), FVector2D(X1, Y1), Wall, WallHeight);
		FortWall(Mesh, FVector2D(X1, -Y1), FVector2D(X1, Y1), Wall, WallHeight);
		FortWall(Mesh, FVector2D(X0, -Y1), FVector2D(X0, -330.0), Wall, WallHeight);
		FortWall(Mesh, FVector2D(X0, 330.0), FVector2D(X0, Y1), Wall, WallHeight);
		for (double X = X0 + 240.0; X < X1 - 100.0; X += 420.0)
		{
			for (const double Y : { -Y1, Y1 })
			{
				FortMasonryBox(Mesh, FVector2D(X, Y), 70.f, float(Wall) + 60.f, float(WallHeight) + 40.f);
			}
		}
		// Zinnen auf allen Mauern (Steinwechsel schwarz/blaugrau), jede zweite trägt eine Knochenspitze; Lücken am Tor und vor den Ecktürmen
		auto Merlon = [&](double Cx, double Cy, bool bAlongX, int32 Number)
		{
			const double Along = 70.0;
			const double Across = Wall * 0.8;
			Box(Number % 3 == 0 ? 8 : 0, Cx, Cy, WallHeight, bAlongX ? Along : Across, bAlongX ? Across : Along, 55.0);
			if (Number % 2 == 0)
			{
				Cone(Mesh, 3, FVector(Cx, Cy, WallHeight + 55.0), 15.f, 1.5f, 85.f, 5);
			}
		};
		int32 MerlonNumber = 0;
		for (double X = X0 + 230.0; X < X1 - 200.0; X += 140.0, ++MerlonNumber)
		{
			Merlon(X, -Y1, true, MerlonNumber);
			Merlon(X, Y1, true, MerlonNumber + 1);
		}
		for (double Y = -Y1 + 230.0; Y < Y1 - 200.0; Y += 140.0, ++MerlonNumber)
		{
			Merlon(X1, Y, false, MerlonNumber);
			if (FMath::Abs(Y) > 480.0)
			{
				Merlon(X0, Y, false, MerlonNumber + 1);
			}
		}

		// Gepflasterter Weg vom Tor zum Thronturm (flach, damit die Kobolde darüber laufen), dazu Stufen und Tür des Turms
		{
			FRandomStream PathRandom(31);
			int32 Row = 0;
			for (double X = X0 + 130.0; X < 3680.0; X += 110.0, ++Row)
			{
				for (int32 Lane = -2; Lane <= 2; ++Lane)
				{
					const double Jitter = PathRandom.FRandRange(-8.0, 8.0);
					Box((Row + Lane) % 3 == 0 ? 0 : 8, X + Jitter + (Lane % 2 ? 22.0 : 0.0), Lane * 78.0 + PathRandom.FRandRange(-5.0, 5.0), 6.0, 96.0, 70.0, 3.0 + PathRandom.FRand());
				}
			}
		}
		// Treppe und Tor des Thronturms (Westseite)
		Box(8, 3640.0, 0.0, 0.0, 70.0, 260.0, 22.0);
		Box(0, 3600.0, 0.0, 0.0, 60.0, 230.0, 44.0);
		Box(4, 3678.0, 0.0, 22.0, 6.0, 120.0, 190.0);                 // Holztür
		Box(3, 3676.0, 0.0, 212.0, 10.0, 140.0, 14.0);                // Knochenbogen darüber
		Box(3, 3676.0, -66.0, 22.0, 10.0, 12.0, 192.0);
		Box(3, 3676.0, 66.0, 22.0, 10.0, 12.0, 192.0);

		// Fackeln und Banner an den Innenseiten der Seitenmauern
		for (double X = X0 + 360.0; X < X1 - 250.0; X += 420.0)
		{
			for (const double Side : { -1.0, 1.0 })
			{
				const double Face = Side * (Y1 - Wall * 0.5 - 14.0);
				LAAsset::AppendTube(Mesh, 4, FVector(X, Face, 0.f), FVector(X, Face, 210.f), 7.f, 6);
				Blob(2, FVector(X, Face, 232.f), FVector(18.f, 18.f, 24.f));
				if (X + 210.0 > X1 - 260.0)
				{
					continue;
				}
				Box(7, X + 210.0, Side * (Y1 - Wall * 0.5 - 6.0), 120.0, 80.0, 6.0, 170.0);          // Banner
				Box(6, X + 210.0, Side * (Y1 - Wall * 0.5 - 9.0), 276.0, 100.0, 5.0, 8.0);            // goldene Stange
				Blob(3, FVector(X + 210.0, Side * (Y1 - Wall * 0.5 - 12.0), 200.f), FVector(10.f, 4.f, 12.f));   // Schädel auf dem Banner
			}
		}
		// Fässer und Kisten bei den Hütten
		for (const double Y : { -800.0, 800.0 })
		{
			for (int32 Barrel = 0; Barrel < 3; ++Barrel)
			{
				const double Bx = 3720.0 + Barrel * 46.0;
				const double By = Y + (Y < 0.0 ? -170.0 : 170.0) + (Barrel % 2) * 26.0;
				LAAsset::AppendTube(Mesh, 4, FVector(Bx, By, 6.f), FVector(Bx, By, 80.f), 20.f, 10);
				LAAsset::AppendTube(Mesh, 0, FVector(Bx, By, 22.f), FVector(Bx, By, 28.f), 21.5f, 10);
				LAAsset::AppendTube(Mesh, 0, FVector(Bx, By, 58.f), FVector(Bx, By, 64.f), 21.5f, 10);
			}
			Box(4, 3920.0, Y + (Y < 0.0 ? -150.0 : 150.0), 6.0, 60.0, 60.0, 50.0);
			Box(4, 3926.0, Y + (Y < 0.0 ? -150.0 : 150.0), 56.0, 44.0, 44.0, 40.0);
		}

		// EcktÃ¼rme mit Stachelhelm, Leuchtfenster und Fahne
		for (const FVector2D& Corner : { FVector2D(X0, -Y1), FVector2D(X0, Y1), FVector2D(X1, -Y1), FVector2D(X1, Y1) })
		{
			FortTower(Mesh, Corner, 150.f, 520.f);
			LAAsset::AppendTube(Mesh, 0, FVector(Corner.X, Corner.Y, 330.f), FVector(Corner.X, Corner.Y, 352.f), 160.f, 10);
			Cone(Mesh, 1, FVector(Corner.X, Corner.Y, 520.f), 195.f, 6.f, 360.f, 10);
			for (int32 Spike = 0; Spike < 6; ++Spike)
			{
				const float Angle = UE_TWO_PI * Spike / 6.f;
				Cone(Mesh, 3, FVector(Corner.X + FMath::Cos(Angle) * 170.f, Corner.Y + FMath::Sin(Angle) * 170.f, 515.f), 20.f, 1.f, 90.f, 5);
			}
			const double Face = Corner.X < 3500.0 ? -1.0 : 1.0;
			Box(2, Corner.X + Face * 148.0, Corner.Y, 400.0, 14.0, 44.0, 70.0);
			Box(4, Corner.X, Corner.Y, 880.0, 8.0, 8.0, 160.0);   // Fahnenstange
			Box(7, Corner.X + 30.0, Corner.Y, 920.0, 60.0, 8.0, 100.0);
		}

		// Torbogen nach Westen: Pfeiler mit HÃ¶rnern und grÃ¼nen Fackeln, Sturz mit SchÃ¤del und ZÃ¤hnen
		for (const double Y : { -380.0, 380.0 })
		{
			FortMasonryBox(Mesh, FVector2D(X0, Y), 150.f, 130.f, 470.f);
			LAAsset::AppendEllipsoid(Mesh, 2, FVector(X0 - 90.0, Y * 0.8, 250.0), FVector(20.f, 20.f, 30.f), FQuat::Identity, 10);
			Cone(Mesh, 3, FVector(X0, Y, 470.f), 34.f, 2.f, 130.f, 6);
		}
		Box(0, X0, 0.0, 380.0, 170.0, 920.0, 100.0);
		Blob(3, FVector(X0 - 92.f, 0.f, 520.f), FVector(32.f, 42.f, 36.f));                      // Schädel über dem Tor
		Blob(0, FVector(X0 - 118.f, -15.f, 528.f), FVector(7.f, 11.f, 11.f));
		Blob(0, FVector(X0 - 118.f, 15.f, 528.f), FVector(7.f, 11.f, 11.f));
		Blob(2, FVector(X0 - 124.f, -15.f, 528.f), FVector(3.f, 5.f, 5.f));
		Blob(2, FVector(X0 - 124.f, 15.f, 528.f), FVector(3.f, 5.f, 5.f));
		Blob(0, FVector(X0 - 122.f, 0.f, 504.f), FVector(4.f, 5.f, 6.f));                       // Nasenloch
		for (const double Side : { -1.0, 1.0 })
		{
			Prim::AppendCone(Mesh, LAAsset::WithMaterial(3), FTransform(FRotator(0.f, 0.f, 58.f * Side), FVector(X0 - 80.0, 52.0 * Side, 540.0)),
				16.f, 1.5f, 105.f, 6, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		}
		// SchÃ¤delpfÃ¤hle vor dem Tor
		for (const double Y : { -520.0, 520.0 })
		{
			LAAsset::AppendTube(Mesh, 4, FVector(X0 - 220.0, Y, 0.f), FVector(X0 - 220.0, Y, 260.f), 9.f, 6);
			Blob(3, FVector(X0 - 220.f, Y, 290.f), FVector(26.f, 22.f, 28.f));
			Blob(2, FVector(X0 - 244.f, Y - 8.f, 296.f), FVector(4.f, 6.f, 6.f));
			Blob(2, FVector(X0 - 244.f, Y + 8.f, 296.f), FVector(4.f, 6.f, 6.f));
		}

		// Thronturm in der Mitte: Wehrplattform mit Stachelzinnen und der Statue des KoboldkÃ¶nigs
		const double Kx = 4000.0;
		FortMasonryBox(Mesh, FVector2D(Kx, 0.0), 640.f, 640.f, 560.f);
		Box(0, Kx, 0.0, 250.0, 700.0, 700.0, 30.0);
		Box(0, Kx, 0.0, 560.0, 720.0, 720.0, 50.0);
		for (double Along = -300.0; Along <= 300.0; Along += 100.0)
		{
			Box(0, Kx + Along, -350.0, 610.0, 70.0, 40.0, 70.0);
			Box(0, Kx + Along, 350.0, 610.0, 70.0, 40.0, 70.0);
			Box(0, Kx - 350.0, Along, 610.0, 40.0, 70.0, 70.0);
			Box(0, Kx + 350.0, Along, 610.0, 40.0, 70.0, 70.0);
		}
		for (const double Sx : { -340.0, 340.0 })
		{
			for (const double Sy : { -340.0, 340.0 })
			{
				Cone(Mesh, 3, FVector(Kx + Sx, Sy, 680.f), 36.f, 2.f, 220.f, 6);
			}
		}
		for (const double Y : { -170.0, 0.0, 170.0 })
		{
			Box(2, Kx - 322.0, Y, 270.0, 16.0, 70.0, 140.0);
		}
		// KoboldkÃ¶nig (Statue): Oval als KÃ¶rper, Rock, runder Kopf, Glubschaugen, groÃŸe Ohren, goldene Krone
		const FVector King(Kx, 0.f, 610.f);
		Blob(5, King + FVector(0.f, 0.f, 130.f), FVector(70.f, 66.f, 100.f));
		Prim::AppendCone(Mesh, LAAsset::WithMaterial(7), FTransform(King + FVector(0.f, 0.f, 6.f)), 120.f, 62.f, 130.f, 12, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		Blob(5, King + FVector(0.f, 0.f, 320.f), FVector(100.f, 100.f, 100.f));
		for (const double Side : { -1.0, 1.0 })
		{
			Blob(3, King + FVector(-70.f, 48.f * Side, 340.f), FVector(36.f, 36.f, 38.f));
			Blob(0, King + FVector(-100.f, 40.f * Side, 338.f), FVector(13.f, 13.f, 14.f));
			Prim::AppendCone(Mesh, LAAsset::WithMaterial(5), FTransform(FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-78.f * Side)) , King + FVector(0.f, 90.f * Side, 330.f), FVector(0.26f, 1.f, 1.f)),
				52.f, 1.5f, 190.f, 12, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
			// Arme: Schulter, Ellbogen seitlich unten, Hände ruhen vorn auf den Knien
			LAAsset::AppendTube(Mesh, 5, King + FVector(0.f, 62.f * Side, 200.f), King + FVector(-20.f, 100.f * Side, 130.f), 14.f, 8);
			LAAsset::AppendTube(Mesh, 5, King + FVector(-20.f, 100.f * Side, 130.f), King + FVector(-95.f, 70.f * Side, 95.f), 13.f, 8);
			Blob(5, King + FVector(-100.f, 68.f * Side, 92.f), FVector(20.f, 18.f, 18.f));
		}
		Blob(0, King + FVector(-98.f, 0.f, 290.f), FVector(8.f, 36.f, 4.f));   // Mund
		LAAsset::AppendTube(Mesh, 6, King + FVector(0.f, 0.f, 400.f), King + FVector(0.f, 0.f, 440.f), 82.f, 12);
		for (int32 Spike = 0; Spike < 7; ++Spike)
		{
			const float Angle = UE_TWO_PI * Spike / 7.f;
			Cone(Mesh, 6, King + FVector(FMath::Cos(Angle) * 74.f, FMath::Sin(Angle) * 74.f, 440.f), 14.f, 1.f, Spike % 2 ? 60.f : 85.f, 5);
		}

		// Lagerfeuer mit grÃ¼nem Feuer, zwei KoboldhÃ¼tten, Beutehaufen
		for (int32 Log = 0; Log < 5; ++Log)
		{
			const float Angle = UE_TWO_PI * Log / 5.f;
			LAAsset::AppendTube(Mesh, 4, FVector(3350.f + FMath::Cos(Angle) * 90.f, FMath::Sin(Angle) * 90.f, 14.f), FVector(3350.f, 0.f, 50.f), 12.f, 6);
		}
		Cone(Mesh, 2, FVector(3350.f, 0.f, 20.f), 55.f, 4.f, 170.f, 8);
		for (int32 Stone = 0; Stone < 9; ++Stone)
		{
			const float Angle = UE_TWO_PI * Stone / 9.f;
			Blob(0, FVector(3350.f + FMath::Cos(Angle) * 130.f, FMath::Sin(Angle) * 130.f, 12.f), FVector(24.f, 22.f, 14.f));
		}
		for (const double Y : { -800.0, 800.0 })
		{
			Box(4, 3500.0, Y, 0.0, 280.0, 260.0, 190.0);
			Cone(Mesh, 1, FVector(3500.f, Y, 190.f), 230.f, 6.f, 190.f, 4);
			// Tür (dunkles Holz in Knochenrahmen mit Griff), Leuchtfenster an den Seiten, Fensterläden, Schädel auf dem Dachfirst
			Box(3, 3500.0 - 141.0, Y, 0.0, 8.0, 84.0, 96.0);
			Box(0, 3500.0 - 145.0, Y, 0.0, 8.0, 64.0, 82.0);
			Blob(6, FVector(3500.f - 151.f, Y + 18.f, 40.f), FVector(3.f, 3.f, 3.f));
			for (const double Face : { -1.0, 1.0 })
			{
				Box(2, 3500.0, Y + Face * 131.0, 100.0, 46.0, 6.0, 40.0);
				Box(3, 3500.0, Y + Face * 134.0, 94.0, 60.0, 4.0, 6.0);
				Box(3, 3500.0, Y + Face * 134.0, 146.0, 60.0, 4.0, 6.0);
			}
			Blob(3, FVector(3500.f, Y, 380.f), FVector(20.f, 18.f, 22.f));
			Blob(2, FVector(3500.f - 14.f, Y - 8.f, 386.f), FVector(3.f, 4.f, 4.f));
			Blob(2, FVector(3500.f - 14.f, Y + 8.f, 386.f), FVector(3.f, 4.f, 4.f));
		}
		// Waffenständer an der Westmauer, Kessel mit grünem Sud, Knochenhaufen und Schädelpfähle entlang des Wegs
		for (const double Y : { -640.0, 640.0 })
		{
			for (const double Side : { -1.0, 1.0 })
			{
				LAAsset::AppendTube(Mesh, 4, FVector(3000.f, Y + Side * 70.f, 6.f), FVector(3000.f, Y + Side * 70.f, 130.f), 6.f, 6);
			}
			Box(4, 3000.0, Y, 96.0, 12.0, 160.0, 10.0);
			Box(4, 3000.0, Y, 46.0, 12.0, 160.0, 10.0);
			for (int32 Spear = 0; Spear < 5; ++Spear)
			{
				const double Sy = Y - 56.0 + Spear * 28.0;
				LAAsset::AppendTube(Mesh, 4, FVector(3004.f, Sy, 8.f), FVector(3012.f, Sy, 150.f), 2.5f, 5);
				Cone(Mesh, 3, FVector(3012.f, Sy, 150.f), 5.f, 0.5f, 26.f, 5);
			}
		}
		Blob(0, FVector(4360.f, 620.f, 56.f), FVector(70.f, 70.f, 52.f));
		Blob(2, FVector(4360.f, 620.f, 100.f), FVector(52.f, 52.f, 5.f));
		for (int32 Leg = 0; Leg < 3; ++Leg)
		{
			const float Angle = UE_TWO_PI * Leg / 3.f + 0.4f;
			LAAsset::AppendTube(Mesh, 0, FVector(4360.f + FMath::Cos(Angle) * 52.f, 620.f + FMath::Sin(Angle) * 52.f, 6.f), FVector(4360.f + FMath::Cos(Angle) * 40.f, 620.f + FMath::Sin(Angle) * 40.f, 36.f), 7.f, 6);
		}
		for (int32 Bone = 0; Bone < 7; ++Bone)
		{
			const float Angle = Bone * 1.7f;
			Blob(3, FVector(4350.f + FMath::Cos(Angle) * 34.f, -420.f + FMath::Sin(Angle) * 30.f, 14.f + Bone * 4.f), FVector(22.f, 8.f, 8.f), FQuat(FVector::ZAxisVector, Angle));
		}
		Blob(3, FVector(4350.f, -420.f, 46.f), FVector(20.f, 18.f, 22.f));
		for (double X = 3250.0; X < 3700.0; X += 210.0)
		{
			for (const double Side : { -1.0, 1.0 })
			{
				LAAsset::AppendTube(Mesh, 4, FVector(X, Side * 250.0, 6.f), FVector(X, Side * 250.0, 140.f), 5.f, 6);
				Blob(3, FVector(X, Side * 250.0, 158.f), FVector(15.f, 13.f, 16.f));
				Blob(2, FVector(X - 11.f, Side * 250.0 - 5.f, 162.f), FVector(2.5f, 3.5f, 3.5f));
				Blob(2, FVector(X - 11.f, Side * 250.0 + 5.f, 162.f), FVector(2.5f, 3.5f, 3.5f));
			}
		}
		Blob(6, FVector(4300.f, -900.f, 28.f), FVector(70.f, 60.f, 28.f));
		Blob(6, FVector(4340.f, -820.f, 20.f), FVector(40.f, 36.f, 18.f));

		// Die Burg ist in Koordinaten um x = 3000 entworfen und steht im Level 3200 weiter westlich (Layout 7.15)
		Mesh->EditMesh([](UE::Geometry::FDynamicMesh3& Dynamic)
		{
			for (const int32 VertexId : Dynamic.VertexIndicesItr())
			{
				FVector3d Position = Dynamic.GetVertex(VertexId);
				Position.X -= 3200.0;
				Dynamic.SetVertex(VertexId, Position);
			}
		});
	}

	/** Furt: flache Trittsteine quer durch das Wasser (Weg lÃ¤uft in x-Richtung, Mitte im Ursprung). 0 = Stein. */
	void BuildFord(UDynamicMesh* Mesh)
	{
		FRandomStream Random(11);
		for (int32 Index = 0; Index < 7; ++Index)
		{
			const float X = -480.f + 160.f * Index;
			const float Y = (Index % 2 ? 55.f : -55.f) + Random.FRandRange(-20.f, 20.f);
			LAAsset::AppendEllipsoid(Mesh, 0, FVector(X, Y, -14.f), FVector(78.f, 62.f, 22.f), FQuat(FVector::ZAxisVector, Random.FRandRange(0.f, 3.14f)), 8);
		}
		for (int32 Index = 0; Index < 3; ++Index)
		{
			LAAsset::AppendEllipsoid(Mesh, 0, FVector(-380.f + 380.f * Index, Index % 2 ? -190.f : 190.f, -20.f), FVector(40.f, 34.f, 18.f), FQuat::Identity, 8);
		}
	}


	// ----------------------------------------------------------------------------------------------- Mauerwerk der Ruine
	FRandomStream RuinRng(99);

	/** 0 = Ruinenstein, 5 = dunkler Stein, 4 = Moos (unten häufiger). */
	int32 RuinSlot(float Height01)
	{
		const float R = RuinRng.FRand();
		if (R < (1.f - Height01) * 0.3f)
		{
			return 4;
		}
		return R < 0.55f ? 0 : (R < 0.85f ? 5 : 0);
	}

	/** Ruinenmauer von A nach B (Weltpunkte): Schichten aus Quadern, oben bröckelt es (fehlende Steine). */
	void RuinWall(UDynamicMesh* Mesh, const FVector2D& A, const FVector2D& B, float Thickness, float Height)
	{
		const FVector2D Delta = B - A;
		const float Length = Delta.Size();
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
		const FRotator Rotation(0.f, Yaw, 0.f);
		const FVector2D Middle = (A + B) * 0.5f;
		auto GroundAt = [](double X, double Y) { return float(LATerrain::Height(X, Y)); };
		for (const float Face : { -1.f, 1.f })
		{
			float Z = 0.f;
			int32 Row = 0;
			while (Z < Height - 2.f)
			{
				const float CourseHeight = FMath::Min(34.f + RuinRng.FRand() * 14.f, Height - Z);
				const float Top = Z / FMath::Max(Height, 1.f);
				float X = -Length * 0.5f - (Row % 2 == 0 ? 0.f : 28.f + RuinRng.FRand() * 25.f);
				while (X < Length * 0.5f - 2.f)
				{
					const float BlockLength = 50.f + RuinRng.FRand() * 56.f;
					const float X0 = FMath::Max(X, -Length * 0.5f);
					const float X1 = FMath::Min(X + BlockLength, Length * 0.5f);
					const bool bBroken = Top > 0.55f && RuinRng.FRand() < (Top - 0.45f) * 1.5f;   // oben fehlen Steine
					if (X1 - X0 > 10.f && !bBroken)
					{
						const float Jitter = RuinRng.FRand() * 8.f;
						const float Depth = 16.f + Jitter;
						const FVector Offset = Rotation.RotateVector(FVector((X0 + X1) * 0.5f, Face * (Thickness * 0.5f + (Jitter - 16.f) * 0.5f), 0.f));
						const FVector Base(Middle.X + Offset.X, Middle.Y + Offset.Y, GroundAt(Middle.X + Offset.X, Middle.Y + Offset.Y) - 10.f + Z);
						Prim::AppendBox(Mesh, LAAsset::WithMaterial(RuinSlot(Top)), FTransform(FRotator(0.f, Yaw, 0.f), Base), X1 - X0 - 3.f, Depth, CourseHeight - 3.f, 0, 0, 0,
							EGeometryScriptPrimitiveOriginMode::Base);
					}
					X += BlockLength;
				}
				Z += CourseHeight;
				++Row;
			}
		}
		// Kern, niedriger als die Außenseiten, damit kein Loch klafft
		const FVector CoreBase(Middle.X, Middle.Y, GroundAt(Middle.X, Middle.Y) - 10.f);
		Prim::AppendBox(Mesh, LAAsset::WithMaterial(5), FTransform(Rotation, CoreBase), Length, Thickness - 8.f, Height * 0.55f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Base);
	}

	/** Menhir: fünf übereinander gesetzte, nach oben schmaler werdende und leicht versetzte Blöcke, Spitze, Moos am Fuß, optional Runen. */
	void Menhir(UDynamicMesh* Mesh, const FVector& Base, float Yaw, float Height, float Width, float Depth, bool bRunes)
	{
		const FRotator Rotation(0.f, Yaw, 0.f);
		float Lean = 0.f;
		for (int32 Piece = 0; Piece < 5; ++Piece)
		{
			const float T = float(Piece) / 5.f;
			const float PieceHeight = Height * 0.17f;
			const float PieceWidth = Width * (1.f - 0.3f * T);
			Lean += RuinRng.FRandRange(-6.f, 6.f);
			const FVector Position = Base + Rotation.RotateVector(FVector(0.f, Lean, 0.f)) + FVector(0.f, 0.f, Height * 0.17f * Piece);
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(Piece % 2 == 0 ? 0 : 5), FTransform(FRotator(0.f, Yaw + RuinRng.FRandRange(-4.f, 4.f), 0.f), Position),
				Depth * (1.f - 0.2f * T), PieceWidth, PieceHeight + 6.f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Base);
		}
		const FVector Top = Base + Rotation.RotateVector(FVector(0.f, Lean, 0.f)) + FVector(0.f, 0.f, Height * 0.85f);
		Prim::AppendCone(Mesh, LAAsset::WithMaterial(5), FTransform(FRotator(0.f, Yaw + 45.f, 0.f), Top), Width * 0.62f, Width * 0.08f, Height * 0.2f, 4, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		Prim::AppendBox(Mesh, LAAsset::WithMaterial(4), FTransform(FRotator(0.f, Yaw, 0.f), Base - FVector(0.f, 0.f, 4.f)), Depth + 10.f, Width + 10.f, Height * 0.14f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Base);
		if (bRunes)
		{
			for (int32 Rune = 0; Rune < 3; ++Rune)
			{
				const FVector Position = Base + Rotation.RotateVector(FVector(-Depth * 0.5f - 1.f, (Rune - 1) * Width * 0.22f, 0.f)) + FVector(0.f, 0.f, Height * (0.34f + 0.08f * Rune));
				Prim::AppendBox(Mesh, LAAsset::WithMaterial(3), FTransform(FRotator(0.f, Yaw, 0.f), Position), 3.f, 5.f, 26.f + 6.f * (Rune % 2), 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Base);
			}
		}
	}

	/** Kannelierte Säule mit Sockel, Wulst und Kapitell; gebrochene Säulen enden schräg. */
	void RuinColumn(UDynamicMesh* Mesh, const FVector& Base, float Height, bool bBroken)
	{
		Prim::AppendBox(Mesh, LAAsset::WithMaterial(5), FTransform(FRotator(0.f, RuinRng.FRand() * 30.f, 0.f), Base - FVector(0.f, 0.f, 6.f)), 120.f, 120.f, 30.f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Base);
		LAAsset::AppendTube(Mesh, 0, Base + FVector(0.f, 0.f, 20.f), Base + FVector(0.f, 0.f, Height), 44.f, 14);
		LAAsset::AppendTube(Mesh, 5, Base + FVector(0.f, 0.f, 20.f), Base + FVector(0.f, 0.f, 44.f), 52.f, 14);
		if (bBroken)
		{
			Prim::AppendCone(Mesh, LAAsset::WithMaterial(0), FTransform(FRotator(14.f, RuinRng.FRand() * 360.f, 0.f), Base + FVector(0.f, 0.f, Height - 6.f)), 40.f, 14.f, 36.f, 7, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		}
		else
		{
			LAAsset::AppendTube(Mesh, 5, Base + FVector(0.f, 0.f, Height - 6.f), Base + FVector(0.f, 0.f, Height + 8.f), 55.f, 14);
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(0), FTransform(Base + FVector(0.f, 0.f, Height + 8.f)), 128.f, 128.f, 28.f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Base);
		}
		LAAsset::AppendEllipsoid(Mesh, 4, Base + FVector(0.f, 0.f, 22.f), FVector(54.f, 54.f, 10.f), FQuat::Identity, 8);   // Moos am Fuß
	}

	/**
	 * Landmarken (Weltkoordinaten, Actor im Ursprung): die alte Ruine auf dem HÃ¼gel sÃ¼dlich des HÃ¼gelwegs, der Steinkreis
	 * an den Wegen (Turm-Platz) und der Lagerfeuer-Posten der Kobolde. 0 = Ruinenstein, 1 = Holz, 2 = Zeltstoff, 3 = grÃ¼nes Feuer.
	 */
	void BuildLandmarks(UDynamicMesh* Mesh)
	{
		auto Ground = [](double X, double Y) { return float(LATerrain::Height(X, Y)); };
		auto Box = [&](int32 Material, double X, double Y, double Yaw, double Sx, double Sy, double Height, double Lift = 0.0)
		{
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(Material), FTransform(FRotator(0.f, float(Yaw), 0.f), FVector(X, Y, Ground(X, Y) + Lift - 10.f)),
				Sx, Sy, Height, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Base);
		};
		FRandomStream Random(23);

		// Ruine: Mauerreste aus Einzelsteinen (oben bröckelnd), kannelierte Säulen, Bogen aus zwei Pfeilern, umgestürzte Säule, Geröll
		const double Rx = LATerrain::RuinHillX;
		const double Ry = LATerrain::RuinHillY;
		RuinWall(Mesh, FVector2D(Rx - 330.0, Ry + 330.0), FVector2D(Rx + 330.0, Ry + 330.0), 90.f, 260.f);
		RuinWall(Mesh, FVector2D(Rx - 190.0, Ry + 330.0), FVector2D(Rx + 20.0, Ry + 330.0), 104.f, 340.f);
		RuinWall(Mesh, FVector2D(Rx - 320.0, Ry - 150.0), FVector2D(Rx - 320.0, Ry + 330.0), 90.f, 190.f);
		RuinWall(Mesh, FVector2D(Rx + 320.0, Ry - 90.0), FVector2D(Rx + 320.0, Ry + 330.0), 90.f, 120.f);
		int32 ColumnIndex = 0;
		for (const FVector2D& Column : { FVector2D(-220.0, -250.0), FVector2D(200.0, -280.0), FVector2D(-40.0, 40.0), FVector2D(380.0, 300.0) })
		{
			const float ColumnHeight = Random.FRandRange(170.f, 380.f);
			const float X = float(Rx + Column.X);
			const float Y = float(Ry + Column.Y);
			RuinColumn(Mesh, FVector(X, Y, Ground(X, Y) - 10.f), ColumnHeight, ColumnIndex++ % 2 == 1);
		}
		// Bogen: zwei Pfeiler aus Mauerwerk mit schief liegendem, gebrochenem Sturz
		RuinWall(Mesh, FVector2D(Rx - 520.0, Ry - 120.0), FVector2D(Rx - 440.0, Ry - 120.0), 90.f, 330.f);
		RuinWall(Mesh, FVector2D(Rx - 520.0, Ry - 460.0), FVector2D(Rx - 440.0, Ry - 460.0), 90.f, 280.f);
		for (int32 Part = 0; Part < 3; ++Part)
		{
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(Part == 1 ? 5 : 0), FTransform(FRotator(0.f, 90.f + Part * 3.f, 9.f + Part * 2.f),
				FVector(Rx - 480.0, Ry - 190.0 - Part * 110.0, Ground(Rx - 480.0, Ry - 290.0) + 305.f)), 100.f, 108.f, 60.f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Center);
		}
		LAAsset::AppendTube(Mesh, 0, FVector(Rx + 100.0, Ry - 420.0, Ground(Rx + 100.0, Ry - 420.0) + 30.f), FVector(Rx + 330.0, Ry - 380.0, Ground(Rx + 330.0, Ry - 380.0) + 26.f), 44.f, 14);
		for (int32 Rubble = 0; Rubble < 22; ++Rubble)
		{
			const double X = Rx + Random.FRandRange(-540.f, 540.f);
			const double Y = Ry + Random.FRandRange(-540.f, 540.f);
			const float Size = Random.FRandRange(18.f, 56.f);
			LAAsset::AppendEllipsoid(Mesh, Rubble % 3 == 0 ? 4 : (Rubble % 3 == 1 ? 5 : 0), FVector(X, Y, Ground(X, Y) + Size * 0.2f), FVector(Size, Size * 0.8f, Size * 0.5f), FQuat(FVector::ZAxisVector, Random.FRandRange(0.f, 3.14f)), 7);
		}

		// Steinkreis (Turm-Platz): neun Menhire um eine gestufte Altarplatte, drei davon mit leuchtenden Runen
		const double Cx = -4300.0;
		const double Cy = -900.0;
		LAAsset::AppendTube(Mesh, 5, FVector(Cx, Cy, Ground(Cx, Cy) - 10.f), FVector(Cx, Cy, Ground(Cx, Cy) + 18.f), 150.f, 16);
		LAAsset::AppendTube(Mesh, 0, FVector(Cx, Cy, Ground(Cx, Cy) - 10.f), FVector(Cx, Cy, Ground(Cx, Cy) + 34.f), 110.f, 16);
		LAAsset::AppendTube(Mesh, 3, FVector(Cx, Cy, Ground(Cx, Cy) + 33.f), FVector(Cx, Cy, Ground(Cx, Cy) + 36.f), 36.f, 12);   // glimmernder Kern
		for (int32 Stone = 0; Stone < 9; ++Stone)
		{
			const float Angle = UE_TWO_PI * Stone / 9.f;
			const double X = Cx + FMath::Cos(Angle) * 380.0;
			const double Y = Cy + FMath::Sin(Angle) * 380.0;
			Menhir(Mesh, FVector(X, Y, Ground(X, Y) - 10.f), FMath::RadiansToDegrees(Angle) + 90.f, Random.FRandRange(200.f, 320.f), Random.FRandRange(110.f, 150.f), Random.FRandRange(60.f, 85.f), Stone % 3 == 0);
		}

		// Lagerfeuer-Posten der Kobolde: grÃ¼nes Feuer, zwei Zelte, Kisten und Stacheln
		const double Fx = -150.0;   // östlich der äußeren Wege (Architektur 8.26)
		const double Fy = 3350.0;
		for (int32 Log = 0; Log < 5; ++Log)
		{
			const float Angle = UE_TWO_PI * Log / 5.f;
			LAAsset::AppendTube(Mesh, 1, FVector(Fx + FMath::Cos(Angle) * 80.f, Fy + FMath::Sin(Angle) * 80.f, Ground(Fx, Fy) + 10.f), FVector(Fx, Fy, Ground(Fx, Fy) + 44.f), 11.f, 6);
		}
		Prim::AppendCone(Mesh, LAAsset::WithMaterial(3), FTransform(FVector(Fx, Fy, Ground(Fx, Fy) + 14.f)), 48.f, 3.f, 150.f, 8, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		for (const FVector2D& Tent : { FVector2D(Fx - 420.0, Fy + 160.0), FVector2D(Fx + 80.0, Fy + 440.0) })
		{
			Prim::AppendCone(Mesh, LAAsset::WithMaterial(2), FTransform(FRotator(0.f, 45.f, 0.f), FVector(Tent.X, Tent.Y, Ground(Tent.X, Tent.Y) - 6.f)),
				190.f, 8.f, 210.f, 4, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
			LAAsset::AppendTube(Mesh, 1, FVector(Tent.X, Tent.Y, Ground(Tent.X, Tent.Y) + 200.f), FVector(Tent.X, Tent.Y, Ground(Tent.X, Tent.Y) + 290.f), 5.f, 5);
		}
		Box(1, Fx + 250.0, Fy - 120.0, 20.0, 80.0, 80.0, 80.0);
		Box(1, Fx + 330.0, Fy - 40.0, 50.0, 70.0, 70.0, 70.0);
		for (int32 Stake = 0; Stake < 6; ++Stake)
		{
			const double X = Fx - 200.0 + 110.0 * Stake;
			Cone(Mesh, 1, FVector(X, Fy - 330.0, Ground(X, Fy - 330.0) - 5.f), 14.f, 1.f, 150.f, 5);
		}
	}

	/** GlÃ¼hwÃ¼rmchen: ein kleiner leuchtender KÃ¶rper (Material 0 = Leuchten). */
	void BuildFirefly(UDynamicMesh* Mesh)
	{
		LAAsset::AppendEllipsoid(Mesh, 0, FVector::ZeroVector, FVector(5.f, 5.f, 5.f), FQuat::Identity, 6);
	}

	/**
	 * HolzbrÃ¼cke entlang X (1400 lang, 520 breit): Die Mitte liegt mit Oberkante Z = 16 Ã¼ber dem Fluss, die letzten
	 * 200 Einheiten an jedem Ende senken sich bis auf BodenhÃ¶he, damit Weg und BrÃ¼cke ohne Stufe ineinander Ã¼bergehen.
	 */
	void BuildBridge(UDynamicMesh* Mesh)
	{
		constexpr float HalfLength = 700.f;
		for (int32 Plank = 0; Plank < 35; ++Plank)
		{
			const float X = -HalfLength + 20.f + 40.f * Plank;
			const float Top = 4.f + 12.f * LATerrain::Smooth((HalfLength - FMath::Abs(X)) / 200.0);
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(0), FTransform(FVector(X, 0.f, 0.f)), 38.f, 520.f, Top, 0, 0, 0,
				EGeometryScriptPrimitiveOriginMode::Base);
		}
		for (const float Side : { -1.f, 1.f })
		{
			// Tragbalken nur Ã¼ber dem Wasser, die Enden laufen im Boden aus
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(0), FTransform(FVector(0.f, Side * 180.f, -40.f)), 1000.f, 30.f, 40.f, 0, 0, 0,
				EGeometryScriptPrimitiveOriginMode::Base);
			for (int32 Post = 0; Post < 6; ++Post)
			{
				Prim::AppendBox(Mesh, LAAsset::WithMaterial(0), FTransform(FVector(-475.f + 190.f * Post, Side * 250.f, 16.f)), 14.f, 14.f, 90.f, 0, 0, 0,
					EGeometryScriptPrimitiveOriginMode::Base);
			}
			for (const float Z : { 61.f, 96.f })
			{
				Prim::AppendBox(Mesh, LAAsset::WithMaterial(0), FTransform(FVector(0.f, Side * 250.f, Z)), 1000.f, 10.f, 10.f, 0, 0, 0,
					EGeometryScriptPrimitiveOriginMode::Base);
			}
		}
	}
}

int32 ULABuildWorldCommandlet::Main(const FString& Params)
{
	UMaterial* Bark = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LABark"), FLinearColor(0.2f, 0.12f, 0.08f), 0.9f, 0.f);
	UMaterial* LeafPine = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LALeafPine"), FLinearColor(0.04f, 0.26f, 0.24f), 0.85f, 0.f);
	UMaterial* LeafOak = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LALeafOak"), FLinearColor(0.3f, 0.16f, 0.45f), 0.85f, 0.f);
	UMaterial* MushStem = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAMushStem"), FLinearColor(0.85f, 0.8f, 0.65f), 0.8f, 0.f);
	UMaterial* MushCap = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAMushCap"), FLinearColor(0.75f, 0.15f, 0.55f), 0.5f, 0.f, FLinearColor(1.6f, 0.15f, 1.0f));
	UMaterial* Crystal = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LACrystal"), FLinearColor(0.25f, 0.65f, 1.f), 0.2f, 0.f, FLinearColor(0.3f, 1.2f, 3.0f));
	UMaterial* Rock = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LARock"), FLinearColor(0.38f, 0.4f, 0.48f), 0.95f, 0.f);
	UMaterial* MountainRock = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAMountainRock"), FLinearColor(0.3f, 0.28f, 0.4f), 0.95f, 0.f);
	UMaterial* Snow = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LASnow"), FLinearColor(0.93f, 0.96f, 1.f), 0.7f, 0.f);
	UMaterial* FlowerGreen = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAFlowerStem"), FLinearColor(0.1f, 0.4f, 0.1f), 0.8f, 0.f);
	UMaterial* FlowerCenter = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAFlowerCenter"), FLinearColor(1.f, 0.8f, 0.1f), 0.6f, 0.f, FLinearColor(0.4f, 0.3f, 0.02f));
	UMaterial* FlowerRed = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAFlowerRed"), FLinearColor(0.9f, 0.1f, 0.15f), 0.6f, 0.f, FLinearColor(0.25f, 0.02f, 0.03f));
	UMaterial* FlowerYellow = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAFlowerYellow"), FLinearColor(1.f, 0.85f, 0.15f), 0.6f, 0.f, FLinearColor(0.35f, 0.28f, 0.03f));
	UMaterial* FlowerWhite = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAFlowerWhite"), FLinearColor(0.95f, 0.95f, 0.95f), 0.6f, 0.f, FLinearColor(0.3f, 0.3f, 0.3f));
	UMaterial* FlowerBlue = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAFlowerBlue"), FLinearColor(0.3f, 0.45f, 1.f), 0.6f, 0.f, FLinearColor(0.07f, 0.1f, 0.3f));
	UMaterial* BirdFeather = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LABirdFeather"), FLinearColor(0.2f, 0.26f, 0.42f), 0.8f, 0.f);
	UMaterial* BirdBeak = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LABirdBeak"), FLinearColor(1.f, 0.6f, 0.1f), 0.6f, 0.f);
	UMaterial* BirdBelly = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LABirdBelly"), FLinearColor(0.82f, 0.78f, 0.66f), 0.8f, 0.f);
	UMaterial* BirdEye = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LABirdEye"), FLinearColor(0.f, 0.f, 0.f), 0.4f, 0.f);
	if (BirdFeather)
	{
		BirdFeather->TwoSided = true;   // Flügel und Schwanz sind dünne Tücher
		BirdFeather->PostEditChange();
	}
	UMaterial* RainMat = LAAsset::MakeRainMaterial(WorldFolder, TEXT("M_LARain"));
	UMaterial* RuinMoss = LAAsset::MakeNoiseMaterial(WorldFolder, TEXT("M_LARuinMoss"), FLinearColor(0.1f, 0.2f, 0.07f), FLinearColor(0.24f, 0.4f, 0.12f), 0.95f, 0.05f);
	UMaterial* RuinDark = LAAsset::MakeNoiseMaterial(WorldFolder, TEXT("M_LARuinDark"), FLinearColor(0.09f, 0.1f, 0.09f), FLinearColor(0.24f, 0.25f, 0.22f), 0.95f, 0.04f);
	UMaterial* GrassBlade = LAAsset::MakeNoiseMaterial(WorldFolder, TEXT("M_LAGrassBlade"), FLinearColor(0.12f, 0.36f, 0.07f), FLinearColor(0.38f, 0.66f, 0.14f), 0.9f, 0.08f);
	UMaterial* BushLeaf = LAAsset::MakeNoiseMaterial(WorldFolder, TEXT("M_LABushLeaf"), FLinearColor(0.07f, 0.3f, 0.12f), FLinearColor(0.2f, 0.5f, 0.2f), 0.85f, 0.03f);
	UMaterial* Foam = LAAsset::MakeFlowMaterial(WorldFolder, TEXT("M_LAFoam"), true);
	UMaterial* Water = LAAsset::MakeFlowMaterial(WorldFolder, TEXT("M_LAWater"), false);
	UMaterial* EnemyStone = LAAsset::MakeNoiseMaterial(WorldFolder, TEXT("M_LAEnemyStone"), FLinearColor(0.07f, 0.055f, 0.1f), FLinearColor(0.2f, 0.15f, 0.26f), 0.95f, 0.03f);
	UMaterial* EnemyStone2 = LAAsset::MakeNoiseMaterial(WorldFolder, TEXT("M_LAEnemyStone2"), FLinearColor(0.1f, 0.1f, 0.16f), FLinearColor(0.28f, 0.26f, 0.38f), 0.95f, 0.035f);
	UMaterial* EnemyMoss = LAAsset::MakeNoiseMaterial(WorldFolder, TEXT("M_LAEnemyMoss"), FLinearColor(0.05f, 0.1f, 0.05f), FLinearColor(0.15f, 0.3f, 0.1f), 0.95f, 0.05f);
	UMaterial* ShieldMat = LAAsset::MakeShieldMaterial(WorldFolder, TEXT("M_LAShield"), FLinearColor(0.3f, 1.f, 0.5f));
	UMaterial* EnemyRoof = LAAsset::MakeBandedMaterial(WorldFolder, TEXT("M_LAEnemyRoof"), FLinearColor(0.26f, 0.03f, 0.38f), 0.75f, 0.32f);
	UMaterial* EnemyGlow = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAEnemyGlow"), FLinearColor(0.3f, 1.f, 0.2f), 0.3f, 0.f, FLinearColor(0.4f, 2.2f, 0.3f));
	UMaterial* EnemyBone = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAEnemyBone"), FLinearColor(0.85f, 0.82f, 0.7f), 0.7f, 0.f);
	UMaterial* PathRut = LAAsset::MakeNoiseMaterial(WorldFolder, TEXT("M_LAPathRut"), FLinearColor(0.05f, 0.03f, 0.018f), FLinearColor(0.12f, 0.075f, 0.04f), 1.f, 0.02f);
	UMaterial* EnemySkin = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAEnemySkin"), FLinearColor(0.17f, 0.22f, 0.04f), 0.8f, 0.f);
	UMaterial* EnemyGold = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAEnemyGold"), FLinearColor(1.f, 0.7f, 0.1f), 0.3f, 0.8f, FLinearColor(0.7f, 0.4f, 0.03f));
	UMaterial* EnemyCloth = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAEnemyCloth"), FLinearColor(0.2f, 0.02f, 0.05f), 0.9f, 0.f);
	UMaterial* Firefly = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LAFirefly"), FLinearColor(0.9f, 1.f, 0.4f), 0.4f, 0.f, FLinearColor(2.4f, 3.f, 0.6f));
	UMaterial* RuinStone = LAAsset::MakeNoiseMaterial(WorldFolder, TEXT("M_LARuinStone"), FLinearColor(0.2f, 0.21f, 0.17f), FLinearColor(0.5f, 0.5f, 0.44f), 0.95f, 0.035f);
	UMaterial* BridgeWood = LAAsset::MakeMaterial(WorldFolder, TEXT("M_LABridgeWood"), FLinearColor(0.4f, 0.26f, 0.14f), 0.85f, 0.f);
	for (UMaterial* Material : { BirdBelly, BirdEye, Bark, LeafPine, LeafOak, MushStem, MushCap, Crystal, Rock, MountainRock, Snow, Water, Foam, RuinMoss, RuinDark, GrassBlade, BushLeaf, FlowerGreen, FlowerCenter, FlowerRed, FlowerYellow, FlowerWhite, FlowerBlue, BirdFeather, BirdBeak, RainMat, BridgeWood, PathRut, EnemyStone, EnemyStone2, EnemyMoss, ShieldMat, EnemyRoof, EnemyGlow, EnemyBone, EnemySkin, EnemyGold, EnemyCloth, Firefly, RuinStone })
	{
		if (!Material || !LAAsset::Save(Material))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Material konnte nicht gespeichert werden"));
			return 1;
		}
	}

	struct FBuild
	{
		const TCHAR* Name;
		void (*Fn)(UDynamicMesh*);
		TArray<UMaterialInterface*> Materials;
		bool bSolid;
	};
	UMaterial* Grass = LoadObject<UMaterial>(nullptr, TEXT("/Game/LastArrow/Art/Castle/M_LAGrass.M_LAGrass"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	UMaterial* Path = LoadObject<UMaterial>(nullptr, TEXT("/Game/LastArrow/Art/Castle/M_LAPath.M_LAPath"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Grass || !Path)
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("M_LAGrass/M_LAPath fehlen: zuerst LABuildCastle ausfÃ¼hren"));
		return 4;
	}
	const TArray<FBuild> Builds = {
		{ TEXT("SM_LATreePine"), &BuildPine, { Bark, LeafPine }, true },
		{ TEXT("SM_LATreeOak"), &BuildOak, { Bark, LeafOak }, true },
		{ TEXT("SM_LAMushroom"), &BuildMushroom, { MushStem, MushCap }, false },
		{ TEXT("SM_LACrystal"), &BuildCrystal, { Crystal }, false },
		{ TEXT("SM_LARock"), &BuildRock, { Rock }, true },
		{ TEXT("SM_LAMountain"), &BuildMountain, { MountainRock, Snow }, true },
		{ TEXT("SM_LABridge"), &BuildBridge, { BridgeWood }, true },
		{ TEXT("SM_LATerrain"), &BuildTerrain, { Grass }, true },
		{ TEXT("SM_LARoads"), &BuildRoads, { Path, PathRut, Rock }, false },
		{ TEXT("SM_LARoadsS1"), &BuildRoadsStage1, { Path, PathRut, Rock }, false },
		{ TEXT("SM_LARoadsS2"), &BuildRoadsStage2, { Path, PathRut, Rock }, false },
		{ TEXT("SM_LARiver"), &BuildRiver, { Water, Foam }, false },
		{ TEXT("SM_LAEnemyFort"), &BuildEnemyFort, { EnemyStone, EnemyRoof, EnemyGlow, EnemyBone, Bark, EnemySkin, EnemyGold, EnemyCloth, EnemyStone2, EnemyMoss }, true },
		{ TEXT("SM_LAShieldDome"), &BuildShieldDome, { ShieldMat }, false },
		{ TEXT("SM_LAFlowerRed"), &BuildFlower, { FlowerGreen, FlowerRed, FlowerCenter }, false },
		{ TEXT("SM_LAFlowerYellow"), &BuildFlower, { FlowerGreen, FlowerYellow, FlowerCenter }, false },
		{ TEXT("SM_LAFlowerWhite"), &BuildFlower, { FlowerGreen, FlowerWhite, FlowerCenter }, false },
		{ TEXT("SM_LAFlowerBlue"), &BuildFlower, { FlowerGreen, FlowerBlue, FlowerCenter }, false },
		{ TEXT("SM_LABirdBody"), &BuildBirdBody, { BirdFeather, BirdBeak, BirdBelly, BirdEye }, false },
		{ TEXT("SM_LABirdWing"), &BuildBirdWing, { BirdFeather }, false },
		{ TEXT("SM_LABirdWingTip"), &BuildBirdWingTip, { BirdFeather }, false },
		{ TEXT("SM_LARainCurtain"), &BuildRainCurtain, { RainMat }, false },
		{ TEXT("SM_LAFirefly"), &BuildFirefly, { Firefly }, false },
		{ TEXT("SM_LAFord"), &BuildFord, { Rock }, false },
		{ TEXT("SM_LALandmarks"), &BuildLandmarks, { RuinStone, Bark, EnemyCloth, EnemyGlow, RuinMoss, RuinDark }, true },
		{ TEXT("SM_LATuft"), &BuildTuft, { GrassBlade }, false },
		{ TEXT("SM_LABush"), &BuildBush, { Bark, BushLeaf }, false },
		{ TEXT("SM_LAFence"), &BuildFence, { BridgeWood }, false },
	};
	for (const FBuild& Build : Builds)
	{
		UDynamicMesh* Geometry = NewObject<UDynamicMesh>(GetTransientPackage());
		Build.Fn(Geometry);
		const bool bTerrain = FString(Build.Name) == TEXT("SM_LATerrain");
		UStaticMesh* Mesh = LAAsset::CreateStaticMesh(WorldFolder, Build.Name, Geometry, Build.Materials, !bTerrain);   // GelÃ¤nde behÃ¤lt die flachen Normalen
		if (!Mesh)
		{
			return 2;
		}
		if (Build.bSolid)
		{
			LAAsset::UseComplexCollision(Mesh);
		}
		if (FString(Build.Name) == TEXT("SM_LAShieldDome") || FString(Build.Name) == TEXT("SM_LARainCurtain"))
		{
			Mesh->NaniteSettings.bEnabled = false;   // durchscheinend: Nanite kann das nicht
			Mesh->PostEditChange();
		}
		if (!LAAsset::Save(Mesh))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("%s konnte nicht gespeichert werden"), Build.Name);
			return 3;
		}
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("AuÃŸenwelt gebaut"));
	return 0;
}

