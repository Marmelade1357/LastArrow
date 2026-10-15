#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Tests/LATestWorld.h"
#include "Castle/LADefenseStructure.h"
#include "Castle/LAGateFxMath.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGateStageTest, "LastArrow.GateFx.DamageStagesByHealth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGateStageTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("voll: heil"), LAGateFx::DamageStage(1.f), 0);
	TestEqual(TEXT("knapp unter voll: noch heil"), LAGateFx::DamageStage(0.9f), 0);
	TestEqual(TEXT("75 %: angeknackst"), LAGateFx::DamageStage(0.75f), 1);
	TestEqual(TEXT("60 %"), LAGateFx::DamageStage(0.6f), 1);
	TestEqual(TEXT("50 %: stark beschädigt"), LAGateFx::DamageStage(0.5f), 2);
	TestEqual(TEXT("30 %"), LAGateFx::DamageStage(0.3f), 2);
	TestEqual(TEXT("25 %: kurz vor dem Bruch"), LAGateFx::DamageStage(0.25f), 3);
	TestEqual(TEXT("fast leer"), LAGateFx::DamageStage(0.01f), 3);
	TestEqual(TEXT("leer"), LAGateFx::DamageStage(0.f), 3);
	TestEqual(TEXT("über 1 wird begrenzt"), LAGateFx::DamageStage(2.f), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGateCollapseTest, "LastArrow.GateFx.CollapseFallsInward",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGateCollapseTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Start aufrecht"), LAGateFx::CollapseAngleDegrees(0.f), 0.f, 0.001f);
	TestEqual(TEXT("Ende liegt flach"), LAGateFx::CollapseAngleDegrees(LAGateFx::CollapseDuration), 90.f, 0.001f);
	TestEqual(TEXT("danach bleibt es liegen"), LAGateFx::CollapseAngleDegrees(10.f), 90.f, 0.001f);

	// Fallen beschleunigt (zuerst langsam, dann schnell) bis zum Aufschlag bei 80 % der Zeit
	const float Early = LAGateFx::CollapseAngleDegrees(0.1f) - LAGateFx::CollapseAngleDegrees(0.f);
	const float Late = LAGateFx::CollapseAngleDegrees(0.7f) - LAGateFx::CollapseAngleDegrees(0.6f);
	TestTrue(TEXT("beschleunigt"), Late > Early * 3.f);

	// Nach dem Aufschlag federt es kurz zurück, ohne weit zu springen
	float LowestAfterImpact = 90.f;
	for (float Age = LAGateFx::CollapseDuration * 0.8f; Age <= LAGateFx::CollapseDuration; Age += 0.01f)
	{
		LowestAfterImpact = FMath::Min(LowestAfterImpact, LAGateFx::CollapseAngleDegrees(Age));
	}
	TestTrue(TEXT("federt zurück"), LowestAfterImpact < 89.f);
	TestTrue(TEXT("aber nur leicht"), LowestAfterImpact > 80.f);

	// Das Tor kippt nach innen (-X) um seine Unterkante
	const FTransform Start = LAGateFx::CollapseTransform(0.f);
	TestTrue(TEXT("Start: keine Verschiebung"), Start.GetLocation().Equals(FVector::ZeroVector, 0.01));
	const FTransform End = LAGateFx::CollapseTransform(LAGateFx::CollapseDuration);
	const FVector Top = End.TransformPosition(FVector(0.0, 0.0, 250.0));
	TestTrue(TEXT("Oberkante liegt 500 weit innen"), Top.Equals(FVector(-500.0, 0.0, -250.0), 0.5));
	const FVector Bottom = End.TransformPosition(FVector(0.0, 0.0, -250.0));
	TestTrue(TEXT("Unterkante bleibt als Angelpunkt"), Bottom.Equals(FVector(0.0, 0.0, -250.0), 0.5));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGateShakeTest, "LastArrow.GateFx.HitShakeDiesOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGateShakeTest::RunTest(const FString& Parameters)
{
	float Largest = 0.f;
	for (int32 Step = 0; Step < 18; ++Step)
	{
		Largest = FMath::Max(Largest, FMath::Abs(LAGateFx::HitShakeOffset(Step * 0.01f)));
	}
	TestTrue(TEXT("wackelt"), Largest > 1.f);
	TestTrue(TEXT("nicht übertrieben"), Largest <= LAGateFx::HitShakeStrength);
	TestEqual(TEXT("danach ruhig"), LAGateFx::HitShakeOffset(LAGateFx::HitShakeDuration), 0.f);
	TestEqual(TEXT("lange danach ruhig"), LAGateFx::HitShakeOffset(5.f), 0.f);

	const FLinearColor Full = LAGateFx::BarColor(1.f);
	const FLinearColor Low = LAGateFx::BarColor(0.f);
	TestTrue(TEXT("voll: grün"), Full.G > Full.R);
	TestTrue(TEXT("leer: rot"), Low.R > Low.G);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAGateActorStagesTest, "LastArrow.GateFx.GateTracksDamageAndFalls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAGateActorStagesTest::RunTest(const FString& Parameters)
{
	FLATestWorld W;
	ALADefenseStructure* Gate = W.Spawn<ALADefenseStructure>();
	TestEqual(TEXT("neu: heil"), Gate->GetDamageStage(), 0);
	TestFalse(TEXT("neu: steht"), Gate->IsCollapsing());

	Gate->DamageStructure(300.f, nullptr);   // 70 %
	TestEqual(TEXT("angeknackst"), Gate->GetDamageStage(), 1);
	Gate->DamageStructure(300.f, nullptr);   // 40 %
	TestEqual(TEXT("stark beschädigt"), Gate->GetDamageStage(), 2);
	Gate->DamageStructure(250.f, nullptr);   // 15 %
	TestEqual(TEXT("kurz vor dem Bruch"), Gate->GetDamageStage(), 3);
	TestFalse(TEXT("steht noch"), Gate->IsCollapsing());

	Gate->DamageStructure(5000.f, nullptr);
	TestTrue(TEXT("fällt"), Gate->IsCollapsing());
	W.Tick(0.5f);
	TestTrue(TEXT("fällt noch"), Gate->IsCollapsing());
	TestTrue(TEXT("kippt schon (Oberkante bewegt sich)"), Gate->GetMeshTransform().GetLocation().Size() > 10.0);
	W.Tick(1.0f);
	TestFalse(TEXT("liegt"), Gate->IsCollapsing());
	const FTransform Lying = Gate->GetMeshTransform();
	TestTrue(TEXT("liegt flach: Oberkante 500 innen"), Lying.TransformPosition(FVector(0.0, 0.0, 250.0)).Equals(FVector(-500.0, 0.0, -250.0), 1.0));
	return true;
}

#endif
