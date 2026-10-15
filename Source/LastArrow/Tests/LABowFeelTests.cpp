#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Enemies/LADuckAnimMath.h"
#include "Weapons/LABowFeelMath.h"
#include "Weapons/LABowTypes.h"

using namespace LABowFeel;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABowStagesTest, "LastArrow.BowFeel.ChargeStages",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABowStagesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Antippen"), StageOf(0.f), 0);
	TestEqual(TEXT("fast nichts"), StageOf(0.24f), 0);
	TestEqual(TEXT("halb"), StageOf(0.3f), 1);
	TestEqual(TEXT("fast voll"), StageOf(0.7f), 2);
	TestEqual(TEXT("voll"), StageOf(1.f), 3);
	TestEqual(TEXT("voll knapp"), StageOf(0.99f), 3);
	int32 Last = 0;
	for (float Charge = 0.f; Charge <= 1.f; Charge += 0.01f)
	{
		const int32 Stage = StageOf(Charge);
		TestTrue(TEXT("Stufen steigen nur"), Stage >= Last);
		Last = Stage;
	}
	TestTrue(TEXT("höhere Stufe = höherer Ton"), StagePitch(3) > StagePitch(2) && StagePitch(2) > StagePitch(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAArrowKindsTest, "LastArrow.BowFeel.ArrowKindsHaveCostAndEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAArrowKindsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("normal kostet 1"), ArrowCost(EArrowKind::Normal), 1);
	TestTrue(TEXT("Spezialpfeile kosten mehr"), ArrowCost(EArrowKind::Fire) > 1 && ArrowCost(EArrowKind::Ice) > 1);
	TestTrue(TEXT("Sprengpfeil am teuersten"), ArrowCost(EArrowKind::Explosive) > ArrowCost(EArrowKind::Fire));

	TestTrue(TEXT("Feuer brennt"), EffectOf(EArrowKind::Fire).BurnDps > 0.f && EffectOf(EArrowKind::Fire).BurnDuration > 0.f);
	TestTrue(TEXT("Eis verlangsamt"), EffectOf(EArrowKind::Ice).SlowFactor < 1.f && EffectOf(EArrowKind::Ice).SlowDuration > 0.f);
	TestTrue(TEXT("Sprengpfeil sprengt"), EffectOf(EArrowKind::Explosive).ExplosionRadius > 0.f && EffectOf(EArrowKind::Explosive).ExplosionDamage > 0.f);
	TestEqual(TEXT("normal ohne Effekt"), EffectOf(EArrowKind::Normal).BurnDps + EffectOf(EArrowKind::Normal).ExplosionRadius, 0.f);

	TestEqual(TEXT("Explosion Zentrum"), ExplosionFalloff(0.f, 350.f), 1.f, 0.001f);
	TestEqual(TEXT("Explosion Rand"), ExplosionFalloff(349.f, 350.f), 0.4f, 0.01f);
	TestEqual(TEXT("außerhalb"), ExplosionFalloff(351.f, 350.f), 0.f);
	TestTrue(TEXT("Falloff fällt"), ExplosionFalloff(100.f, 350.f) > ExplosionFalloff(250.f, 350.f));

	TestEqual(TEXT("voll verlangsamt"), SlowMultiplier(0.45f, 2.f), 0.45f, 0.001f);
	TestEqual(TEXT("vorbei"), SlowMultiplier(0.45f, 0.f), 1.f);
	const float Thawing = SlowMultiplier(0.45f, 0.25f);
	TestTrue(TEXT("taut auf"), Thawing > 0.45f && Thawing < 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAQuiverTest, "LastArrow.BowFeel.QuiverRegeneratesAndCaps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAQuiverTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("füllt sich"), QuiverStep(10.f, 24.f, 2.f, 1.f), 12.f, 0.001f);
	TestEqual(TEXT("bleibt am Limit"), QuiverStep(23.5f, 24.f, 2.f, 1.f), 24.f, 0.001f);
	TestTrue(TEXT("leer = nicht bezahlbar"), !CanAfford(0.5f, 1));
	TestTrue(TEXT("genau genug"), CanAfford(4.f, 4));
	TestTrue(TEXT("Sprengpfeil braucht 4"), !CanAfford(3.f, ArrowCost(EArrowKind::Explosive)));

	// Dauerfeuer mit Schnellschüssen leert den Köcher in endlicher Zeit, vollgespannte Schüsse nicht
	const FLABowStats Stats;
	float Quiver = DefaultMaxArrows;
	float Time = 0.f;
	while (Quiver >= 1.f && Time < 600.f)
	{
		Quiver -= 1.f;
		Quiver = QuiverStep(Quiver, DefaultMaxArrows, DefaultRegenPerSecond, Stats.FireInterval);
		Time += Stats.FireInterval;
	}
	TestTrue(TEXT("Schnellschuss-Dauerfeuer leert den Köcher nach etwa 20 bis 40 s"), Time > 15.f && Time < 45.f);
	const float FullShotPeriod = Stats.ChargeTime + Stats.FireInterval;
	TestTrue(TEXT("volle Schüsse bringt der Nachschub mit"), DefaultRegenPerSecond * FullShotPeriod >= 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAArcAndLeadTest, "LastArrow.BowFeel.ArcAndLead",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAArcAndLeadTest::RunTest(const FString& Parameters)
{
	const FLABowStats Stats;
	const TArray<FVector> Arc = SimulateArc(FVector::ZeroVector, FVector::ForwardVector, Stats.MaxSpeed, Stats.MaxGravity, LABallistics::MaxRange);
	TestTrue(TEXT("viele Punkte"), Arc.Num() > 10);
	TestTrue(TEXT("bricht an der Reichweite ab"), FVector::Dist(Arc[0], Arc.Last()) > LABallistics::MaxRange * 0.99f);
	float LowerThanBefore = 0.f;
	for (int32 Index = 1; Index < Arc.Num(); ++Index)
	{
		LowerThanBefore += Arc[Index].Z <= Arc[Index - 1].Z ? 1.f : 0.f;
	}
	TestEqual(TEXT("waagerecht geschossen fällt der Pfeil immer"), LowerThanBefore, float(Arc.Num() - 1));
	// Fall an der 6000er-Marke passt zur geschlossenen Formel
	for (const FVector& Point : Arc)
	{
		if (Point.X >= 6000.f)
		{
			TestEqual(TEXT("Fall bei 60 m"), float(-Point.Z), LABallistics::FlatDrop(Point.X, Stats.MaxSpeed, Stats.MaxGravity), 6.f);
			break;
		}
	}

	// Vorhalt: ruhendes Ziel braucht nur den Ausgleich des Falls, laufendes zusätzlich den Vorsprung
	const FVector Muzzle = FVector::ZeroVector;
	const FLead Still = ComputeLead(Muzzle, Stats.MaxSpeed, Stats.MaxGravity, FVector(6000.f, 0.f, 0.f), FVector::ZeroVector);
	TestEqual(TEXT("ruhend: kein Vorsprung"), float(Still.Predicted.Y), 0.f, 0.001f);
	TestTrue(TEXT("ruhend: höher zielen"), Still.AimPoint.Z > 150.f);
	const FLead Moving = ComputeLead(Muzzle, Stats.MaxSpeed, Stats.MaxGravity, FVector(6000.f, 0.f, 0.f), FVector(0.f, 400.f, 0.f));
	TestTrue(TEXT("laufend: voraus zielen"), Moving.Predicted.Y > 300.f && Moving.Predicted.Y < 500.f);
	TestTrue(TEXT("Flugzeit bei 60 m etwa 0,9 s"), Moving.FlightTime > 0.85f && Moving.FlightTime < 1.1f);
	const FLead Away = ComputeLead(Muzzle, Stats.MaxSpeed, Stats.MaxGravity, FVector(6000.f, 0.f, 0.f), FVector(350.f, 0.f, 0.f));
	TestTrue(TEXT("läuft weg: noch weiter voraus"), Away.Predicted.X > 6200.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAHitReactTest, "LastArrow.BowFeel.HitReactIsAdditiveAndFades",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAHitReactTest::RunTest(const FString& Parameters)
{
	const LADuckAnim::FPose Start = LADuckAnim::HitReact(0.02f, 1.f, false);
	TestTrue(TEXT("schlägt zurück"), Start.BodyPitch > 10.f && Start.BodyLungeX < -5.f);
	const LADuckAnim::FPose Head = LADuckAnim::HitReact(0.02f, 1.f, true);
	TestTrue(TEXT("Kopftreffer nickt stärker"), Head.HeadPitch > Start.HeadPitch * 2.f);
	const LADuckAnim::FPose Tank = LADuckAnim::HitReact(0.02f, 0.4f, false);
	const LADuckAnim::FPose Speedy = LADuckAnim::HitReact(0.02f, 1.5f, false);
	TestTrue(TEXT("Tank wankt weniger als Speed"), Tank.BodyPitch < Speedy.BodyPitch * 0.4f);
	TestEqual(TEXT("danach ruhig"), LADuckAnim::HitReact(LADuckAnim::HitReactDuration + 0.01f, 1.f, true).BodyPitch, 0.f);
	TestEqual(TEXT("vorher ruhig"), LADuckAnim::HitReact(-0.1f, 1.f, true).HeadPitch, 0.f);

	float Last = 1000.f;
	bool bFading = true;
	for (float Age = 0.05f; Age < LADuckAnim::HitReactDuration; Age += 0.05f)
	{
		const float Pitch = LADuckAnim::HitReact(Age, 1.f, false).BodyPitch;
		bFading &= Pitch <= Last;
		Last = Pitch;
	}
	TestTrue(TEXT("klingt ab"), bFading);

	const LADuckAnim::FPose Walk = LADuckAnim::Walk(0.3f, 1.f);
	const LADuckAnim::FPose Both = LADuckAnim::Combine(Walk, Start);
	TestEqual(TEXT("additiv"), Both.BodyPitch, Walk.BodyPitch + Start.BodyPitch, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLABalanceTest, "LastArrow.BowFeel.ArrowsToKillPerType",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLABalanceTest::RunTest(const FString& Parameters)
{
	const FLABowStats Stats;
	const float Quick = Stats.BaseDamage;
	const float Full = Stats.BaseDamage * Stats.FullChargeDamageMul * Stats.FullChargeBonus;
	constexpr float Head = 2.f;   // ULACombatLibrary::WeakSpotMultiplier

	// Lebenspunkte der vier Arten (DA_Duck_*)
	const float Standard = 100.f, Tank = 500.f, Speed = 40.f, Berserker = 220.f;
	TestEqual(TEXT("Standard: Volltreffer-Kopf = 1 Pfeil"), ArrowsToKill(Standard, Full * Head), 1);
	TestEqual(TEXT("Standard: voller Körpertreffer = 2 Pfeile"), ArrowsToKill(Standard, Full), 2);
	TestEqual(TEXT("Standard: Schnellschuss = 4 Pfeile"), ArrowsToKill(Standard, Quick), 4);
	TestEqual(TEXT("Speed: ein Volltreffer reicht, auch ein Schnellschuss-Kopf"), ArrowsToKill(Speed, Quick * Head), 1);
	TestTrue(TEXT("Berserker: 3 volle Körpertreffer"), ArrowsToKill(Berserker, Full) == 3);
	TestTrue(TEXT("Tank bleibt zäh, aber machbar (volle Körpertreffer 5 bis 8)"), ArrowsToKill(Tank, Full) >= 5 && ArrowsToKill(Tank, Full) <= 8);
	TestTrue(TEXT("Tank in einem Köcher voll erledigbar"), Quick * DefaultMaxArrows * Head > Tank);

	// Schnellschuss und voller Zug bringen ungefähr gleich viel Schaden pro Sekunde; der volle Zug spart dafür Pfeile
	const float QuickPerSecond = Quick / Stats.FireInterval;
	const float FullPerSecond = Full / (Stats.FireInterval + Stats.ChargeTime);
	TestTrue(TEXT("Schaden pro Sekunde liegt bei beiden nah beieinander"), FMath::Abs(QuickPerSecond - FullPerSecond) < 0.1f * QuickPerSecond);
	TestTrue(TEXT("voller Zug schont den Köcher: mehr als das Doppelte pro Pfeil"), Full > Quick * 2.f);
	return true;
}

#endif
