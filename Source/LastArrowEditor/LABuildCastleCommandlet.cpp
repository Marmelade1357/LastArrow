#include "LABuildCastleCommandlet.h"
#include "LAAssetUtils.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/BodySetup.h"
#include "World/LALayout.h"

namespace
{
	const FString CastleFolder = TEXT("/Game/LastArrow/Art/Castle/");
	const FString DuckFolder = TEXT("/Game/LastArrow/Art/Ducks/");

	// Materialplätze der Burg
	constexpr int32 Stone = 0;
	constexpr int32 StoneDark = 1;
	constexpr int32 Roof = 2;
	constexpr int32 Flag = 3;
	constexpr int32 Slit = 4;
	constexpr int32 Wood = 5;
	constexpr int32 Banner = 6;
	constexpr int32 Flame = 7;
	constexpr int32 StoneWarm = 8;
	constexpr int32 Moss = 9;

	using Prim = UGeometryScriptLibrary_MeshPrimitiveFunctions;

	/** Quader mit Mittelpunkt der Grundfläche bei Position, gedreht um Z. */
	void Box(UDynamicMesh* Mesh, int32 Material, const FVector& Base, float Yaw, float X, float Y, float Z)
	{
		// Jeder Quader ist je nach Lage und Größe um 0,3 bis 1,2 cm größer: überlappende Quader haben so nie exakt gleiche
		// Flächen (Z-Fighting, flackernde Kanten an Ecken und Brüstungen)
		const uint32 Hash = HashCombine(HashCombine(GetTypeHash(FVector3f(Base)), GetTypeHash(FVector3f(X, Y, Z))), GetTypeHash(Yaw));
		auto Jitter = [Hash](uint32 Salt) { return 0.3f + 0.9f * float(((Hash ^ (Salt * 2246822519u)) * 2654435761u >> 12) & 1023u) / 1023.f; };
		Prim::AppendBox(Mesh, LAAsset::WithMaterial(Material), FTransform(FRotator(0.f, Yaw, 0.f), Base - FVector(0.f, 0.f, Jitter(4) * 0.4f)),
			X + Jitter(1), Y + Jitter(2), Z + Jitter(3) + Jitter(4) * 0.4f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Base);
	}

	FRandomStream Rng(20261009);

	/** Quader im Rahmen eines gedrehten Wandstücks: Local = (entlang, quer, Höhe) relativ zum Ursprung am Boden. */
	void LBox(UDynamicMesh* Mesh, int32 Material, const FVector& Origin, float Yaw, const FVector& Local, float X, float Y, float Z)
	{
		const FVector Position = Origin + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(Local.X, Local.Y, 0.f)) + FVector(0.f, 0.f, Local.Z);
		Box(Mesh, Material, Position, Yaw, X, Y, Z);
	}

	/** Zufällige Steinsorte; unten im Mauerwerk häufiger Moos. */
	int32 PickStone(float Height01)
	{
		const float R = Rng.FRand();
		if (R < (1.f - Height01) * 0.22f)
		{
			return Moss;
		}
		if (R < 0.55f)
		{
			return Stone;
		}
		return R < 0.8f ? StoneWarm : StoneDark;
	}

	/**
	 * Mauerwerk auf einer Seite eines Wandstücks: Schichten aus Quadern verschiedener Länge und Höhe, Fugen versetzt, jeder Stein
	 * steht ein paar Zentimeter anders vor. FaceY = Lage der Fläche quer zur Wand (Vorzeichen = Blickrichtung nach außen).
	 */
	void Course(UDynamicMesh* Mesh, const FVector& Origin, float Yaw, float Length, float StartZ, float Height, float FaceY)
	{
		const float Sign = FaceY >= 0.f ? 1.f : -1.f;
		float Z = StartZ;
		int32 Row = 0;
		while (Z < Height - 2.f)
		{
			const float CourseHeight = FMath::Min(34.f + Rng.FRand() * 14.f, Height - Z);
			float X = -Length * 0.5f - (Row % 2 == 0 ? 0.f : 30.f + Rng.FRand() * 30.f);
			while (X < Length * 0.5f - 2.f)
			{
				const float BlockLength = 52.f + Rng.FRand() * 56.f;
				const float X0 = FMath::Max(X, -Length * 0.5f);
				const float X1 = FMath::Min(X + BlockLength, Length * 0.5f);
				if (X1 - X0 > 10.f)
				{
					const float Jitter = Rng.FRand() * 7.f;
					const float Depth = 16.f + Jitter;
					const float CenterY = FaceY + Sign * (Jitter - 16.f) * 0.5f;
					LBox(Mesh, PickStone(Z / FMath::Max(Height, 1.f)), Origin, Yaw, FVector((X0 + X1) * 0.5f, CenterY, Z + 1.f),
						X1 - X0 - 3.f, Depth, CourseHeight - 3.f);
				}
				X += BlockLength;
			}
			Z += CourseHeight;
			++Row;
		}
	}

	/** Quader mit Mauerwerk auf allen vier Seiten (Hütten, Türme). */
	void MasonryBox(UDynamicMesh* Mesh, const FVector2D& Center, float SizeX, float SizeY, float Height)
	{
		const FVector Base(Center.X, Center.Y, 0.f);
		Box(Mesh, StoneDark, Base, 0.f, SizeX - 8.f, SizeY - 8.f, Height);
		Course(Mesh, Base, 0.f, SizeX, 0.f, Height, SizeY * 0.5f);
		Course(Mesh, Base, 0.f, SizeX, 0.f, Height, -SizeY * 0.5f);
		Course(Mesh, Base, 90.f, SizeY, 0.f, Height, -SizeX * 0.5f);   // Ost (lokales Y zeigt bei Yaw 90 nach -X)
		Course(Mesh, Base, 90.f, SizeY, 0.f, Height, SizeX * 0.5f);
	}

	/** Brüstung mit Zinnen entlang einer Linie (Mitte der Brüstung), auf der Höhe Z. */
	void Parapet(UDynamicMesh* Mesh, const FVector2D& A, const FVector2D& B, float Z, float ClearStart = 0.f, float ClearEnd = 0.f)
	{
		// Jede Brüstung bekommt eine leicht andere Höhe: wo sich zwei überschneiden, liegen die Oberseiten nie gleich (kein Flackern)
		static int32 Counter = 0;
		const float Lift = (Counter++ % 7) * 1.4f;
		const FVector2D Delta = B - A;
		const float Length = Delta.Size();
		if (Length < 20.f)
		{
			return;
		}
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
		const FVector2D Direction = Delta / Length;
		const FVector2D Middle = (A + B) * 0.5f;
		Box(Mesh, Stone, FVector(Middle.X, Middle.Y, Z - 3.f), Yaw, Length, 34.f, 51.f + Lift);
		// ClearStart/ClearEnd: an einem Eckpfeiler bleibt so viel frei, die erste und letzte Zinne ragen nicht über den Pfeiler hinaus
		const float First = ClearStart > 0.f ? ClearStart + 38.f : 35.f;
		const float Last = ClearEnd > 0.f ? ClearEnd + 38.f : 35.f;
		for (float Offset = First; Offset + Last <= Length; Offset += 140.f)
		{
			const FVector2D Center = A + Direction * Offset;
			Box(Mesh, PickStone(1.f), FVector(Center.X, Center.Y, Z + 48.f + Lift), Yaw, 76.f, 40.f, 38.f);
		}
	}

	/** Seite der Wand, die nach außen (weg vom Hof) zeigt: +1 oder -1 in lokaler Y-Richtung. */
	float OuterSign(const FVector2D& Middle, float Yaw)
	{
		const FVector2D LocalY(-FMath::Sin(FMath::DegreesToRadians(Yaw)), FMath::Cos(FMath::DegreesToRadians(Yaw)));
		return FVector2D::DotProduct(Middle - FVector2D(-9500.f, 0.f), LocalY) >= 0.f ? 1.f : -1.f;
	}

	constexpr float WallThickness = 180.f;
	constexpr float WallHeight = 400.f;

	/** Mauerstück von A nach B: Kern, Mauerwerk auf beiden Seiten, Strebepfeiler und Schießscharten außen. Die Krone ist begehbar. */
	void Wall(UDynamicMesh* Mesh, const FVector2D& A, const FVector2D& B, float TrimA = 0.f, float TrimB = 0.f)
	{
		const FVector2D Delta = B - A;
		const float Length = Delta.Size();
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
		const FVector2D Direction = Delta / Length;
		const FVector2D Middle = (A + B) * 0.5f;
		const FVector Origin(Middle.X, Middle.Y, 0.f);
		const float Outer = OuterSign(Middle, Yaw);

		Box(Mesh, StoneDark, Origin, Yaw, Length, WallThickness - 10.f, WallHeight - 6.f);   // Kern; die Platten darüber bilden den Wehrgang
		// Mauerwerk und Platten enden vor den Türmen (Trim), sonst durchstoßen die Steine deren Haut und flackern
		const float FaceLength = Length - TrimA - TrimB;
		const FVector FaceOrigin = Origin + FVector(Direction.X, Direction.Y, 0.f) * ((TrimA - TrimB) * 0.5f);
		Course(Mesh, FaceOrigin, Yaw, FaceLength, 0.f, WallHeight, WallThickness * 0.5f);
		Course(Mesh, FaceOrigin, Yaw, FaceLength, 0.f, WallHeight, -WallThickness * 0.5f);
		LBox(Mesh, Stone, FaceOrigin, Yaw, FVector(0.f, 0.f, WallHeight - 7.f), FaceLength, WallThickness - 2.f, 6.f);   // Oberseite 399
		// Sockelband unten auf beiden Seiten: die Mauer steht fest im Boden
		for (const float Side : { -1.f, 1.f })
		{
			LBox(Mesh, StoneDark, FaceOrigin, Yaw, FVector(0.f, Side * (WallThickness * 0.5f + 6.f), 0.f), FaceLength, 20.f, 30.f);
		}   // Wehrgang-Platten

		for (float Offset = 280.f; Offset < Length - 120.f; Offset += 560.f)
		{
			const FVector2D Center = A + Direction * Offset;
			// Strebepfeiler außen, vom Boden bis zur Brüstung
			LBox(Mesh, Stone, FVector(Center.X, Center.Y, 0.f), Yaw, FVector(0.f, Outer * (WallThickness * 0.5f + 16.f), 0.f), 70.f, 44.f, WallHeight - 20.f);
			LBox(Mesh, StoneDark, FVector(Center.X, Center.Y, 0.f), Yaw, FVector(0.f, Outer * (WallThickness * 0.5f + 16.f), WallHeight - 20.f), 84.f, 52.f, 20.f);
			const FVector2D Slot = A + Direction * (Offset + 280.f);
			if (Offset + 280.f < Length - 60.f)
			{
				Box(Mesh, Slit, FVector(Slot.X, Slot.Y, 215.f), Yaw, 22.f, WallThickness + 6.f, 90.f);
			}
		}
	}

	/** Brüstung auf der Außenseite einer Mauerlinie von A nach B. */
	void WallParapet(UDynamicMesh* Mesh, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D Delta = B - A;
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X));
		const float Outer = OuterSign((A + B) * 0.5f, Yaw);
		const FVector2D LocalY(-FMath::Sin(FMath::DegreesToRadians(Yaw)), FMath::Cos(FMath::DegreesToRadians(Yaw)));
		const FVector2D Shift = LocalY * Outer * (WallThickness * 0.5f - 18.f);
		Parapet(Mesh, A + Shift, B + Shift, WallHeight);
		// Konsolen unter der Brüstung: kleine Steinzapfen im Abstand von 60 cm, die vor der Mauerflucht stehen
		const float Length = (B - A).Size();
		const FVector2D Direction = (B - A) / FMath::Max(Length, 1.f);
		for (float Offset = 30.f; Offset < Length - 20.f; Offset += 60.f)
		{
			const FVector2D Point = A + Direction * Offset + LocalY * Outer * (WallThickness * 0.5f + 4.f);
			Box(Mesh, StoneDark, FVector(Point.X, Point.Y, WallHeight - 34.f), Yaw, 26.f, 18.f, 34.f);
		}
	}

	/**
	 * Eckturm: Plattform auf Wehrgang-Höhe (begehbar) mit Brüstungsring, der zu den beiden Mauern offen bleibt, in der Mitte ein
	 * Turmstübchen mit rotem Kegeldach. OpenAngles = Richtungen (Grad) der anschließenden Mauern.
	 */
	void Tower(UDynamicMesh* Mesh, const FVector2D& Center, float Radius, const TArray<float>& OpenAngles)
	{
		const FVector Base(Center.X, Center.Y, 0.f);
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(StoneDark), FTransform(Base), Radius - 6.f, WallHeight, 28, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		// Sockel in drei Stufen: breiter Fuß, warmer Mittelring, schmale Kappe (der Turm sitzt so fest im Boden)
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(StoneDark), FTransform(Base), Radius + 34.f, 18.f, 28, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(StoneWarm), FTransform(Base + FVector(0.f, 0.f, 12.f)), Radius + 20.f, 22.f, 28, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(StoneDark), FTransform(Base + FVector(0.f, 0.f, 30.f)), Radius + 12.f, 8.f, 28, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		const int32 Around = FMath::CeilToInt(UE_TWO_PI * Radius / 76.f);
		float Z = 36.f;
		int32 Row = 0;
		while (Z < WallHeight - 2.f)
		{
			const float CourseHeight = FMath::Min(34.f + Rng.FRand() * 14.f, WallHeight - Z);
			for (int32 Index = 0; Index < Around; ++Index)
			{
				const float Angle = UE_TWO_PI * (Index + (Row % 2) * 0.5f) / Around;
				const float Jitter = Rng.FRand() * 7.f;
				const float Depth = 16.f + Jitter;
				const FVector Position = Base + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * (Radius - 16.f + Depth * 0.5f) + FVector(0.f, 0.f, Z + 1.f);
				Box(Mesh, PickStone(Z / WallHeight), Position, FMath::RadiansToDegrees(Angle) + 90.f, UE_TWO_PI * Radius / Around - 3.f, Depth, CourseHeight - 3.f);
			}
			Z += CourseHeight;
			++Row;
		}
		// Fenster im Turmkörper: schmale Scharten mit Steinrahmen und Fensterbank, nur dort, wo keine Mauer anschließt
		for (const float Spot : { 0.f, 60.f, 120.f, 180.f, 240.f, 300.f })
		{
			bool bBlocked = false;
			for (const float Open : OpenAngles)
			{
				bBlocked |= FMath::Abs(FMath::FindDeltaAngleDegrees(Spot, Open)) < 70.f;
			}
			if (bBlocked)
			{
				continue;
			}
			const float Angle = FMath::DegreesToRadians(Spot);
			const FVector Dir(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			for (const float Level : { 170.f, 300.f })
			{
				Box(Mesh, StoneWarm, Base + Dir * (Radius - 4.f) + FVector(0.f, 0.f, Level - 6.f), Spot, 24.f, 56.f, 126.f);       // heller Rahmen
				Box(Mesh, Slit, Base + Dir * (Radius + 4.f) + FVector(0.f, 0.f, Level), Spot, 16.f, 18.f, 96.f);                // schmaler dunkler Spalt
				Box(Mesh, StoneDark, Base + Dir * (Radius + 9.f) + FVector(0.f, 0.f, Level - 16.f), Spot, 20.f, 66.f, 10.f);    // Bank
				Box(Mesh, StoneDark, Base + Dir * (Radius + 8.f) + FVector(0.f, 0.f, Level + 62.f), Spot, 18.f, 62.f, 10.f);    // Sturz
			}
		}
		// Brüstungsring auf der Plattform, offen zu den Mauern
		const int32 Pieces = FMath::CeilToInt(UE_TWO_PI * (Radius - 18.f) / 70.f);
		for (int32 Index = 0; Index < Pieces; ++Index)
		{
			const float AngleDeg = 360.f * (Index + 0.5f) / Pieces;
			bool bOpen = false;
			for (const float Open : OpenAngles)
			{
				const float Diff = FMath::Abs(FMath::FindDeltaAngleDegrees(AngleDeg, Open));
				bOpen |= Diff < FMath::RadiansToDegrees(105.f / Radius);
			}
			if (bOpen)
			{
				continue;
			}
			const float Angle = FMath::DegreesToRadians(AngleDeg);
			const FVector Position = Base + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * (Radius - 20.f) + FVector(0.f, 0.f, WallHeight);
			const float PieceLength = UE_TWO_PI * (Radius - 20.f) / Pieces;
			const float Lift = (Index % 4) * 1.4f;   // benachbarte Stücke überlappen an den Ecken: verschiedene Höhen gegen Flackern
			Box(Mesh, Stone, Position - FVector(0.f, 0.f, 3.f), AngleDeg + 90.f, PieceLength + 4.f, 34.f, 51.f + Lift);
			if (Index % 2 == 0)
			{
				Box(Mesh, PickStone(1.f), Position + FVector(0.f, 0.f, 48.f + Lift), AngleDeg + 90.f, PieceLength, 40.f, 38.f);
			}
		}
		// Turmstübchen mit Dach, Fenstern und Fahne
		const FVector Top = Base + FVector(0.f, 0.f, WallHeight);
		const float Inner = Radius * 0.36f;
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(StoneWarm), FTransform(Top), Inner, 250.f, 16, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(StoneDark), FTransform(Top + FVector(0.f, 0.f, 250.f)), Inner + 14.f, 30.f, 16, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		Prim::AppendCone(Mesh, LAAsset::WithMaterial(Roof), FTransform(Top + FVector(0.f, 0.f, 280.f)), Inner + 34.f, 4.f, 190.f, 16, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		for (int32 Index = 0; Index < 4; ++Index)
		{
			// Rundbogenfenster: tiefe dunkle Öffnung, kräftiger heller Steinrahmen, Bogenkopf aus drei Stufen, Fensterbank und ein Kreuzsteg
			const float AngleDeg = 45.f + 90.f * Index;
			const float Angle = FMath::DegreesToRadians(AngleDeg);
			const FVector Dir(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
			const FVector At = Top + Dir * (Inner - 1.f);
			Box(Mesh, StoneWarm, At + FVector(0.f, 0.f, 70.f), AngleDeg, 12.f, 52.f, 120.f);                       // Rahmen
			Box(Mesh, Slit, At + Dir * 6.f + FVector(0.f, 0.f, 84.f), AngleDeg, 10.f, 30.f, 78.f);                // Öffnung, tief
			Box(Mesh, Slit, At + Dir * 6.f + FVector(0.f, 0.f, 158.f), AngleDeg, 10.f, 20.f, 14.f);               // Bogen: Spitze
			Box(Mesh, StoneWarm, At + Dir * 3.f + FVector(0.f, 0.f, 150.f), AngleDeg, 11.f, 46.f, 12.f);          // Bogen: unten
			Box(Mesh, StoneWarm, At + Dir * 3.f + FVector(0.f, 0.f, 171.f), AngleDeg, 11.f, 30.f, 12.f);          // Bogen: oben
			Box(Mesh, StoneDark, At + Dir * 9.f + FVector(0.f, 0.f, 62.f), AngleDeg, 20.f, 58.f, 8.f);           // Fensterbank
			Box(Mesh, StoneWarm, At + Dir * 8.f + FVector(0.f, 0.f, 112.f), AngleDeg, 6.f, 30.f, 5.f);           // Kreuzsteg
		}
		// Fahnenstange mit leuchtender Spitze
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(StoneDark), FTransform(Top + FVector(0.f, 0.f, 470.f)), 4.f, 110.f, 6, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(Flame), FTransform(Top + FVector(0.f, 0.f, 574.f)), 9.f, 14.f, 10, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
	}

	/** Begehbarer Turm in der Vordermauer: Mauerwerk, Plattform auf Wehrgang-Höhe; Brüstung außen und an den Ecken, offen zum Wehrgang und zur Treppe (-X). */
	void Keep(UDynamicMesh* Mesh, const FVector2D& Center, float Size, float Height)
	{
		MasonryBox(Mesh, Center, Size, Size, Height);
		const float Half = Size * 0.5f;
		const float Inset = 18.f;
		const float Z = Height;
		// Lange Seiten (±Y): offen, wo der Wehrgang durchführt (x ± 90)
		for (const float Side : { -1.f, 1.f })
		{
			const float Y = Center.Y + Side * (Half - Inset);
			Parapet(Mesh, FVector2D(Center.X - Half, Y), FVector2D(Center.X - 90.f, Y), Z, 44.f, 0.f);
			Parapet(Mesh, FVector2D(Center.X + 90.f, Y), FVector2D(Center.X + Half, Y), Z, 0.f, 44.f);
		}
		// Außenseite (+X) geschlossen, Hofseite (-X) offen für die Treppe
		Parapet(Mesh, FVector2D(Center.X + Half - Inset, Center.Y - Half), FVector2D(Center.X + Half - Inset, Center.Y + Half), Z, 44.f, 44.f);
		Parapet(Mesh, FVector2D(Center.X - Half + Inset, Center.Y - Half), FVector2D(Center.X - Half + Inset, Center.Y - 100.f), Z, 44.f, 0.f);
		Parapet(Mesh, FVector2D(Center.X - Half + Inset, Center.Y + 100.f), FVector2D(Center.X - Half + Inset, Center.Y + Half), Z, 0.f, 44.f);
		// Eckpfeiler und Fahne
		for (const float SideX : { -1.f, 1.f })
		{
			for (const float SideY : { -1.f, 1.f })
			{
				// 52 statt 44 breit und leicht eingesenkt: keine Fläche liegt bündig auf Mauerwerk oder Brüstung (das war das Flackern am Fahnenmast)
				Box(Mesh, StoneDark, FVector(Center.X + SideX * (Half - 20.f), Center.Y + SideY * (Half - 20.f), Z - 3.f), 0.f, 52.f, 52.f, 103.f);
			}
		}
		const FVector Pole(Center.X + Half - 30.f, Center.Y + Half - 30.f, Height + 100.f);
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(StoneDark), FTransform(Pole), 5.f, 220.f, 6, 0, true, EGeometryScriptPrimitiveOriginMode::Base);
	}

	/**
	 * Kurze, steile Treppe im Hof hinter einem Turm der Vordermauer: 10 Stufen à 40 Höhe (unter der Schrittgrenze von 45)
	 * und 50 Tiefe steigen von x = -9200 zur Turmrückseite bei x = -8700 auf 400 Höhe (Neigung etwa 39 Grad,
	 * unter der Laufgrenze von 44). Breite 180, mittig hinter dem Turm.
	 */
	void Stairs(UDynamicMesh* Mesh, float CenterY)
	{
		for (int32 Index = 0; Index < 10; ++Index)
		{
			const float X = -8725.f - 50.f * Index;
			Box(Mesh, StoneWarm, FVector(X, CenterY, 0.f), 0.f, 50.f, 180.f, 40.f * (10 - Index));
		}
		// Seitenwangen
		for (const float Side : { -1.f, 1.f })
		{
			Box(Mesh, StoneDark, FVector(-8950.f, CenterY + Side * 100.f, 0.f), 0.f, 500.f, 20.f, 50.f);
		}
	}

	/**
	 * Die Burg der Stufe Stage (0 = drei Tore, 1 = fünf, 2 = sieben; Architektur 8.26). Die Tore liegen bei LALayout::GateY, zwischen je
	 * zwei Toren steht ein begehbarer Turm mit Treppe, ganz außen sitzen die Ecktürme. Stufe 0 erzeugt dieselben Mauerstücke wie
	 * die ursprüngliche Burg.
	 */
	void BuildCastle(UDynamicMesh* Mesh, int32 Stage = 0)
	{
		TArray<float> Gates;
		for (int32 Side = -(1 + Stage); Side <= 1 + Stage; ++Side)
		{
			Gates.Add(float(LALayout::GateY(Side)));
		}
		const float OuterGate = Gates.Last();
		const float CornerY = OuterGate + 800.f;   // Stufe 0: 2000
		const float GateHalf = 250.f;

		// Vordere Mauer: außen ein langes Stück bis zum Eckturm, dann zwischen den Toren je ein begehbarer Turm (Mauerstücke enden an dessen Seitenwänden)
		Wall(Mesh, FVector2D(-8500.f, -CornerY), FVector2D(-8500.f, Gates[0] - GateHalf), 235.f, 0.f);
		TArray<float> Keeps;
		for (int32 Index = 0; Index + 1 < Gates.Num(); ++Index)
		{
			const float Middle = 0.5f * (Gates[Index] + Gates[Index + 1]);
			Keeps.Add(Middle);
			Wall(Mesh, FVector2D(-8500.f, Gates[Index] + GateHalf), FVector2D(-8500.f, Middle - 200.f));
			Wall(Mesh, FVector2D(-8500.f, Middle + 200.f), FVector2D(-8500.f, Gates[Index + 1] - GateHalf));
		}
		Wall(Mesh, FVector2D(-8500.f, Gates.Last() + GateHalf), FVector2D(-8500.f, CornerY), 0.f, 235.f);
		// Seiten und Rückseite
		Wall(Mesh, FVector2D(-10500.f, -CornerY), FVector2D(-8500.f, -CornerY), 235.f, 235.f);
		Wall(Mesh, FVector2D(-10500.f, CornerY), FVector2D(-8500.f, CornerY), 235.f, 235.f);
		Wall(Mesh, FVector2D(-10500.f, -CornerY), FVector2D(-10500.f, CornerY), 235.f, 235.f);

		// Brüstungen: Vordermauer in einem Zug (ohne die Plattformen der begehbaren Türme), Seiten und Rückseite durchgehend
		WallParapet(Mesh, FVector2D(-8500.f, -(CornerY - 240.f)), FVector2D(-8500.f, Keeps[0] - 200.f));
		for (int32 Index = 0; Index + 1 < Keeps.Num(); ++Index)
		{
			WallParapet(Mesh, FVector2D(-8500.f, Keeps[Index] + 200.f), FVector2D(-8500.f, Keeps[Index + 1] - 200.f));
		}
		WallParapet(Mesh, FVector2D(-8500.f, Keeps.Last() + 200.f), FVector2D(-8500.f, CornerY - 240.f));
		WallParapet(Mesh, FVector2D(-10220.f, -CornerY), FVector2D(-8780.f, -CornerY));
		WallParapet(Mesh, FVector2D(-10220.f, CornerY), FVector2D(-8780.f, CornerY));
		WallParapet(Mesh, FVector2D(-10500.f, -(CornerY - 280.f)), FVector2D(-10500.f, CornerY - 280.f));

		// Ecktürme (Radius 280): offen zu den zwei anschließenden Mauern
		Tower(Mesh, FVector2D(-8500.f, -CornerY), 280.f, { 90.f, 180.f });
		Tower(Mesh, FVector2D(-8500.f, CornerY), 280.f, { -90.f, 180.f });
		Tower(Mesh, FVector2D(-10500.f, -CornerY), 280.f, { 90.f, 0.f });
		Tower(Mesh, FVector2D(-10500.f, CornerY), 280.f, { -90.f, 0.f });

		// Begehbare Türme in der Vordermauer zwischen den Toren, mit Treppe im Hof; auf dem linken mittleren startet der Spieler
		for (const float TowerY : Keeps)
		{
			Keep(Mesh, FVector2D(-8500.f, TowerY), 400.f, WallHeight);
			Stairs(Mesh, TowerY);
		}

		// Tore: Pfeiler, Sturz in Wehrgang-Höhe (der Wehrgang führt darüber hinweg), Banner nach außen, Fackeln
		for (const float GateY : Gates)
		{
			for (const float Side : { -1.f, 1.f })
			{
				Box(Mesh, StoneDark, FVector(-8500.f, GateY + Side * 325.f, 0.f), 0.f, 200.f, 150.f, WallHeight + 2.f);   // bis an den begehbaren Turm: sonst klafft dazwischen ein Spalt   // 2 cm über dem Wehrgang: verdeckt die Torrahmen-Oberkante
				Box(Mesh, Wood, FVector(-8500.f + 112.f, GateY + Side * 300.f, 150.f), 0.f, 10.f, 10.f, 130.f);        // Fackelstab
				LAAsset::AppendEllipsoid(Mesh, Flame, FVector(-8500.f + 112.f, GateY + Side * 300.f, 295.f), FVector(13.f, 13.f, 22.f));
			}
			const FVector Origin(-8500.f, GateY, 0.f);
			Box(Mesh, StoneDark, Origin + FVector(0.f, 0.f, 330.f), 0.f, WallThickness - 10.f, 520.f, WallHeight - 336.f);
			Course(Mesh, Origin, 90.f, 520.f, 330.f, WallHeight, WallThickness * 0.5f);
			Course(Mesh, Origin, 90.f, 520.f, 330.f, WallHeight, -WallThickness * 0.5f);
			Box(Mesh, Stone, Origin + FVector(0.f, 0.f, WallHeight - 5.f), 0.f, WallThickness - 2.f, 500.f, 6.f);   // Oberseite 401, genau über dem Tor, ohne Überlappung mit den Wehrgang-Platten
			if (GateY != 0.f)
			{
				// Banner an der Mauer außen neben dem Tor (nach außen und zum Hof)
				const float OuterY = GateY + (GateY < 0.f ? -475.f : 475.f);   // zwischen Torpfeiler und Eckturm, nicht im Turm versteckt
				Box(Mesh, Banner, FVector(-8500.f + WallThickness * 0.5f + 6.f, OuterY, 190.f), 0.f, 6.f, 100.f, 170.f);
				Box(Mesh, Banner, FVector(-8500.f - WallThickness * 0.5f - 6.f, OuterY, 190.f), 0.f, 6.f, 100.f, 170.f);
			}
		}

		// Je Ausbaustufe prunkvoller: goldene Zierspitzen auf den Ecktürmen und große Banner an den begehbaren Türmen
		if (Stage > 0)
		{
			for (const float TowerY : Keeps)
			{
				if (FMath::Abs(TowerY) < 700.f)
				{
					continue;
				}
				for (const float Side : { -1.f, 1.f })
				{
					Box(Mesh, Banner, FVector(-8500.f + 200.f + 8.f, TowerY + Side * 130.f, 150.f), 0.f, 8.f, 110.f, 230.f);   // Banner an der Vorderseite des Turms
				}
			}
			for (const float CornerSide : { -1.f, 1.f })
			{
				Prim::AppendCone(Mesh, LAAsset::WithMaterial(Flame), FTransform(FVector(-8500.f, CornerSide * CornerY, WallHeight + 470.f + 190.f)), 22.f, 2.f, 70.f, 8, 1, true, EGeometryScriptPrimitiveOriginMode::Base);   // Zierspitze am Dach
			}
		}

		// Kaserne und Waffenkammer an den Hofmauern, Brunnen, Fässer und Kisten
		auto Building = [&](const FVector2D& Center, float SizeX, float SizeY, float BuildingHeight)
		{
			MasonryBox(Mesh, Center, SizeX, SizeY, BuildingHeight);
			Box(Mesh, StoneDark, FVector(Center.X, Center.Y, 0.f), 0.f, SizeX + 24.f, SizeY + 24.f, 34.f);
			Prim::AppendCone(Mesh, LAAsset::WithMaterial(Roof), FTransform(FRotator(0.f, 45.f, 0.f), FVector(Center.X, Center.Y, BuildingHeight)),
				FMath::Max(SizeX, SizeY) * 0.78f, 14.f, BuildingHeight * 0.7f, 4, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
			// Tür in Spielergröße (Spielfigur: 184 cm hoch, 80 cm breit), mit Sturz und Schwelle
			Box(Mesh, Wood, FVector(Center.X + SizeX * 0.5f + 8.f, Center.Y, 34.f), 0.f, 14.f, 150.f, 226.f);
			Box(Mesh, StoneDark, FVector(Center.X + SizeX * 0.5f + 10.f, Center.Y, 254.f), 0.f, 24.f, 190.f, 18.f);
			Box(Mesh, StoneDark, FVector(Center.X + SizeX * 0.5f + 14.f, Center.Y, 24.f), 0.f, 40.f, 190.f, 12.f);
			// Fenster rechts und links der Tür
			for (const float Side : { -1.f, 1.f })
			{
				Box(Mesh, Slit, FVector(Center.X + SizeX * 0.5f + 4.f, Center.Y + Side * SizeY * 0.3f, BuildingHeight * 0.45f), 0.f, 8.f, 50.f, 80.f);
			}
		};
		// Kaserne und Waffenkammer stehen an den Seitenmauern: sie wandern mit den Mauern nach aussen, wenn die Burg waechst
		// Häuser in Spielergröße: Wände 300 cm (Mauer 235), Tür 226 cm hoch; sie stehen in der Rückecke, ohne die Goldminen zu berühren
		const float SideY = CornerY - 430.f;   // Stufe 0: 1570
		// Die zwei Häuser sind jetzt Tripo-Modelle (ALACastleFlags::Rebuild stellt sie auf); ohne das Modell fehlen sie
		(void)Building;
		LAAsset::AppendTube(Mesh, StoneDark, FVector(-9200.f, 950.f, 0.f), FVector(-9200.f, 950.f, 70.f), 85.f, 12);   // Brunnen
		LAAsset::AppendTube(Mesh, Slit, FVector(-9200.f, 950.f, 68.f), FVector(-9200.f, 950.f, 72.f), 60.f, 12);
		const float Off = CornerY - 2000.f;   // die Ecken liegen bei groesserer Burg weiter aussen
		for (const FVector2D& Barrel : { FVector2D(-8800.f, 1750.f + Off), FVector2D(-8730.f, 1690.f + Off), FVector2D(-8810.f, 1630.f + Off), FVector2D(-10250.f, 380.f), FVector2D(-10250.f, 300.f) })
		{
			LAAsset::AppendTube(Mesh, Wood, FVector(Barrel.X, Barrel.Y, 0.f), FVector(Barrel.X, Barrel.Y, 85.f), 38.f, 10);
			LAAsset::AppendTube(Mesh, StoneDark, FVector(Barrel.X, Barrel.Y, 55.f), FVector(Barrel.X, Barrel.Y, 63.f), 40.f, 10);
		}
		for (const FVector2D& Crate : { FVector2D(-8780.f, -1750.f - Off), FVector2D(-8780.f, -1660.f - Off), FVector2D(-10250.f, -380.f) })
		{
			Box(Mesh, Wood, FVector(Crate.X, Crate.Y, 0.f), 12.f, 80.f, 80.f, 80.f);
		}

		// Je Ausbaustufe wird der Hof voller: Zelte mit Tisch an der Rueckwand, Uebungspuppen davor, Heuballen dazwischen
		for (const float Side : { -1.f, 1.f })
		{
			for (float Y = 1900.f; Y <= SideY - 500.f; Y += 1100.f)
			{
				const float TentY = Side * Y;
				const float TentX = -10230.f;
				for (const float Dx : { -150.f, 150.f })
				{
					for (const float Dy : { -150.f, 150.f })
					{
						LAAsset::AppendTube(Mesh, Wood, FVector(TentX + Dx, TentY + Dy, 0.f), FVector(TentX + Dx, TentY + Dy, 150.f), 7.f, 6);
					}
				}
				Prim::AppendCone(Mesh, LAAsset::WithMaterial(Roof), FTransform(FRotator(0.f, 45.f, 0.f), FVector(TentX, TentY, 140.f)), 250.f, 8.f, 120.f, 4, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
				Box(Mesh, Wood, FVector(TentX + 40.f, TentY, 0.f), 0.f, 70.f, 230.f, 70.f);               // Tisch
				Box(Mesh, Banner, FVector(TentX + 160.f, TentY, 95.f), 0.f, 6.f, 200.f, 55.f);              // Behang an der Vorderkante
				LAAsset::AppendEllipsoid(Mesh, Flame, FVector(TentX + 40.f, TentY - 60.f, 80.f), FVector(12.f, 12.f, 12.f));   // Laterne auf dem Tisch
				// Uebungspuppe davor: Pfosten, Querholz, Strohkopf, rote Zielscheibe
				const FVector Dummy(-9050.f, Side * (Y + 550.f), 0.f);
				Box(Mesh, Wood, Dummy, 0.f, 14.f, 14.f, 125.f);
				Box(Mesh, Wood, Dummy + FVector(0.f, 0.f, 88.f), 0.f, 10.f, 96.f, 10.f);
				LAAsset::AppendEllipsoid(Mesh, StoneWarm, Dummy + FVector(0.f, 0.f, 138.f), FVector(17.f, 17.f, 19.f));
				LAAsset::AppendTube(Mesh, Flag, Dummy + FVector(8.f, 0.f, 70.f), Dummy + FVector(12.f, 0.f, 70.f), 30.f, 12);
				// Heuballen
				Box(Mesh, StoneWarm, FVector(-9800.f, Side * (Y + 250.f), 0.f), 25.f, 90.f, 60.f, 55.f);
				Box(Mesh, StoneWarm, FVector(-9790.f, Side * (Y + 330.f), 55.f), 10.f, 80.f, 55.f, 45.f);
			}
		}

		// Hofboden: dunkler Grund mit unregelmäßigen Steinplatten
		Box(Mesh, StoneDark, FVector(-9500.f, 0.f, 0.f), 0.f, 2000.f, 2.f * CornerY, 6.f);
		for (float X = -10440.f; X < -8560.f; X += 110.f)
		{
			for (float Y = -(CornerY - 60.f); Y < CornerY - 60.f; Y += 110.f)
			{
				if (Rng.FRand() < 0.18f)
				{
					continue;   // Lücken zeigen den dunklen Grund
				}
				Box(Mesh, PickStone(0.6f), FVector(X + Rng.FRand() * 8.f, Y + Rng.FRand() * 8.f, 6.f), Rng.FRand() * 14.f - 7.f, 90.f + Rng.FRand() * 16.f, 90.f + Rng.FRand() * 16.f, 1.5f + Rng.FRand() * 2.5f);
			}
		}
	}

	/**
	 * Holztor im Maßstab der Kollisionsbox (100 x 600 x 500), Mitte im Ursprung. 0 = Holz, 1 = dunkles Holz, 2 = Eisen.
	 * Stage 0 = heil; 1 = Risse; 2 = Risse, drei Bretter fehlen, drei sind abgebrochen; 3 = kurz vor dem Bruch
	 * (acht Bretter fehlen, vier abgebrochen, drei schief, mittleres Eisenband weg).
	 */
	/** Haus des Burghofs: Mauerkörper, Sockel, Pyramidendach, Tür in Spielergröße und zwei Fenster. Ursprung = Mitte am Boden, Tür nach +X. */
	void BuildHouse(UDynamicMesh* Mesh, float SizeX, float SizeY, float BuildingHeight)
	{
		const FVector2D Center(0.0, 0.0);
		MasonryBox(Mesh, Center, SizeX, SizeY, BuildingHeight);
		Box(Mesh, StoneDark, FVector(0.f, 0.f, 0.f), 0.f, SizeX + 24.f, SizeY + 24.f, 34.f);
		Prim::AppendCone(Mesh, LAAsset::WithMaterial(Roof), FTransform(FRotator(0.f, 45.f, 0.f), FVector(0.f, 0.f, BuildingHeight)),
			FMath::Max(SizeX, SizeY) * 0.78f, 14.f, BuildingHeight * 0.7f, 4, 1, true, EGeometryScriptPrimitiveOriginMode::Base);
		Box(Mesh, Wood, FVector(SizeX * 0.5f + 8.f, 0.f, 34.f), 0.f, 14.f, 150.f, 226.f);
		Box(Mesh, StoneDark, FVector(SizeX * 0.5f + 10.f, 0.f, 254.f), 0.f, 24.f, 190.f, 18.f);
		Box(Mesh, StoneDark, FVector(SizeX * 0.5f + 14.f, 0.f, 24.f), 0.f, 40.f, 190.f, 12.f);
		for (const float Side : { -1.f, 1.f })
		{
			Box(Mesh, Slit, FVector(SizeX * 0.5f + 4.f, Side * SizeY * 0.3f, BuildingHeight * 0.45f), 0.f, 8.f, 50.f, 80.f);
		}
	}

	void BuildGate(UDynamicMesh* Mesh, int32 Stage)
	{
		const TSet<int32> Missing = Stage == 2 ? TSet<int32>({ 3, 8, 13 }) : (Stage == 3 ? TSet<int32>({ 2, 3, 6, 9, 10, 13, 14, 17 }) : TSet<int32>());
		const TSet<int32> Broken = Stage == 2 ? TSet<int32>({ 5, 11, 16 }) : (Stage == 3 ? TSet<int32>({ 4, 8, 11, 16 }) : TSet<int32>());
		const TSet<int32> Crooked = Stage == 3 ? TSet<int32>({ 5, 12, 18 }) : TSet<int32>();

		for (int32 Plank = 0; Plank < 20; ++Plank)
		{
			if (Missing.Contains(Plank))
			{
				continue;
			}
			const float Y = -285.f + Plank * 30.f;
			const int32 Material = (Plank % 2 == 0) ? 0 : 1;
			const bool bBroken = Broken.Contains(Plank);
			const float Height = bBroken ? 280.f : 480.f;
			const float CenterZ = bBroken ? -100.f : 0.f;   // abgebrochene Bretter reichen nur noch von unten hoch
			const FQuat Tilt = Crooked.Contains(Plank) ? FQuat(FVector::XAxisVector, FMath::DegreesToRadians(8.f)) : FQuat::Identity;
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(Material), FTransform(Tilt, FVector(0.f, Y, CenterZ)), 80.f, 28.f, Height, 0, 0, 0,
				EGeometryScriptPrimitiveOriginMode::Center);
		}
		for (const float Z : { -150.f, 0.f, 150.f })
		{
			if (Stage == 3 && Z == 0.f)
			{
				continue;   // das mittlere Eisenband ist gerissen
			}
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(2), FTransform(FVector(0.f, 0.f, Z)), 92.f, 590.f, 34.f, 0, 0, 0,
				EGeometryScriptPrimitiveOriginMode::Center);
		}
		for (const float Y : { -300.f, 300.f })
		{
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(2), FTransform(FVector(0.f, Y, 0.f)), 100.f, 36.f, 500.f, 0, 0, 0,
				EGeometryScriptPrimitiveOriginMode::Center);
		}
		Prim::AppendBox(Mesh, LAAsset::WithMaterial(2), FTransform(FVector(0.f, 0.f, 224.f)), 100.f, 600.f, 36.f, 0, 0, 0,
			EGeometryScriptPrimitiveOriginMode::Center);

		// Risse: dunkle, schräge Striche, die ein wenig aus den Brettern herausstehen; je Stufe mehr
		struct FCrack { float Y; float Z; float Roll; float Length; };
		const FCrack Cracks[] = {
			{ -60.f, 80.f, 25.f, 90.f }, { -30.f, 20.f, -20.f, 70.f }, { -10.f, -60.f, 30.f, 80.f },
			{ 100.f, 120.f, -25.f, 90.f }, { 130.f, 40.f, 20.f, 70.f }, { -140.f, -110.f, -28.f, 90.f },
			{ 60.f, -140.f, 22.f, 80.f }, { -200.f, 100.f, 18.f, 70.f }, { 200.f, -40.f, -24.f, 90.f },
			{ -100.f, 170.f, -20.f, 70.f }, { 20.f, 190.f, 26.f, 80.f }, { 150.f, -190.f, -18.f, 70.f }
		};
		const int32 CrackCount = Stage == 0 ? 0 : (Stage == 1 ? 5 : (Stage == 2 ? 9 : 12));
		for (int32 Index = 0; Index < CrackCount; ++Index)
		{
			const FCrack& Crack = Cracks[Index];
			const FQuat Slant(FVector::XAxisVector, FMath::DegreesToRadians(Crack.Roll));
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(1), FTransform(Slant, FVector(0.f, Crack.Y, Crack.Z)), 86.f, 5.f, Crack.Length, 0, 0, 0,
				EGeometryScriptPrimitiveOriginMode::Center);
		}
	}

	/** Schatztruhe mit Goldhaufen, Fuß am Boden (150 x 100 x etwa 130). 0 = Holz, 1 = Eisen, 2 = Gold. */
	void BuildVault(UDynamicMesh* Mesh)
	{
		Prim::AppendBox(Mesh, LAAsset::WithMaterial(0), FTransform(FVector::ZeroVector), 150.f, 100.f, 70.f, 0, 0, 0,
			EGeometryScriptPrimitiveOriginMode::Base);
		LAAsset::AppendTube(Mesh, 0, FVector(-75.f, 0.f, 70.f), FVector(75.f, 0.f, 70.f), 50.f, 12);
		for (const float X : { -48.f, 48.f })
		{
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(1), FTransform(FVector(X, 0.f, 0.f)), 14.f, 104.f, 74.f, 0, 0, 0,
				EGeometryScriptPrimitiveOriginMode::Base);
			LAAsset::AppendTube(Mesh, 1, FVector(X - 7.f, 0.f, 70.f), FVector(X + 7.f, 0.f, 70.f), 52.f, 12);
		}
		// Goldhaufen quillt aus der Truhe, dazu verstreute Münzen
		LAAsset::AppendEllipsoid(Mesh, 2, FVector(0.f, 0.f, 100.f), FVector(62.f, 40.f, 32.f));
		LAAsset::AppendEllipsoid(Mesh, 2, FVector(-32.f, 10.f, 118.f), FVector(26.f, 24.f, 22.f));
		LAAsset::AppendEllipsoid(Mesh, 2, FVector(34.f, -8.f, 116.f), FVector(28.f, 24.f, 20.f));
		LAAsset::AppendEllipsoid(Mesh, 2, FVector(0.f, 0.f, 132.f), FVector(22.f, 20.f, 18.f));
		LAAsset::AppendEllipsoid(Mesh, 2, FVector(-92.f, 32.f, 9.f), FVector(28.f, 28.f, 9.f));
		LAAsset::AppendEllipsoid(Mesh, 2, FVector(96.f, -28.f, 8.f), FVector(26.f, 26.f, 8.f));
		LAAsset::AppendEllipsoid(Mesh, 2, FVector(66.f, 62.f, 6.f), FVector(20.f, 20.f, 6.f));
	}

	/**
	 * Händlerstand (Architektur 8.9): Holzverschlag mit Theke, gestreiftem Vordach, Regalen, Waren und Münzschild. Die Front zeigt
	 * nach +X (der Actor dreht ihn zur Hofmitte). Material: 0 Holz, 1 dunkles Holz, 2 Rot, 3 Creme, 4 Gold, 5 Eisen, 6 Blau.
	 * Grundfläche etwa 400 breit (Y) mal 260 tief (X), Rückwand bei X = -110.
	 */
	/**
	 * Herz des Schlosses: das gemalte Kinderherz als dickes, glattes Kissen. Eine feine Kugel wird auf die klassische Herzkurve
	 * gelegt; die Dicke folgt einem Superellipsen-Profil (flache Vorder- und Rückseite, rund abgerundeter Rand). Symmetrisch, ohne
	 * Beiwerk. Form in der YZ-Ebene, zeigt nach +X, Mitte im Ursprung, etwa 100 breit. Material 0.
	 */
	void BuildHeart(UDynamicMesh* Mesh)
	{
		Prim::AppendSphereLatLong(Mesh, LAAsset::WithMaterial(0), FTransform::Identity, 1.f, 128, 72);
		Mesh->EditMesh([](UE::Geometry::FDynamicMesh3& Dynamic)
		{
			constexpr double Scale = 3.3;
			constexpr double Thickness = 2.5;   // flach wie ein gemaltes Herz: es dreht sich im Spiel immer zum Spieler
			for (const int32 VertexId : Dynamic.VertexIndicesItr())
			{
				const FVector3d Direction = Dynamic.GetVertex(VertexId).GetSafeNormal();
				const double U = FMath::Acos(FMath::Clamp(Direction.Z, -1.0, 1.0));
				const double T = FMath::Atan2(Direction.Y, Direction.X);
				// Klassische Herzkurve, Lappen etwas breiter und die Einkerbung oben tiefer (wie das gemalte Herz)
				const double Width = 17.0 * FMath::Pow(FMath::Sin(T), 3.0);
				const double Cleft = 5.5 * FMath::Exp(-FMath::Square(T / 0.34)) + 5.5 * FMath::Exp(-FMath::Square((T - UE_DOUBLE_TWO_PI) / 0.34));
				const double Height = 13.0 * FMath::Cos(T) - 5.0 * FMath::Cos(2.0 * T) - 2.0 * FMath::Cos(3.0 * T) - FMath::Cos(4.0 * T) - Cleft;
				const double Ring = FMath::Sin(U);   // 0 in der Mitte der Vorder- und Rückseite, 1 am Rand
				// Superellipse: bei kleinem Ring fast flach, am Rand steil abgerundet
				const double Profile = FMath::Pow(FMath::Max(0.0, 1.0 - FMath::Pow(Ring, 3.2)), 1.0 / 3.2);
				const double Side = FMath::Cos(U) >= 0.0 ? 1.0 : -1.0;
				Dynamic.SetVertex(VertexId, FVector3d(Side * Profile * Thickness, Width * Ring * Scale, (Height + 2.0) * Ring * Scale));
			}
		});
		// Glanzlicht wie beim gemalten Herz: ein heller, flacher Fleck auf dem linken Lappen (Material 1, leuchtet weiß)
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(2.8f, -27.f, 30.f), FVector(0.8f, 11.f, 6.5f), FQuat(FVector::XAxisVector, FMath::DegreesToRadians(-38.f)), 14);
		LAAsset::AppendEllipsoid(Mesh, 1, FVector(2.8f, -10.f, 40.f), FVector(0.8f, 3.f, 3.f), FQuat::Identity, 10);
	}

	void BuildShop(UDynamicMesh* Mesh)
	{
		auto B = [Mesh](int32 Mat, float X, float Y, float Z, float SX, float SY, float SZ, float Yaw = 0.f)
		{
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(Mat), FTransform(FRotator(0.f, Yaw, 0.f), FVector(X, Y, Z)), SX, SY, SZ, 0, 0, 0,
				EGeometryScriptPrimitiveOriginMode::Base);
		};
		B(1, 0.f, 0.f, 0.f, 260.f, 400.f, 8.f);                  // Bretterboden
		B(0, -104.f, 0.f, 8.f, 12.f, 400.f, 240.f);              // Rückwand
		for (const float Side : { -1.f, 1.f })
		{
			B(0, -10.f, Side * 194.f, 8.f, 200.f, 12.f, 240.f);  // Seitenwände
			B(1, 130.f, Side * 190.f, 8.f, 14.f, 14.f, 205.f);   // Vorderpfosten
		}
		B(0, 100.f, 0.f, 8.f, 44.f, 370.f, 100.f);               // Theke
		B(1, 100.f, 0.f, 108.f, 58.f, 386.f, 8.f);               // Thekenplatte
		// Regale an der Rückwand mit Waren
		for (const float Z : { 80.f, 150.f })
		{
			B(1, -80.f, 0.f, Z, 40.f, 360.f, 6.f);
		}
		for (int32 i = 0; i < 6; ++i)
		{
			const float Y = -150.f + i * 60.f;
			LAAsset::AppendEllipsoid(Mesh, i % 3 == 0 ? 6 : (i % 3 == 1 ? 2 : 4), FVector(-80.f, Y, 100.f), FVector(13.f, 13.f, 17.f));   // Tränke und Äpfel
			LAAsset::AppendEllipsoid(Mesh, i % 2 == 0 ? 4 : 3, FVector(-80.f, Y + 20.f, 170.f), FVector(12.f, 12.f, 12.f));
		}
		// Waren auf der Theke: Fässer, Kiste, Münzstapel
		for (const float Y : { -140.f, -100.f })
		{
			LAAsset::AppendTube(Mesh, 0, FVector(100.f, Y, 116.f), FVector(100.f, Y, 166.f), 17.f, 10);
		}
		B(0, 100.f, 120.f, 116.f, 44.f, 44.f, 34.f, 15.f);
		for (int32 i = 0; i < 4; ++i)
		{
			LAAsset::AppendTube(Mesh, 4, FVector(100.f, 20.f, 116.f + i * 5.f), FVector(100.f, 20.f, 120.f + i * 5.f), 15.f, 12);
		}
		LAAsset::AppendEllipsoid(Mesh, 4, FVector(100.f, 20.f, 142.f), FVector(15.f, 15.f, 6.f));
		// Gestreiftes Vordach: nach vorn geneigt, neun Streifen rot und creme
		const float Pitch = -14.f;
		for (int32 i = 0; i < 9; ++i)
		{
			const float Y = -198.f + i * 44.f + 22.f;
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(i % 2 == 0 ? 2 : 3), FTransform(FRotator(Pitch, 0.f, 0.f), FVector(10.f, Y, 238.f)),
				290.f, 44.f, 6.f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Center);
		}
		// Zackenrand vorn
		for (int32 i = 0; i < 9; ++i)
		{
			const float Y = -198.f + i * 44.f + 22.f;
			Prim::AppendBox(Mesh, LAAsset::WithMaterial(i % 2 == 0 ? 3 : 2), FTransform(FRotator(Pitch, 0.f, 0.f), FVector(150.f, Y, 207.f)),
				12.f, 44.f, 26.f, 0, 0, 0, EGeometryScriptPrimitiveOriginMode::Center);
		}
		// Münzschild an Ketten
		for (const float Y : { -22.f, 22.f })
		{
			LAAsset::AppendTube(Mesh, 5, FVector(140.f, Y, 205.f), FVector(150.f, Y, 178.f), 1.6f, 6);
		}
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(4), FTransform(FRotator(90.f, 0.f, 0.f), FVector(156.f, 0.f, 150.f)), 30.f, 6.f, 20, 0, true,
			EGeometryScriptPrimitiveOriginMode::Center);
		Prim::AppendCylinder(Mesh, LAAsset::WithMaterial(1), FTransform(FRotator(90.f, 0.f, 0.f), FVector(160.f, 0.f, 150.f)), 14.f, 4.f, 16, 0, true,
			EGeometryScriptPrimitiveOriginMode::Center);
		// Fahne in Blau am Pfosten
		B(6, 128.f, 190.f, 150.f, 4.f, 60.f, 70.f);
	}
}

int32 ULABuildCastleCommandlet::Main(const FString& Params)
{
	UMaterial* StoneMat = LAAsset::MakeNoiseMaterial(CastleFolder, TEXT("M_LAStone"), FLinearColor(0.44f, 0.32f, 0.18f), FLinearColor(0.66f, 0.50f, 0.29f), 0.9f, 0.03f);   // warmes Sandsteinbeige wie die Tripo-Teile
	UMaterial* StoneDarkMat = LAAsset::MakeNoiseMaterial(CastleFolder, TEXT("M_LAStoneDark"), FLinearColor(0.31f, 0.19f, 0.09f), FLinearColor(0.50f, 0.33f, 0.16f), 0.95f, 0.04f);
	UMaterial* StoneWarmMat = LAAsset::MakeNoiseMaterial(CastleFolder, TEXT("M_LAStoneWarm"), FLinearColor(0.52f, 0.38f, 0.21f), FLinearColor(0.76f, 0.58f, 0.34f), 0.9f, 0.035f);
	UMaterial* MossMat = LAAsset::MakeNoiseMaterial(CastleFolder, TEXT("M_LAStoneMoss"), FLinearColor(0.17f, 0.30f, 0.07f), FLinearColor(0.32f, 0.50f, 0.13f), 0.95f, 0.05f);
	UMaterial* SlitMat = LAAsset::MakeMaterial(CastleFolder, TEXT("M_LASlit"), FLinearColor(0.015f, 0.015f, 0.02f), 1.f, 0.f);
	UMaterial* BannerMat = LAAsset::MakeMaterial(CastleFolder, TEXT("M_LABanner"), FLinearColor(0.38f, 0.06f, 0.03f), 0.8f, 0.f);
	UMaterial* FlameMat = LAAsset::MakeMaterial(CastleFolder, TEXT("M_LAFlame"), FLinearColor(1.f, 0.55f, 0.1f), 0.5f, 0.f, FLinearColor(3.f, 1.3f, 0.2f));
	UMaterial* RoofMat = LAAsset::MakeBandedMaterial(CastleFolder, TEXT("M_LARoof"), FLinearColor(0.8f, 0.22f, 0.08f), 0.7f, 0.32f);   // Ziegelreihen
	UMaterial* FlagMat = LAAsset::MakeMaterial(CastleFolder, TEXT("M_LAFlag"), FLinearColor(0.85f, 0.2f, 0.07f), 0.8f, 0.f);
	UMaterial* WoodMat = LAAsset::MakeMaterial(CastleFolder, TEXT("M_LAGateWood"), FLinearColor(0.5f, 0.27f, 0.1f), 0.8f, 0.f);
	UMaterial* WoodDarkMat = LAAsset::MakeMaterial(CastleFolder, TEXT("M_LAGateWoodDark"), FLinearColor(0.3f, 0.17f, 0.07f), 0.85f, 0.f);
	UMaterial* IronMat = LAAsset::MakeMaterial(CastleFolder, TEXT("M_LAIron"), FLinearColor(0.18f, 0.18f, 0.2f), 0.5f, 0.8f);
	UMaterial* GrassMat = LAAsset::MakeNoiseMaterial(CastleFolder, TEXT("M_LAGrass"), FLinearColor(0.09f, 0.33f, 0.06f), FLinearColor(0.36f, 0.66f, 0.16f), 0.95f, 0.0016f);
	UMaterial* PathMat = LAAsset::MakeNoiseMaterial(CastleFolder, TEXT("M_LAPath"), FLinearColor(0.13f, 0.08f, 0.04f), FLinearColor(0.3f, 0.2f, 0.1f), 1.f, 0.012f);
	UMaterial* CreamMat = LAAsset::MakeMaterial(CastleFolder, TEXT("M_LAShopCream"), FLinearColor(0.9f, 0.84f, 0.66f), 0.85f, 0.f);
	LAAsset::Save(CreamMat);
	UMaterial* GoldMat = LoadObject<UMaterial>(nullptr, *(DuckFolder + TEXT("M_LAGold.M_LAGold")), nullptr, LOAD_Quiet | LOAD_NoWarn);
	for (UMaterial* Material : { StoneMat, StoneDarkMat, StoneWarmMat, MossMat, RoofMat, FlagMat, WoodMat, WoodDarkMat, IronMat, GrassMat, PathMat, SlitMat, BannerMat, FlameMat })
	{
		if (!Material || !LAAsset::Save(Material))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("Material konnte nicht gespeichert werden"));
			return 1;
		}
	}
	if (!GoldMat)
	{
		UE_LOG(LAAsset::LogLAAsset, Error, TEXT("M_LAGold fehlt: zuerst LABuildDucks ausführen"));
		return 2;
	}

	UDynamicMesh* CastleGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	BuildCastle(CastleGeometry, 0);
	UStaticMesh* Castle = LAAsset::CreateStaticMesh(CastleFolder, TEXT("SM_LACastle"), CastleGeometry, { StoneMat, StoneDarkMat, RoofMat, FlagMat, SlitMat, WoodMat, BannerMat, FlameMat, StoneWarmMat, MossMat });
	// Ausgebaute Burgen: dieselbe Bauweise, mehr Tore (Stufe 1: fünf, Stufe 2: sieben)
	UStaticMesh* CastleStages[2] = { nullptr, nullptr };
	for (int32 Stage = 1; Stage <= LALayout::MaxStage; ++Stage)
	{
		UDynamicMesh* StageGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
		BuildCastle(StageGeometry, Stage);
		CastleStages[Stage - 1] = LAAsset::CreateStaticMesh(CastleFolder, *FString::Printf(TEXT("SM_LACastleS%d"), Stage), StageGeometry, { StoneMat, StoneDarkMat, RoofMat, FlagMat, SlitMat, WoodMat, BannerMat, FlameMat, StoneWarmMat, MossMat });
	}

	// Fahne: Gitter in der YZ-Ebene, Stangenseite bei y = 0, Tuch nach +Y; UV.x läuft von der Stange zum freien Ende (Material lässt es flattern)
	UMaterial* FlagWaveMat = LAAsset::MakeMaterial(CastleFolder, TEXT("M_LAFlagWave"), FLinearColor(0.85f, 0.08f, 0.08f), 0.8f, 0.f);
	LAAsset::AddFlagWave(FlagWaveMat, 16.f, 3.2f, 4.5f);
	LAAsset::Save(FlagWaveMat);
	UDynamicMesh* FlagGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	Prim::AppendRectangleXY(FlagGeometry, LAAsset::WithMaterial(0), FTransform(FRotationMatrix::MakeFromXY(FVector(0.f, 1.f, 0.f), FVector(0.f, 0.f, 1.f)).ToQuat(), FVector(0.f, 55.f, 0.f)), 110.f, 60.f, 14, 4);
	UStaticMesh* FlagMesh = LAAsset::CreateStaticMesh(CastleFolder, TEXT("SM_LAFlag"), FlagGeometry, { FlagWaveMat }, false);
	if (FlagMesh)
	{
		FlagMesh->NaniteSettings.bEnabled = false;   // Nanite kann hier kein Vertex-Flattern
		FlagMesh->PostEditChange();
		LAAsset::Save(FlagMesh);
	}

	UDynamicMesh* GateGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	BuildGate(GateGeometry, 0);
	UStaticMesh* Gate = LAAsset::CreateStaticMesh(CastleFolder, TEXT("SM_LAGate"), GateGeometry, { WoodMat, WoodDarkMat, IronMat });
	UStaticMesh* GateDamaged[3] = { nullptr, nullptr, nullptr };
	for (int32 Stage = 1; Stage <= 3; ++Stage)
	{
		UDynamicMesh* DamagedGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
		BuildGate(DamagedGeometry, Stage);
		GateDamaged[Stage - 1] = LAAsset::CreateStaticMesh(CastleFolder, FString::Printf(TEXT("SM_LAGateDamaged%d"), Stage), DamagedGeometry, { WoodMat, WoodDarkMat, IronMat });
	}

	UDynamicMesh* VaultGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	BuildVault(VaultGeometry);
	UStaticMesh* Vault = LAAsset::CreateStaticMesh(CastleFolder, TEXT("SM_LAVault"), VaultGeometry, { WoodMat, IronMat, GoldMat });

	UMaterial* HeartMat = LAAsset::MakeMaterial(CastleFolder, TEXT("M_LAHeart"), FLinearColor(0.72f, 0.015f, 0.04f), 0.3f, 0.f, FLinearColor(0.5f, 0.02f, 0.04f));
	LAAsset::Save(HeartMat);
	UMaterial* HeartVesselMat = LAAsset::MakeMaterial(CastleFolder, TEXT("M_LAHeartShine"), FLinearColor(1.f, 0.92f, 0.92f), 0.2f, 0.f, FLinearColor(2.5f, 2.3f, 2.3f));
	LAAsset::Save(HeartVesselMat);
	UDynamicMesh* HeartGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	BuildHeart(HeartGeometry);
	if (UStaticMesh* Heart = LAAsset::CreateStaticMesh(CastleFolder, TEXT("SM_LAHeart"), HeartGeometry, { HeartMat, HeartVesselMat }))
	{
		LAAsset::Save(Heart);
	}

	// Einzelnes Haus (nur als Vorlage für Bild-zu-3D-Werkzeuge; in der Burg stehen die Häuser im großen Burgmodell)
	{
		UDynamicMesh* HouseGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
		BuildHouse(HouseGeometry, 620.f, 560.f, 300.f);
		if (UStaticMesh* House = LAAsset::CreateStaticMesh(CastleFolder, TEXT("SM_LAHouse"), HouseGeometry, { StoneMat, StoneDarkMat, RoofMat, FlagMat, SlitMat, WoodMat, BannerMat, FlameMat, StoneWarmMat, MossMat }))
		{
			LAAsset::Save(House);
		}
	}

	UDynamicMesh* ShopGeometry = NewObject<UDynamicMesh>(GetTransientPackage());
	BuildShop(ShopGeometry);
	UStaticMesh* Shop = LAAsset::CreateStaticMesh(CastleFolder, TEXT("SM_LAShop"), ShopGeometry, { WoodMat, WoodDarkMat, RoofMat, CreamMat, GoldMat, IronMat, BannerMat });
	if (Shop)
	{
		LAAsset::UseComplexCollision(Shop);
		LAAsset::Save(Shop);
	}

	if (!Castle || !Gate || !Vault || !GateDamaged[0] || !GateDamaged[1] || !GateDamaged[2])
	{
		return 3;
	}

	// Die Burg muss begehbar und blockierend sein: die Dreiecke selbst dienen als Kollision (auch die ausgebauten Stufen)
	for (UStaticMesh* Solid : { Castle, CastleStages[0], CastleStages[1] })
	{
		if (!Solid)
		{
			return 3;
		}
		if (UBodySetup* Body = Solid->GetBodySetup())
		{
			Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
			Solid->Build();
		}
	}

	for (UStaticMesh* Mesh : { Castle, CastleStages[0], CastleStages[1], Gate, Vault, GateDamaged[0], GateDamaged[1], GateDamaged[2] })
	{
		if (!LAAsset::Save(Mesh))
		{
			UE_LOG(LAAsset::LogLAAsset, Error, TEXT("%s konnte nicht gespeichert werden"), *Mesh->GetName());
			return 4;
		}
	}
	UE_LOG(LAAsset::LogLAAsset, Display, TEXT("Burg, Tor und Truhe gebaut"));
	return 0;
}
