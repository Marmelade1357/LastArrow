#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Core/LASfx.h"
#include "Combat/LAHealthComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/LADuckTestUtils.h"
#include "Weapons/LAArrowProjectile.h"
#include "Weapons/LABallisticsMath.h"
#include "Weapons/LABowFeelMath.h"
#include "Weapons/LAImpactFxMath.h"
#include "Weapons/LAProjectilePool.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLASfxNamesTest, "LastArrow.BowFx.EverySoundHasAUniqueName",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLASfxNamesTest::RunTest(const FString& Parameters)
{
	TSet<FString> Seen;
	for (int32 Index = 0; Index < int32(ELASfx::Count); ++Index)
	{
		const FString Name = LASfxNames::Name(ELASfx(Index));
		TestFalse(TEXT("Name nicht leer"), Name.IsEmpty());
		TestFalse(*FString::Printf(TEXT("Name %s kommt nur einmal vor"), *Name), Seen.Contains(Name));
		Seen.Add(Name);
		TestTrue(TEXT("Pfad zeigt in den Audio-Ordner"), LASfxNames::Path(ELASfx(Index)).StartsWith(TEXT("/Game/LastArrow/Audio/SW_LA_")));
	}
	TestEqual(TEXT("24 Sounds"), int32(ELASfx::Count), 24);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAImpactFxMathTest, "LastArrow.BowFx.ImpactFxStyles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAImpactFxMathTest::RunTest(const FString& Parameters)
{
	using namespace LAFx;
	for (int32 Index = 0; Index < int32(EKind::Count); ++Index)
	{
		const FStyle Style = StyleOf(EKind(Index), FLinearColor::White);
		TestTrue(TEXT("Dauer, Radius und Teilchen sind positiv"), Style.Lifetime > 0.1f && Style.Radius > 10.f && Style.Particles > 2);
		TestTrue(TEXT("kurz genug, um nicht zu stÃ¶ren"), Style.Lifetime <= 0.8f);
	}
	TestTrue(TEXT("Sprengung ist der grÃ¶ÃŸte Effekt"), StyleOf(EKind::Explosion, FLinearColor::White).Radius > StyleOf(EKind::Fire, FLinearColor::White).Radius * 3.f);
	TestEqual(TEXT("Blitz startet bei 0"), FlashScale(0.f), 0.f, 0.001f);
	TestTrue(TEXT("Blitz wÃ¤chst schnell"), FlashScale(0.15f) > 0.7f);
	TestTrue(TEXT("Blitz schrumpft zum Ende"), FlashScale(1.f) < FlashScale(0.5f));
	TestEqual(TEXT("voll sichtbar am Anfang"), Fade(0.f), 1.f, 0.001f);
	TestEqual(TEXT("weg am Ende"), Fade(1.f), 0.f, 0.001f);
	float Last = 2.f;
	bool bMonotone = true;
	for (float Age = 0.f; Age <= 1.f; Age += 0.05f)
	{
		bMonotone &= Fade(Age) <= Last + 0.0001f;
		Last = Fade(Age);
	}
	TestTrue(TEXT("Deckkraft nimmt nur ab"), bMonotone);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAArrowRangeTest, "LastArrow.BowFx.ArrowVanishesBeyondMaxRange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAArrowRangeTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ULAProjectilePool* Pool = W.World->GetSubsystem<ULAProjectilePool>();
	if (!TestNotNull(TEXT("Pfeil-Pool"), Pool))
	{
		return false;
	}
	ALAArrowProjectile* Arrow = Pool->Acquire(nullptr, nullptr);
	FLAArrowPayload Payload;
	Payload.GravityScale = 0.6f;
	Arrow->Launch(FVector(0, 0, 5000), FVector::ForwardVector, 6500.f, Payload, /*bCosmetic*/ true);

	W.Tick(0.6f);
	TestTrue(TEXT("nach 0,6 s noch in der Luft"), Arrow->IsInFlight() && !Arrow->IsInPool());
	TestTrue(TEXT("nach 0,6 s etwa 3900 weit"), Arrow->GetActorLocation().X > 3500.0 && Arrow->GetActorLocation().X < 4300.0);
	TestTrue(TEXT("fÃ¤llt dabei"), Arrow->GetActorLocation().Z < 5000.0 - 50.0);

	W.Tick(1.6f);
	TestTrue(TEXT("hinter der Reichweite zurÃ¼ck im Pool"), Arrow->IsInPool());
	TestTrue(TEXT("Reichweite wurde nicht weit Ã¼berschritten"), Arrow->GetActorLocation().X < LABallistics::MaxRange + 1200.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckStatusTest, "LastArrow.BowFx.BurnSlowAndHitReact",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckStatusTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	ALADuckBase* Duck = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-3000, 0, 100));
	const float BaseSpeed = Duck->GetCharacterMovement()->MaxWalkSpeed;
	const float StartHealth = Duck->GetHealthComponent()->GetHealth();

	FLAArrowPayload Payload;
	Payload.BurnDps = 20.f;
	Payload.BurnDuration = 2.f;
	Payload.SlowFactor = 0.5f;
	Payload.SlowDuration = 2.f;
	Duck->OnArrowHit(Payload, /*bWeakSpot*/ true, Duck->GetActorLocation());
	TestTrue(TEXT("Treffer-Reaktion lÃ¤uft"), Duck->IsHitReactActive());
	TestTrue(TEXT("brennt"), Duck->IsBurning());
	TestTrue(TEXT("ist verlangsamt"), Duck->IsChilled());
	TestEqual(TEXT("Tempo halbiert"), Duck->GetCharacterMovement()->MaxWalkSpeed, BaseSpeed * 0.5f, 1.f);

	W.Tick(1.0f);
	TestFalse(TEXT("Reaktion ist nach einer Sekunde vorbei"), Duck->IsHitReactActive());
	TestTrue(TEXT("Brennen hat Leben gekostet"), Duck->GetHealthComponent()->GetHealth() < StartHealth - 10.f);

	W.Tick(2.5f);
	TestFalse(TEXT("Brennen vorbei"), Duck->IsBurning());
	TestFalse(TEXT("Verlangsamung vorbei"), Duck->IsChilled());
	TestEqual(TEXT("Tempo wieder normal"), Duck->GetCharacterMovement()->MaxWalkSpeed, BaseSpeed, 1.f);
	const float Lost = StartHealth - Duck->GetHealthComponent()->GetHealth();
	TestTrue(TEXT("insgesamt etwa 40 Brandschaden"), Lost > 30.f && Lost < 46.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLADuckSanctuaryTest, "LastArrow.BowFx.FortDucksCannotBeShot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLADuckSanctuaryTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALAEnemyLane* Lane = LATest::MakeStraightLane(W);
	ULADuckTypeData* Type = LATest::MakeDuckType();
	ALADuckBase* InFort = LATest::SpawnIdleDuck(W, Type, Lane, FVector(500, 0, 100));
	ALADuckBase* Outside = LATest::SpawnIdleDuck(W, Type, Lane, FVector(-2000, 0, 100));
	TestFalse(TEXT("im Mauerring geschÃ¼tzt"), InFort->IsShootable());
	TestTrue(TEXT("auf dem Weg beschieÃŸbar"), Outside->IsShootable());
	return true;
}

#endif
