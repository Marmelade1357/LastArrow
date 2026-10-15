#include "LABuildTowersCommandlet.h"
#include "LAAssetUtils.h"
#include "GeometryScript/MeshNormalsFunctions.h"
#include "UDynamicMesh.h"

namespace
{
	const FString TowerFolder = TEXT("/Game/LastArrow/Art/Towers/");
	using Prim = UGeometryScriptLibrary_MeshPrimitiveFunctions;

	// Materialplätze: 0 Stein, 1 dunkler Stein, 2 Holz, 3 Eisen, 4 Tuch (rot), 5 Leuchten (Gold/Glut)
	enum EMat { Stone = 0, StoneDark = 1, Wood = 2, Iron = 3, Cloth = 4, Glow = 5, Green = 6, Skin = 7, MineHole = 8, Ice = 9, Gold = 10, Snow = 11 };

	void Box(UDynamicMesh* M, EMat Mat, const FVector& Base, float Yaw, float X, float Y, float Z)
	{
		Prim::AppendBox(M, LAAsset::WithMaterial(Mat), FTransform(FRotator(0.f, Yaw, 0.f), Base), X, Y, Z, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Base);
	}

	void Tube(UDynamicMesh* M, EMat Mat, const FVector& A, const FVector& B, float R, int32 Sides = 8)
	{
		LAAsset::AppendTube(M, Mat, A, B, R, Sides);
	}

	/** Steinturm: Fuß, runder Schaft aus versetzten Steinreihen, Holzboden und Zinnenkranz. Höhe der Plattform: 240. */
	void BuildBase(UDynamicMesh* M)
	{
		FRandomStream Random(1701);
		Prim::AppendCylinder(M, LAAsset::WithMaterial(StoneDark), FTransform::Identity, 112.f, 34.f, 24, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		Prim::AppendCylinder(M, LAAsset::WithMaterial(Stone), FTransform::Identity, 88.f, 240.f, 24, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		// Steinreihen: kleine Blöcke rund um den Schaft, jede Reihe versetzt
		float Z = 34.f;
		int32 Row = 0;
		while (Z < 232.f)
		{
			const float Height = FMath::Min(32.f + Random.FRand() * 10.f, 238.f - Z);
			const int32 Around = 14;
			for (int32 Index = 0; Index < Around; ++Index)
			{
				const float Angle = UE_TWO_PI * (Index + (Row % 2) * 0.5f) / Around;
				const float Depth = 10.f + Random.FRand() * 6.f;
				const FVector P(FMath::Cos(Angle) * (88.f + Depth * 0.5f - 4.f), FMath::Sin(Angle) * (88.f + Depth * 0.5f - 4.f), Z);
				Box(M, (Index + Row) % 4 == 0 ? StoneDark : Stone, P, FMath::RadiansToDegrees(Angle) + 90.f, UE_TWO_PI * 88.f / Around - 4.f, Depth, Height - 3.f);
			}
			Z += Height;
			++Row;
		}
		// Schießscharte und Tür
		Box(M, StoneDark, FVector(88.f, 0.f, 120.f), 90.f, 12.f, 18.f, 58.f);
		Box(M, Wood, FVector(86.f, 0.f, 34.f), 90.f, 6.f, 46.f, 74.f);
		// Plattform und Zinnen
		Prim::AppendCylinder(M, LAAsset::WithMaterial(Wood), FTransform(FVector(0.f, 0.f, 238.f)), 102.f, 10.f, 24, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		Prim::AppendCylinder(M, LAAsset::WithMaterial(StoneDark), FTransform(FVector(0.f, 0.f, 232.f)), 100.f, 8.f, 24, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		for (int32 Index = 0; Index < 10; ++Index)
		{
			const float Angle = UE_TWO_PI * (Index + 0.5f) / 10.f;
			Box(M, Index % 2 ? Stone : StoneDark, FVector(FMath::Cos(Angle) * 94.f, FMath::Sin(Angle) * 94.f, 244.f), FMath::RadiansToDegrees(Angle) + 90.f, 36.f, 22.f, 26.f);
		}
	}

	/** Drehbarer Kopf (Ursprung = Mitte der Plattform, Blick nach +X): Drehzapfen, Schaft mit Ballista-Bogen, aufgelegter Pfeil. */
	void BuildHead(UDynamicMesh* M)
	{
		Tube(M, Iron, FVector(0.f, 0.f, 0.f), FVector(0.f, 0.f, 22.f), 12.f, 10);
		Box(M, Wood, FVector(-20.f, 0.f, 18.f), 0.f, 120.f, 22.f, 16.f);                // Schaft
		Box(M, StoneDark, FVector(-22.f, 0.f, 10.f), 0.f, 52.f, 40.f, 10.f);           // Schwenkplatte
		// Bogen quer zum Schaft: zwei geschwungene Arme aus Röhren
		for (const float Side : { -1.f, 1.f })
		{
			FVector Prev(46.f, 0.f, 30.f);
			for (int32 Step = 1; Step <= 7; ++Step)
			{
				const float T = float(Step) / 7.f;
				const FVector P(46.f - 26.f * T * T, Side * 66.f * T, 30.f + 6.f * T);
				Tube(M, Wood, Prev, P, 4.2f - 2.2f * T, 6);
				Prev = P;
			}
			Tube(M, Iron, Prev, Prev + FVector(2.f, 0.f, 0.f), 3.f, 6);
		}
		// Sehne und Pfeil
		Tube(M, Iron, FVector(20.f, -66.f, 36.f), FVector(-14.f, 0.f, 33.f), 0.9f, 4);
		Tube(M, Iron, FVector(20.f, 66.f, 36.f), FVector(-14.f, 0.f, 33.f), 0.9f, 4);
		Tube(M, Wood, FVector(-14.f, 0.f, 36.f), FVector(78.f, 0.f, 36.f), 2.2f, 6);
		Prim::AppendCone(M, LAAsset::WithMaterial(Iron), FTransform(FRotationMatrix::MakeFromZ(FVector::XAxisVector).ToQuat(), FVector(78.f, 0.f, 36.f)), 4.f, 0.5f, 16.f, 6, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		// Kurbel am Heck
		Tube(M, Iron, FVector(-80.f, 0.f, 26.f), FVector(-80.f, 0.f, 46.f), 3.f, 6);
		LAAsset::AppendEllipsoid(M, Iron, FVector(-80.f, 0.f, 50.f), FVector(6.f), FQuat::Identity, 6);
	}

	/** Turmplatz: flache Steinplatte mit goldenem Ring, vier Eckpfosten mit Leuchtkugeln und einem kleinen Zinnenzeichen in der Mitte. */
	void BuildSite(UDynamicMesh* M)
	{
		Prim::AppendCylinder(M, LAAsset::WithMaterial(StoneDark), FTransform(FVector(0.f, 0.f, -2.f)), 128.f, 8.f, 28, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		Prim::AppendCylinder(M, LAAsset::WithMaterial(Stone), FTransform(FVector(0.f, 0.f, 4.f)), 112.f, 3.f, 28, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		for (int32 Index = 0; Index < 36; ++Index)
		{
			const float A0 = UE_TWO_PI * Index / 36.f;
			const float A1 = UE_TWO_PI * (Index + 1) / 36.f;
			Tube(M, Glow, FVector(FMath::Cos(A0) * 118.f, FMath::Sin(A0) * 118.f, 8.f), FVector(FMath::Cos(A1) * 118.f, FMath::Sin(A1) * 118.f, 8.f), 3.4f, 5);
		}
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const float Angle = UE_TWO_PI * (Index + 0.5f) / 4.f;
			const FVector Base(FMath::Cos(Angle) * 112.f, FMath::Sin(Angle) * 112.f, 4.f);
			Tube(M, StoneDark, Base, Base + FVector(0.f, 0.f, 46.f), 8.f, 8);
			LAAsset::AppendEllipsoid(M, Glow, Base + FVector(0.f, 0.f, 56.f), FVector(11.f), FQuat::Identity, 6);
		}
		// Zinnenzeichen: kleiner Turm aus drei Quadern
		Box(M, Stone, FVector(0.f, 0.f, 6.f), 0.f, 34.f, 34.f, 40.f);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Box(M, StoneDark, FVector(FMath::Cos(UE_HALF_PI * Index) * 13.f, FMath::Sin(UE_HALF_PI * Index) * 13.f, 46.f), 0.f, 9.f, 9.f, 10.f);
		}
	}

	/** Fahnenstange fuer Stufen des Schnellfeuer-Wegs (das wehende Tuch kommt als eigenes Teil dazu). Ursprung: Fuss der Stange, Hoehe 64. */
	void BuildBanner(UDynamicMesh* M)
	{
		Tube(M, Wood, FVector::ZeroVector, FVector(0.f, 0.f, 70.f), 2.4f, 6);
		LAAsset::AppendEllipsoid(M, Iron, FVector(0.f, 0.f, 72.f), FVector(3.6f), FQuat::Identity, 5);
	}

	/** Bogenschuetze (Ursprung = Plattformmitte, Blick nach +X): Beine, Wams, Kopf mit Hut, Koecher und der vorgestreckte linke Arm. */
	void BuildArcher(UDynamicMesh* M)
	{
		for (const float Side : { -1.f, 1.f })
		{
			Tube(M, StoneDark, FVector(-8.f, Side * 9.f, 0.f), FVector(-8.f, Side * 9.f, 44.f), 7.5f, 8);   // Beine
			Box(M, Wood, FVector(-2.f, Side * 9.f, 0.f), 0.f, 22.f, 12.f, 6.f);                              // Stiefel
		}
		Tube(M, Green, FVector(-8.f, 0.f, 42.f), FVector(-8.f, 0.f, 86.f), 15.5f, 10);                       // Wams
		Tube(M, Wood, FVector(-8.f, 0.f, 56.f), FVector(-8.f, 0.f, 61.f), 16.5f, 10);                        // Guertel
		LAAsset::AppendEllipsoid(M, Skin, FVector(-8.f, 0.f, 101.f), FVector(12.f, 11.f, 12.5f), FQuat::Identity, 10);   // Kopf
		Prim::AppendCone(M, LAAsset::WithMaterial(Cloth), FTransform(FVector(-8.f, 0.f, 106.f)), 14.f, 0.5f, 30.f, 10, 1, true, EGeometryScriptPrimitiveOriginMode::Base);   // Hut
		Tube(M, Cloth, FVector(-8.f, 0.f, 108.f), FVector(-8.f, 0.f, 110.f), 17.f, 10);
		LAAsset::AppendEllipsoid(M, Skin, FVector(2.f, 0.f, 99.f), FVector(3.f), FQuat::Identity, 5);    // Nase
		// Koecher mit Pfeilen auf dem Ruecken
		Tube(M, Wood, FVector(-24.f, -6.f, 52.f), FVector(-30.f, -8.f, 98.f), 6.5f, 8);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Tube(M, Cloth, FVector(-30.f + 1.f * Index, -8.f + 3.f * Index, 98.f), FVector(-32.f, -8.f + 3.f * Index, 108.f), 1.6f, 4);
		}
		// Linker Arm haelt den Bogen weit vor: Schulter -> Hand
		Tube(M, Green, FVector(-8.f, 15.f, 84.f), FVector(32.f, 8.f, 88.f), 5.6f, 8);
		LAAsset::AppendEllipsoid(M, Skin, FVector(34.f, 8.f, 88.f), FVector(5.f), FQuat::Identity, 6);
	}

	/** Bogen des Schuetzen: Griff bei (34, 8, 88), Wurfarme nach oben und unten, Spitzen bei x = 22. Ohne Sehne. */
	void BuildArcherBow(UDynamicMesh* M)
	{
		for (const float Side : { -1.f, 1.f })
		{
			FVector Prev(34.f, 8.f, 88.f);
			for (int32 Step = 1; Step <= 8; ++Step)
			{
				const float T = float(Step) / 8.f;
				const FVector P(34.f - 12.f * T * T, 8.f, 88.f + Side * 44.f * T);
				Tube(M, Wood, Prev, P, 3.4f - 1.6f * T, 6);
				Prev = P;
			}
			LAAsset::AppendEllipsoid(M, Iron, Prev, FVector(2.2f), FQuat::Identity, 5);
		}
		Tube(M, Iron, FVector(34.f, 8.f, 82.f), FVector(34.f, 8.f, 94.f), 3.8f, 6);   // Griff
	}

	/** Zughand mit aufgelegtem Pfeil: Ursprung = Hand, Pfeil zeigt nach +X (Laenge 70). */
	void BuildArcherHand(UDynamicMesh* M)
	{
		LAAsset::AppendEllipsoid(M, Skin, FVector::ZeroVector, FVector(4.6f), FQuat::Identity, 6);
		Tube(M, Wood, FVector(-6.f, 0.f, 0.f), FVector(64.f, 0.f, 0.f), 1.3f, 5);
		Prim::AppendCone(M, LAAsset::WithMaterial(Iron), FTransform(FRotationMatrix::MakeFromZ(FVector::XAxisVector).ToQuat(), FVector(64.f, 0.f, 0.f)), 3.2f, 0.4f, 11.f, 6, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		Tube(M, Cloth, FVector(-6.f, 0.f, 0.f), FVector(-1.f, 0.f, 0.f), 2.2f, 5);   // Befiederung
	}

	/** Einheitsroehre fuer Sehne und Zugarm: Laenge 100 entlang +X, Radius 1; wird je nach Zugstaerke gestreckt und gedreht. */
	void BuildUnitTube(UDynamicMesh* M)
	{
		Tube(M, Iron, FVector::ZeroVector, FVector(100.f, 0.f, 0.f), 1.f, 5);
	}

	/** Glühkugel auf einem Sockel für Stufen des Durchschlag-Wegs. */
	void BuildGem(UDynamicMesh* M)
	{
		Prim::AppendCylinder(M, LAAsset::WithMaterial(StoneDark), FTransform::Identity, 11.f, 24.f, 8, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		LAAsset::AppendEllipsoid(M, Glow, FVector(0.f, 0.f, 38.f), FVector(14.f), FQuat::Identity, 8);
	}

	// Stufen der Sondertürme (Kanone, Frost, Münze): 0 Grundmodell, 1 verstärkt, 2 prächtig, 3 Vollausbau. Wie bei Clash of Clans wächst nicht nur die Größe,
	// sondern es kommen neue Teile hinzu (Eisenbeschläge, Goldringe, Kristallkronen, Säulenhalle).
	constexpr float CannonSlope = 16.f / 112.f;

	/** Lafette der Kanone (Ursprung = Plattformmitte, Rohr nach +X): Holzlafette mit zwei Rädern, Kugelhaufen; ab Stufe 1 Eisenbeschläge, ab 2 Radstacheln und Goldzier, ab 3 Panzerplatten und Feuerschalen. */
	void BuildCannonCarriage(UDynamicMesh* M, int32 L)
	{
		const float Wheel = 22.f + 3.f * L;
		Box(M, Wood, FVector(-4.f, 0.f, 0.f), 0.f, 96.f + 10.f * L, 50.f + 4.f * L, 14.f);
		Tube(M, Iron, FVector(0.f, 0.f, 0.f), FVector(0.f, 0.f, 20.f), 11.f + 2.f * L, 10);   // Drehzapfen
		for (const float Side : { -1.f, 1.f })
		{
			Tube(M, Wood, FVector(2.f, Side * 33.f, 20.f), FVector(2.f, Side * 41.f, 20.f), Wheel, 14);   // Rad
			Tube(M, Iron, FVector(2.f, Side * 40.f, 20.f), FVector(2.f, Side * 43.f, 20.f), 7.f + L, 8);  // Nabe
			Box(M, Wood, FVector(-8.f, Side * 22.f, 14.f), 0.f, 60.f + 6.f * L, 8.f, 30.f + 4.f * L);       // Wange der Lafette
			if (L >= 1)
			{
				Tube(M, Iron, FVector(2.f, Side * 35.5f, 20.f), FVector(2.f, Side * 38.5f, 20.f), Wheel + 2.f, 14);   // Eisenreifen
				Box(M, Iron, FVector(-8.f, Side * 26.5f, 18.f), 0.f, 66.f + 6.f * L, 2.5f, 8.f);                          // Beschlagband an der Wange
			}
			if (L >= 2)
			{
				for (int32 Index = 0; Index < 8; ++Index)
				{
					const float Angle = UE_TWO_PI * Index / 8.f;
					const FVector Dir(FMath::Cos(Angle), 0.f, FMath::Sin(Angle));
					const FVector Root = FVector(2.f, Side * 41.f, 20.f) + Dir * Wheel;
					Prim::AppendCone(M, LAAsset::WithMaterial(Iron), FTransform(FRotationMatrix::MakeFromZ(Dir).ToQuat(), Root), 3.f, 0.3f, 10.f, 6, 1, true, EGeometryScriptPrimitiveOriginMode::Base);   // Radstachel
				}
				Box(M, Gold, FVector(-8.f, Side * 26.5f, 41.f + 4.f * L), 0.f, 66.f + 6.f * L, 3.f, 3.f);                                                  // Goldleiste
			}
			if (L >= 3)
			{
				Box(M, Iron, FVector(30.f, Side * 30.f, 22.f), 0.f, 52.f, 4.f, 46.f);   // Panzerplatte neben dem Rohr
				Box(M, Gold, FVector(30.f, Side * 32.f, 60.f), 0.f, 52.f, 1.5f, 3.f);
				Tube(M, Iron, FVector(-44.f, Side * 36.f, 0.f), FVector(-44.f, Side * 36.f, 54.f), 3.2f, 6);           // Feuerschale
				Tube(M, Iron, FVector(-44.f, Side * 36.f, 54.f), FVector(-44.f, Side * 36.f, 62.f), 10.f, 10);
				LAAsset::AppendEllipsoid(M, Glow, FVector(-44.f, Side * 36.f, 70.f), FVector(8.f, 8.f, 12.f), FQuat::Identity, 6);   // Flamme
			}
		}
		const int32 Balls = 4 + 2 * L;
		for (int32 Index = 0; Index < Balls; ++Index)
		{
			const float Angle = UE_TWO_PI * Index / float(Balls);
			const FVector P(-34.f - 6.f * L + FMath::Cos(Angle) * 10.f, 38.f + FMath::Sin(Angle) * 8.f, 8.f + (Index % 3 == 2 ? 13.f : 0.f));
			LAAsset::AppendEllipsoid(M, L >= 2 ? Iron : StoneDark, P, FVector(9.f), FQuat::Identity, 6);   // Kugelhaufen
		}
	}

	/** Rohr der Kanone, getrennt von der Lafette, damit nur es zurückruckt. Gleiche Lage wie im Gesamtmodell (Ursprung = Plattformmitte). */
	void BuildCannonBarrel(UDynamicMesh* M, int32 L)
	{
		const float Len = 112.f + 14.f * L;
		const float R = 15.f + 2.5f * L;
		const FVector A(-14.f, 0.f, 44.f);
		const FVector Dir = FVector(1.f, 0.f, CannonSlope).GetSafeNormal();
		const FVector B = A + Dir * Len;
		const FQuat Rot = FRotationMatrix::MakeFromZ(Dir).ToQuat();
		Tube(M, Iron, A, B, R, 16);
		LAAsset::AppendEllipsoid(M, Iron, A - Dir * 2.f, FVector(R + 2.f), FQuat::Identity, 8);   // Bodenstück
		Tube(M, StoneDark, B - Dir * 12.f, B, R + 4.f, 16);                                         // Mündungswulst
		for (int32 Ring = 0; Ring < 2 + L; ++Ring)
		{
			const FVector P = A + Dir * (Len * (0.22f + 0.58f * float(Ring) / float(FMath::Max(1 + L, 1))));
			Tube(M, L >= 2 ? Gold : StoneDark, P, P + Dir * 5.f, R + 2.5f, 16);   // Reifen
		}
		if (L >= 1)
		{
			Box(M, Iron, A + Dir * (Len * 0.25f) + FVector(0.f, 0.f, R), 0.f, 8.f, 5.f, 6.f);   // Visier
		}
		if (L >= 2)
		{
			Prim::AppendCone(M, LAAsset::WithMaterial(Iron), FTransform(Rot, B - Dir * 14.f), R + 12.f, R + 4.f, 14.f, 16, 1, true, EGeometryScriptPrimitiveOriginMode::Base);   // Mündungstrichter
			Tube(M, Gold, B - Dir * 2.f, B, R + 12.5f, 16);
		}
		if (L >= 3)
		{
			LAAsset::AppendEllipsoid(M, Glow, B - Dir * 3.f, FVector(R - 5.f), FQuat::Identity, 8);   // glühender Kern in der Mündung
			for (int32 Index = 0; Index < 10; ++Index)
			{
				const float Angle = UE_TWO_PI * Index / 10.f;
				const FVector Side = Rot.RotateVector(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f)) * (R + 11.f);
				Prim::AppendCone(M, LAAsset::WithMaterial(StoneDark), FTransform(Rot, B + Side - Dir * 8.f), 3.4f, 0.4f, 22.f, 6, 1, true, EGeometryScriptPrimitiveOriginMode::Base);   // Zähne des Drachenmauls
			}
		}
	}

	bool GKeepNormals = false;   // Modelle mit eigenen (flachen) Normalen: nicht neu berechnen lassen

	/** Spitze des Hauptkristalls je Stufe (X vor, Z hoch) in Modellkoordinaten; Pfeile entstehen dort (Gegenstück in LATower.cpp). */
	FVector2D FrostTip(int32 L)
	{
		static const FVector2D Tips[] = { FVector2D(34.f, 92.f), FVector2D(40.f, 112.f), FVector2D(46.f, 136.f), FVector2D(54.f, 172.f) };
		return Tips[FMath::Clamp(L, 0, 3)];
	}

	/**
	 * Aufsatz des Frostturms (Ursprung = Plattformmitte, flach schattiert): eiserne Schale mit einem großen Hauptkristall, der zum Gegner zeigt.
	 * Stufe 1: Schnee und Kristallkranz, 2: höherer Kristall und Rückenkristall, 3: Turmkristall mit Eiskrone. Die kreisenden Splitter ab Stufe 2
	 * sind ein eigenes Teil (BuildFrostShards).
	 */
	void BuildFrostLevel(UDynamicMesh* M, int32 L)
	{
		Tube(M, Iron, FVector(0.f, 0.f, 2.f), FVector(0.f, 0.f, 14.f), 34.f + 4.f * L, 14);
		Tube(M, StoneDark, FVector(0.f, 0.f, 14.f), FVector(0.f, 0.f, 26.f), 16.f + 2.f * L, 10);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const float Angle = UE_TWO_PI * Index / 3.f;
			Tube(M, Iron, FVector(FMath::Cos(Angle) * (30.f + 4.f * L), FMath::Sin(Angle) * (30.f + 4.f * L), 2.f), FVector(FMath::Cos(Angle) * 14.f, FMath::Sin(Angle) * 14.f, 26.f), 3.5f, 6);
		}
		if (L >= 1)
		{
			Tube(M, Snow, FVector(0.f, 0.f, 0.f), FVector(0.f, 0.f, 6.f), 46.f + 6.f * L, 16);   // Schneedecke
			for (int32 Index = 0; Index < 6; ++Index)
			{
				const float Angle = UE_TWO_PI * Index / 6.f + 0.2f;
				const FVector At(FMath::Cos(Angle) * (42.f + 6.f * L), FMath::Sin(Angle) * (42.f + 6.f * L), 4.f);
				Tube(M, Snow, At, At + FVector(0.f, 0.f, 8.f), 7.f, 6);
			}
		}
		auto Crystal = [M](const FVector& From, const FVector& To, float Radius)
		{
			const FVector Dir = To - From;
			Prim::AppendCone(M, LAAsset::WithMaterial(Ice), FTransform(FRotationMatrix::MakeFromZ(Dir).ToQuat(), From), Radius, 0.5f, Dir.Size(), 6, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		};
		const FVector2D Tip = FrostTip(L);
		Crystal(FVector(4.f, 0.f, 24.f), FVector(Tip.X, 0.f, Tip.Y), 15.f + 3.5f * L);   // Hauptkristall
		const int32 Side = 4 + 2 * L;
		for (int32 Index = 0; Index < Side; ++Index)
		{
			const float Angle = UE_TWO_PI * Index / float(Side) + 0.3f;
			const float Radius = 26.f + 3.f * L;
			const FVector Base(FMath::Cos(Angle) * Radius - 8.f, FMath::Sin(Angle) * Radius, 22.f);
			Crystal(Base, Base + FVector(FMath::Cos(Angle) * 12.f, FMath::Sin(Angle) * 12.f, 34.f + 10.f * L + 12.f * float((Index * 5) % 3)), 7.f + 1.2f * L);
		}
		if (L >= 2)
		{
			Crystal(FVector(-10.f, 0.f, 22.f), FVector(-22.f, 0.f, 92.f + 18.f * float(L - 2)), 14.f + 3.f * float(L - 2));   // Rückenkristall
		}
		if (L >= 3)
		{
			for (int32 Index = 0; Index < 9; ++Index)
			{
				const float Angle = UE_TWO_PI * Index / 9.f;
				const FVector Root(FMath::Cos(Angle) * 24.f - 6.f, FMath::Sin(Angle) * 24.f, 56.f);
				Crystal(Root, Root + FVector(FMath::Cos(Angle) * 10.f, FMath::Sin(Angle) * 10.f, 56.f), 5.5f);   // Eiskrone
			}
			Crystal(FVector(-28.f, 0.f, 24.f), FVector(-34.f, 0.f, 150.f), 20.f);   // Turmkristall
		}
		UGeometryScriptLibrary_MeshNormalsFunctions::SetPerFaceNormals(M);
		GKeepNormals = true;
	}

	/** Kreisende Eissplitter über dem Aufsatz (ab Stufe 2: 3, ab Stufe 3: 5); das Teil dreht sich um die Hochachse. */
	void BuildFrostShards(UDynamicMesh* M, int32 L)
	{
		const int32 Count = L >= 3 ? 5 : 3;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float Angle = UE_TWO_PI * Index / float(Count);
			const float Radius = 50.f + 4.f * L;
			const FVector From(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 118.f + 16.f * L + 14.f * float(Index % 2));
			const FVector To = From + FVector(FMath::Cos(Angle) * 6.f, FMath::Sin(Angle) * 6.f, 30.f);
			Prim::AppendCone(M, LAAsset::WithMaterial(Ice), FTransform(FRotationMatrix::MakeFromZ(To - From).ToQuat(), From), 6.5f, 0.4f, (To - From).Size(), 5, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		}
		UGeometryScriptLibrary_MeshNormalsFunctions::SetPerFaceNormals(M);
		GKeepNormals = true;
	}

	float MintPedestalHeight(int32 L) { static const float H[] = { 34.f, 38.f, 44.f, 50.f }; return H[FMath::Clamp(L, 0, 3)]; }
	float MintCoinRadius(int32 L) { static const float R[] = { 26.f, 38.f, 50.f, 62.f }; return R[FMath::Clamp(L, 0, 3)]; }
	float MintCoinCenterZ(int32 L) { return MintPedestalHeight(L) + MintCoinRadius(L) + 8.f; }

	/**
	 * Gestell der Münzpresse (Ursprung = Plattformmitte, steht still, flach schattiert): Sockel mit Goldkragen, Truhe und Münzstapel.
	 * Stufe 1: Goldring, 2: Goldbogen mit Edelstein, 3: goldener Pavillon mit Edelsteinen. Die Münze selbst ist das drehende Teil (BuildMintCoin).
	 */
	void BuildMintStand(UDynamicMesh* M, int32 L)
	{
		const float PH = MintPedestalHeight(L);
		const float Rc = MintCoinRadius(L);
		const float Top = MintCoinCenterZ(L) + Rc + 10.f;
		Tube(M, StoneDark, FVector(0.f, 0.f, 0.f), FVector(0.f, 0.f, 10.f), 48.f + 3.f * L, 16);   // Sockelplatte
		Tube(M, Stone, FVector(0.f, 0.f, 10.f), FVector(0.f, 0.f, PH), 18.f + 2.f * L, 12);          // Säule
		Tube(M, Gold, FVector(0.f, 0.f, PH - 6.f), FVector(0.f, 0.f, PH), 22.f + 2.f * L, 12);       // Goldkragen
		// Truhe mit Goldband und Münzen auf dem Deckel
		Box(M, Wood, FVector(36.f, -30.f, 10.f), 20.f, 28.f + 3.f * L, 22.f + 2.f * L, 16.f);
		Box(M, Gold, FVector(36.f, -30.f, 22.f), 20.f, 29.f + 3.f * L, 23.f + 2.f * L, 3.5f);
		LAAsset::AppendEllipsoid(M, Glow, FVector(36.f, -30.f, 30.f), FVector(12.f + 2.f * L, 9.f + 2.f * L, 5.f), FQuat::Identity, 2);
		// Münzstapel um den Sockel
		const int32 Stacks = 3 + 2 * L;
		for (int32 Index = 0; Index < Stacks; ++Index)
		{
			const float Angle = UE_TWO_PI * float(Index) / float(Stacks) + 2.2f;
			const float Rad = 44.f + 4.f * float(Index % 2);
			const FVector At(FMath::Cos(Angle) * Rad, FMath::Sin(Angle) * Rad, 10.f);
			if (At.Y < -14.f && At.X > 8.f)
			{
				continue;   // dort steht die Truhe
			}
			const int32 Height = 2 + (Index % 3) + L / 2;
			for (int32 Coin = 0; Coin < Height; ++Coin)
			{
				Tube(M, Glow, At + FVector(0.f, 0.f, 4.f * Coin), At + FVector(0.f, 0.f, 4.f * Coin + 3.5f), 9.f, 10);
			}
		}
		if (L >= 1)
		{
			Tube(M, Gold, FVector(0.f, 0.f, 10.f), FVector(0.f, 0.f, 14.f), 52.f + 3.f * L, 16);   // Goldring auf der Platte
		}
		if (L == 2)
		{
			// Goldbogen: zwei Säulen und ein Querbalken über der Münze, oben ein Edelstein
			for (const float Side : { -1.f, 1.f })
			{
				Tube(M, Gold, FVector(0.f, Side * (Rc + 14.f), 14.f), FVector(0.f, Side * (Rc + 14.f), Top), 5.f, 8);
				LAAsset::AppendEllipsoid(M, Glow, FVector(0.f, Side * (Rc + 14.f), Top + 3.f), FVector(7.f), FQuat::Identity, 2);
			}
			Tube(M, Gold, FVector(0.f, -(Rc + 14.f), Top), FVector(0.f, Rc + 14.f, Top), 5.f, 8);
			LAAsset::AppendEllipsoid(M, Glow, FVector(0.f, 0.f, Top + 10.f), FVector(11.f), FQuat::Identity, 2);
		}
		if (L >= 3)
		{
			// Goldener Pavillon: vier Säulen, Kegeldach und Spitzenjuwel
			const float Span = Rc + 18.f;
			for (const float X : { -Span, Span })
			{
				for (const float Y : { -Span, Span })
				{
					Tube(M, Gold, FVector(X, Y, 14.f), FVector(X, Y, Top + 8.f), 6.f, 8);
					LAAsset::AppendEllipsoid(M, Glow, FVector(X, Y, Top + 14.f), FVector(8.f), FQuat::Identity, 2);
				}
			}
			Prim::AppendCone(M, LAAsset::WithMaterial(Gold), FTransform(FRotator(0.f, 45.f, 0.f), FVector(0.f, 0.f, Top + 8.f)), Span * 1.55f, 0.5f, 54.f, 4, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
			LAAsset::AppendEllipsoid(M, Glow, FVector(0.f, 0.f, Top + 70.f), FVector(11.f), FQuat::Identity, 2);
		}
		UGeometryScriptLibrary_MeshNormalsFunctions::SetPerFaceNormals(M);
		GKeepNormals = true;
	}

	/** Die drehende Goldmünze (Ursprung = Plattformmitte, dreht sich um die Hochachse): Goldrand, leuchtende Fläche, Prägung. */
	void BuildMintCoin(UDynamicMesh* M, int32 L)
	{
		const float Z = MintCoinCenterZ(L);
		const float R = MintCoinRadius(L);
		Tube(M, Gold, FVector(0.f, -4.f, Z), FVector(0.f, 4.f, Z), R + 3.f, 20);      // Goldrand
		Tube(M, Glow, FVector(0.f, -6.f, Z), FVector(0.f, 6.f, Z), R - 4.f, 20);      // leuchtende Fläche
		Tube(M, Iron, FVector(0.f, -7.f, Z), FVector(0.f, 7.f, Z), R * 0.45f, 12);    // Prägung
		Tube(M, Glow, FVector(0.f, -7.5f, Z), FVector(0.f, 7.5f, Z), R * 0.26f, 10);
		if (L >= 2)
		{
			for (int32 Index = 0; Index < 12; ++Index)
			{
				const float Angle = UE_TWO_PI * Index / 12.f;
				const FVector P(FMath::Cos(Angle) * R * 0.78f, 0.f, Z + FMath::Sin(Angle) * R * 0.78f);
				LAAsset::AppendEllipsoid(M, Gold, P + FVector(0.f, 8.f, 0.f), FVector(3.f), FQuat::Identity, 2);
				LAAsset::AppendEllipsoid(M, Gold, P + FVector(0.f, -8.f, 0.f), FVector(3.f), FQuat::Identity, 2);
			}
		}
		if (L >= 3)
		{
			LAAsset::AppendEllipsoid(M, Glow, FVector(0.f, 0.f, Z + R + 12.f), FVector(7.f), FQuat::Identity, 2);   // Funkelstein oben
		}
		UGeometryScriptLibrary_MeshNormalsFunctions::SetPerFaceNormals(M);
		GKeepNormals = true;
	}

	/** Münzchen für den Auszahlungseffekt (Ursprung in der Mitte, Scheibe quer zur Y-Achse). */
	void BuildCoinBit(UDynamicMesh* M)
	{
		Tube(M, Glow, FVector(0.f, -1.5f, 0.f), FVector(0.f, 1.5f, 0.f), 8.f, 10);
		UGeometryScriptLibrary_MeshNormalsFunctions::SetPerFaceNormals(M);
		GKeepNormals = true;
	}

	/**
	 * Goldmine (neu nach Vorbild einer Low-Poly-Mine): kantiger Felshügel mit Goldadern, Stolleneingang mit Holzportal und Eisenbeschlägen,
	 * Schienen mit Lore voller Gold, Laternenpfahl, Fass, Kiste, Spitzhacke und Geröll auf dunklem Boden. Eingang zeigt nach +X, Ursprung am Boden.
	 * Materialplätze der Turm-Materialien: 0 Fels, 1 dunkler Fels, 2 Holz, 3 Eisen, 5 Gold/Flamme (leuchtet), 8 Stollen (fast schwarz).
	 */
	void BuildMine(UDynamicMesh* Mesh)
	{
		FRandomStream Random(2718);
		auto B = [Mesh](int32 Mat, float X, float Y, float Z, float SX, float SY, float SZ, float Yaw = 0.f)
		{
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(Mat), FTransform(FRotator(0.f, Yaw, 0.f), FVector(X, Y, Z)), SX, SY, SZ, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Base);
		};
		// Kantiger Brocken: wenige Unterteilungen und eine zufällige Drehung ergeben die Facetten
		auto Lump = [&](int32 Mat, const FVector& C, const FVector& R, int32 Steps = 3)
		{
			const FRotator Spin(Random.FRandRange(-25.f, 25.f), Random.FRandRange(0.f, 360.f), Random.FRandRange(-25.f, 25.f));
			LAAsset::AppendEllipsoid(Mesh, Mat, C, R, Spin.Quaternion(), Steps);
		};
		auto Nugget = [&](const FVector& C, float Size, int32 Mat = 10)
		{
			const FRotator Spin(Random.FRandRange(0.f, 360.f), Random.FRandRange(0.f, 360.f), Random.FRandRange(0.f, 360.f));
			LAAsset::AppendEllipsoid(Mesh, Mat, C, FVector(Size, Size * Random.FRandRange(0.75f, 1.f), Size * Random.FRandRange(0.7f, 1.f)), Spin.Quaternion(), 2);
		};

		// Dunkler Boden mit Geröll
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(50.f, 0.f, 0.f), FVector(290.f, 220.f, 7.f), FQuat::Identity, 8);
		for (int32 Index = 0; Index < 9; ++Index)
		{
			const float Angle = Random.FRandRange(-1.2f, 1.2f);
			Lump(Index % 2 ? 0 : 1, FVector(190.f + Random.FRandRange(0.f, 80.f), FMath::Sin(Angle) * 190.f, 8.f), FVector(Random.FRandRange(14.f, 26.f), Random.FRandRange(12.f, 22.f), Random.FRandRange(8.f, 14.f)), 3);
		}
		// Felshügel aus Brocken; vorn bleibt der Eingang frei (|y| < 80, z < 115, x > 110)
		Lump(0, FVector(-70.f, 0.f, 110.f), FVector(150.f, 140.f, 120.f), 3);
		Lump(0, FVector(-40.f, 0.f, 170.f), FVector(110.f, 100.f, 80.f), 3);
		Lump(0, FVector(-60.f, 10.f, 215.f), FVector(70.f, 65.f, 55.f), 3);
		Lump(1, FVector(10.f, -140.f, 70.f), FVector(100.f, 75.f, 75.f), 3);
		Lump(0, FVector(10.f, 140.f, 70.f), FVector(100.f, 75.f, 75.f), 3);
		Lump(0, FVector(120.f, -140.f, 55.f), FVector(55.f, 50.f, 60.f), 3);
		Lump(1, FVector(120.f, 140.f, 55.f), FVector(55.f, 50.f, 60.f), 3);
		Lump(0, FVector(80.f, 0.f, 175.f), FVector(95.f, 95.f, 55.f), 3);
		Lump(0, FVector(40.f, -95.f, 135.f), FVector(70.f, 55.f, 60.f), 3);
		Lump(1, FVector(40.f, 95.f, 135.f), FVector(70.f, 55.f, 60.f), 3);
		Lump(1, FVector(-160.f, -80.f, 35.f), FVector(80.f, 70.f, 40.f), 3);
		Lump(0, FVector(-170.f, 90.f, 32.f), FVector(80.f, 70.f, 40.f), 3);
		// Stollen: dunkle Tiefe hinter dem Portal
		B(8, 110.f, 0.f, 0.f, 80.f, 126.f, 112.f);
		// Goldadern: Klumpen, die aus dem Fels ragen
		for (int32 Index = 0; Index < 34; ++Index)
		{
			const float Azimuth = FMath::DegreesToRadians(Random.FRandRange(-125.f, 125.f));
			const float Elevation = FMath::DegreesToRadians(Random.FRandRange(10.f, 75.f));
			const FVector Dir(FMath::Cos(Azimuth) * FMath::Cos(Elevation), FMath::Sin(Azimuth) * FMath::Cos(Elevation), FMath::Sin(Elevation));
			const FVector Surface = FVector(-45.f, 0.f, 95.f) + FVector(Dir.X * 165.f, Dir.Y * 150.f, Dir.Z * 150.f);
			if (Surface.X > 100.f && FMath::Abs(Surface.Y) < 90.f)
			{
				continue;   // nicht im Eingang
			}
			Nugget(Surface, Random.FRandRange(11.f, 18.f));
		}
		// Holzportal: zwei Pfosten mit Streben, schwerer Sturzbalken und Eisenbeschläge
		for (const float Side : { -1.f, 1.f })
		{
			B(2, 165.f, Side * 74.f, 0.f, 20.f, 20.f, 128.f);
			LAAsset::AppendTube(Mesh, 2, FVector(166.f, Side * 66.f, 78.f), FVector(166.f, Side * 30.f, 118.f), 5.f, 6);   // Strebe
			B(3, 165.f, Side * 74.f, 108.f, 24.f, 24.f, 12.f);                                                              // Eisenband am Pfosten oben
			B(3, 165.f, Side * 74.f, 18.f, 24.f, 24.f, 10.f);                                                               // Eisenband unten
		}
		B(2, 165.f, 0.f, 124.f, 26.f, 192.f, 24.f);          // Sturzbalken
		B(3, 165.f, -62.f, 124.f, 30.f, 12.f, 28.f);          // Beschläge am Balken
		B(3, 165.f, 62.f, 124.f, 30.f, 12.f, 28.f);
		B(3, 165.f, 0.f, 124.f, 30.f, 10.f, 28.f);
		// Schienen mit Schwellen
		for (int32 Index = 0; Index < 7; ++Index)
		{
			B(2, 192.f + 28.f * Index, 0.f, 4.f, 10.f, 92.f, 5.f);
		}
		for (const float Side : { -1.f, 1.f })
		{
			LAAsset::AppendTube(Mesh, 3, FVector(170.f, Side * 30.f, 10.f), FVector(390.f, Side * 30.f, 10.f), 3.f, 6);
		}
		// Lore: Holzkasten mit Eisenrahmen, vier Rädern und einem Haufen Gold
		B(2, 232.f, 0.f, 14.f, 74.f, 64.f, 32.f);
		B(3, 232.f, 0.f, 44.f, 80.f, 70.f, 5.f);
		for (const float X : { 214.f, 252.f })
		{
			for (const float Side : { -1.f, 1.f })
			{
				LAAsset::AppendTube(Mesh, 3, FVector(X, Side * 38.f, 14.f), FVector(X, Side * 44.f, 14.f), 12.f, 10);
			}
		}
		for (int32 Index = 0; Index < 9; ++Index)
		{
			Nugget(FVector(232.f + Random.FRandRange(-22.f, 22.f), Random.FRandRange(-18.f, 18.f), 48.f + Random.FRandRange(0.f, 8.f)), Random.FRandRange(9.f, 14.f), 5);
		}
		// Laternenpfahl links vor dem Portal (die Flamme sitzt bei y = 86, z = 124)
		LAAsset::AppendTube(Mesh, 2, FVector(150.f, 112.f, 0.f), FVector(150.f, 112.f, 150.f), 5.f, 6);
		B(2, 150.f, 99.f, 144.f, 6.f, 30.f, 6.f);
		LAAsset::AppendTube(Mesh, 3, FVector(150.f, 86.f, 134.f), FVector(150.f, 86.f, 142.f), 9.f, 8);
		LAAsset::AppendEllipsoid(Mesh, 5, FVector(150.f, 86.f, 124.f), FVector(8.f, 8.f, 11.f), FQuat::Identity, 6);
		LAAsset::AppendTube(Mesh, 3, FVector(150.f, 86.f, 108.f), FVector(150.f, 86.f, 114.f), 10.f, 8);
		// Fass, Kiste und Spitzhacke
		LAAsset::AppendTube(Mesh, 2, FVector(110.f, -150.f, 0.f), FVector(110.f, -150.f, 54.f), 22.f, 10);
		LAAsset::AppendTube(Mesh, 3, FVector(110.f, -150.f, 14.f), FVector(110.f, -150.f, 20.f), 23.5f, 10);
		LAAsset::AppendTube(Mesh, 3, FVector(110.f, -150.f, 36.f), FVector(110.f, -150.f, 42.f), 23.5f, 10);
		B(2, 140.f, -176.f, 0.f, 44.f, 44.f, 40.f, 20.f);
		B(3, 140.f, -176.f, 38.f, 46.f, 46.f, 4.f, 20.f);
		LAAsset::AppendTube(Mesh, 2, FVector(180.f, -118.f, 0.f), FVector(168.f, -92.f, 82.f), 3.f, 6);
		LAAsset::AppendTube(Mesh, 3, FVector(168.f, -118.f, 82.f), FVector(168.f, -70.f, 82.f), 3.5f, 6);
		UGeometryScriptLibrary_MeshNormalsFunctions::SetPerFaceNormals(Mesh);   // flach schattiert: kantiger Low-Poly-Look
		GKeepNormals = true;
	}

	template <typename TFill>
	bool Make(const TCHAR* Name, const TArray<UMaterialInterface*>& Materials, TFill Fill, bool bSolid)
	{
		UDynamicMesh* Geometry = NewObject<UDynamicMesh>(GetTransientPackage());
		Fill(Geometry);
		UStaticMesh* Mesh = LAAsset::CreateStaticMesh(TowerFolder, Name, Geometry, Materials, !GKeepNormals);
		GKeepNormals = false;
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

int32 ULABuildTowersCommandlet::Main(const FString& Params)
{
	TArray<UMaterial*> Mats;
	Mats.Add(LAAsset::MakeNoiseMaterial(TowerFolder, TEXT("M_LATowerStone"), FLinearColor(0.34f, 0.31f, 0.27f), FLinearColor(0.58f, 0.54f, 0.46f), 0.92f, 0.03f));
	Mats.Add(LAAsset::MakeNoiseMaterial(TowerFolder, TEXT("M_LATowerStoneDark"), FLinearColor(0.18f, 0.17f, 0.16f), FLinearColor(0.34f, 0.32f, 0.3f), 0.92f, 0.04f));
	Mats.Add(LAAsset::MakePatternMaterial(TowerFolder, TEXT("M_LATowerWood"), FLinearColor(0.36f, 0.22f, 0.1f), 0.85f, 0.f, 0.25f, FVector(0.1, 1.0, 1.0), 0.f, 0.6f, 1.3f));
	Mats.Add(LAAsset::MakeMaterial(TowerFolder, TEXT("M_LATowerIron"), FLinearColor(0.16f, 0.17f, 0.2f), 0.4f, 0.7f));
	Mats.Add(LAAsset::MakeMaterial(TowerFolder, TEXT("M_LATowerCloth"), FLinearColor(0.7f, 0.08f, 0.06f), 0.9f, 0.f));
	Mats.Add(LAAsset::MakeMaterial(TowerFolder, TEXT("M_LATowerGlow"), FLinearColor(1.f, 0.7f, 0.2f), 0.3f, 0.f, FLinearColor(2.4f, 1.4f, 0.3f)));
	Mats.Add(LAAsset::MakeMaterial(TowerFolder, TEXT("M_LAArcherGreen"), FLinearColor(0.12f, 0.36f, 0.14f), 0.85f, 0.f));
	Mats.Add(LAAsset::MakeMaterial(TowerFolder, TEXT("M_LAArcherSkin"), FLinearColor(0.88f, 0.66f, 0.5f), 0.8f, 0.f));
	Mats.Add(LAAsset::MakeMaterial(TowerFolder, TEXT("M_LAMineHole"), FLinearColor(0.012f, 0.01f, 0.012f), 1.f, 0.f));
	Mats.Add(LAAsset::MakeMaterial(TowerFolder, TEXT("M_LATowerIce"), FLinearColor(0.55f, 0.85f, 1.f), 0.15f, 0.f, FLinearColor(0.25f, 0.6f, 1.2f)));
	Mats.Add(LAAsset::MakeMaterial(TowerFolder, TEXT("M_LATowerGold"), FLinearColor(1.f, 0.72f, 0.2f), 0.28f, 1.f));
	Mats.Add(LAAsset::MakeMaterial(TowerFolder, TEXT("M_LATowerSnow"), FLinearColor(0.88f, 0.94f, 1.f), 0.7f, 0.f));
	for (UMaterial* Material : Mats)
	{
		if (!Material)
		{
			return 3;
		}
		Material->TwoSided = true;
		Material->PostEditChange();
		if (!LAAsset::Save(Material))
		{
			return 3;
		}
	}
	const TArray<UMaterialInterface*> All(Mats);
	if (!Make(TEXT("SM_LATowerBase"), All, BuildBase, true) || !Make(TEXT("SM_LATowerHead"), All, BuildHead, false) || !Make(TEXT("SM_LATowerSite"), All, BuildSite, false)
		|| !Make(TEXT("SM_LATowerBanner"), All, BuildBanner, false) || !Make(TEXT("SM_LATowerGem"), All, BuildGem, false)
		|| !Make(TEXT("SM_LAArcher"), All, BuildArcher, false) || !Make(TEXT("SM_LAArcherBow"), All, BuildArcherBow, false)
		|| !Make(TEXT("SM_LAArcherHand"), All, BuildArcherHand, false) || !Make(TEXT("SM_LAUnitTube"), All, BuildUnitTube, false) || !Make(TEXT("SM_LAGoldMine"), All, BuildMine, false)
		)
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Turm-Modelle konnten nicht gebaut werden"));
		return 4;
	}
	// Stufen der Sondertürme
	for (int32 Level = 0; Level <= 3; ++Level)
	{
		const bool bOk = Make(*FString::Printf(TEXT("SM_LATowerCannon%d"), Level), All, [Level](UDynamicMesh* M) { BuildCannonCarriage(M, Level); }, false)
			&& Make(*FString::Printf(TEXT("SM_LATowerCannonBarrel%d"), Level), All, [Level](UDynamicMesh* M) { BuildCannonBarrel(M, Level); }, false)
			&& Make(*FString::Printf(TEXT("SM_LATowerFrost%d"), Level), All, [Level](UDynamicMesh* M) { BuildFrostLevel(M, Level); }, false)
			&& (Level < 2 || Make(*FString::Printf(TEXT("SM_LATowerFrostShards%d"), Level), All, [Level](UDynamicMesh* M) { BuildFrostShards(M, Level); }, false))
			&& Make(*FString::Printf(TEXT("SM_LATowerMint%d"), Level), All, [Level](UDynamicMesh* M) { BuildMintStand(M, Level); }, false)
			&& Make(*FString::Printf(TEXT("SM_LATowerMintCoin%d"), Level), All, [Level](UDynamicMesh* M) { BuildMintCoin(M, Level); }, false);
		if (!bOk)
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Turm-Modelle der Stufe %d konnten nicht gebaut werden"), Level);
			return 4;
		}
	}
	if (!Make(TEXT("SM_LATowerCoinBit"), All, BuildCoinBit, false))
	{
		return 4;
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Turm-Modelle gebaut"));
	return 0;
}
