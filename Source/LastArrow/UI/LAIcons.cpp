#include "UI/LAIcons.h"
#include "Engine/Texture2D.h"

namespace
{
	bool InTriangle(const FVector2D& P, const FVector2D& A, const FVector2D& B, const FVector2D& C)
	{
		auto Sign = [](const FVector2D& P1, const FVector2D& P2, const FVector2D& P3)
		{
			return (P1.X - P3.X) * (P2.Y - P3.Y) - (P2.X - P3.X) * (P1.Y - P3.Y);
		};
		const float D1 = Sign(P, A, B);
		const float D2 = Sign(P, B, C);
		const float D3 = Sign(P, C, A);
		const bool bNeg = D1 < 0.f || D2 < 0.f || D3 < 0.f;
		const bool bPos = D1 > 0.f || D2 > 0.f || D3 > 0.f;
		return !(bNeg && bPos);
	}

	/** Ein Pixelpunkt: liegt er auf dem Ring oder in der Pfeilspitze? */
	bool Hit(float X, float Y)
	{
		constexpr float Center = 32.f;
		constexpr float Radius = 21.f;
		constexpr float Half = 3.6f;
		const float Dx = X - Center;
		const float Dy = Y - Center;
		const float R = FMath::Sqrt(Dx * Dx + Dy * Dy);
		// Winkel mathematisch (y nach oben), 0..360
		float Angle = FMath::RadiansToDegrees(FMath::Atan2(-Dy, Dx));
		if (Angle < 0.f)
		{
			Angle += 360.f;
		}
		if (FMath::Abs(R - Radius) <= Half && Angle >= 22.f && Angle <= 322.f)
		{
			return true;
		}
		// Pfeilspitze am Ende des Bogens (322 Grad), zeigt in Laufrichtung (wachsender Winkel)
		const float EndAngle = FMath::DegreesToRadians(322.f);
		const FVector2D End(Center + Radius * FMath::Cos(EndAngle), Center - Radius * FMath::Sin(EndAngle));
		const FVector2D Radial(FMath::Cos(EndAngle), -FMath::Sin(EndAngle));
		const FVector2D Tangent(-FMath::Sin(EndAngle), -FMath::Cos(EndAngle));
		return InTriangle(FVector2D(X, Y), End + Radial * 11.f, End - Radial * 11.f, End + Tangent * 18.f);
	}
}

float LAIcons::RerollCoverage(float X, float Y)
{
	int32 Count = 0;
	for (int32 Sy = 0; Sy < 3; ++Sy)
	{
		for (int32 Sx = 0; Sx < 3; ++Sx)
		{
			Count += Hit(X + (Sx + 0.5f) / 3.f - 0.5f, Y + (Sy + 0.5f) / 3.f - 0.5f) ? 1 : 0;
		}
	}
	return float(Count) / 9.f;
}

UTexture2D* LAIcons::Reroll()
{
	static TWeakObjectPtr<UTexture2D> Cached;
	if (Cached.IsValid())
	{
		return Cached.Get();
	}
	constexpr int32 Size = 64;
	UTexture2D* Texture = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
	if (!Texture)
	{
		return nullptr;
	}
	Texture->AddToRoot();   // wird für das ganze Spiel gebraucht
	Texture->Filter = TF_Bilinear;
	Texture->SRGB = true;
	FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
	uint8* Data = static_cast<uint8*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Y = 0; Y < Size; ++Y)
	{
		for (int32 X = 0; X < Size; ++X)
		{
			const uint8 Alpha = uint8(FMath::RoundToInt(255.f * RerollCoverage(float(X), float(Y))));
			uint8* Pixel = Data + (Y * Size + X) * 4;
			Pixel[0] = 255;   // B
			Pixel[1] = 255;   // G
			Pixel[2] = 255;   // R
			Pixel[3] = Alpha;
		}
	}
	Mip.BulkData.Unlock();
	Texture->UpdateResource();
	Cached = Texture;
	return Texture;
}
