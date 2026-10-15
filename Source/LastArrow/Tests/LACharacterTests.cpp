#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Characters/LACharacterLibrary.h"
#include "Data/LADuckTypeData.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAKoboldRigMath.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "World/LALayout.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAPropSerializeTest, "LastArrow.Characters.PropsRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAPropSerializeTest::RunTest(const FString& Parameters)
{
	TArray<FLAPropPlacement> In = LAKoboldProps::PlacementsFromMask(LAKoboldProps::MaskOf({ ELAKoboldProp::Axe, ELAKoboldProp::ShoulderPads, ELAKoboldProp::Crown }));
	TestEqual(TEXT("Axt, zwei Schulterpanzer, Krone"), In.Num(), 4);
	In[0].Location = FVector(1.25, -2.5, 3.75);
	In[0].Rotation = FRotator(10.0, 20.0, 30.0);
	In[0].Tint = FLinearColor(0.5f, 0.25f, 0.125f, 1.f);
	const TArray<FLAPropPlacement> Out = LAKoboldProps::Deserialize(LAKoboldProps::Serialize(In));
	if (!TestEqual(TEXT("gleiche Anzahl"), Out.Num(), In.Num()))
	{
		return false;
	}
	for (int32 i = 0; i < In.Num(); ++i)
	{
		TestEqual(TEXT("Teil"), int32(Out[i].Prop), int32(In[i].Prop));
		TestEqual(TEXT("Knochen"), Out[i].Bone, In[i].Bone);
		TestTrue(TEXT("Ort"), Out[i].Location.Equals(In[i].Location, 0.01));
		TestTrue(TEXT("Drehung"), Out[i].Rotation.Equals(In[i].Rotation, 0.01));
		TestTrue(TEXT("Größe"), Out[i].Scale.Equals(In[i].Scale, 0.001));
		TestTrue(TEXT("Farbe"), Out[i].Tint.Equals(In[i].Tint, 0.001f));
	}
	TestEqual(TEXT("Müll wird ignoriert"), LAKoboldProps::Deserialize(TEXT("abc;1,2;99,x,0,0,0,0,0,0,1,1,1,0,0,0,0;")).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLARecipeJsonTest, "LastArrow.Characters.RecipeJsonRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLARecipeJsonTest::RunTest(const FString& Parameters)
{
	FLAKoboldRecipe In;
	In.Id = TEXT("test_x");
	In.DisplayName = TEXT("Prüfer");
	In.BodyScale = 1.4f;
	In.MaxHealth = 321.f;
	In.ShieldFrontFactor = 0.4f;
	In.BodyTint = FLinearColor(0.1f, 0.2f, 0.3f, 1.f);
	In.StrideScale = 1.5f;
	In.bUseInRuns = true;
	In.PerWave = 3;
	LAKoboldProps::DefaultPlacements(ELAKoboldProp::Axe, In.Props);
	In.Props[0].Location = FVector(4.0, 5.0, 6.0);

	FLAKoboldRecipe Out;
	if (!TestTrue(TEXT("lesbar"), ULACharacterLibrary::FromJson(ULACharacterLibrary::ToJson(In), Out)))
	{
		return false;
	}
	TestEqual(TEXT("Name"), Out.DisplayName, In.DisplayName);
	TestEqual(TEXT("Größe"), Out.BodyScale, 1.4f);
	TestEqual(TEXT("Leben"), Out.MaxHealth, 321.f);
	TestEqual(TEXT("Schild"), Out.ShieldFrontFactor, 0.4f);
	TestEqual(TEXT("Schrittweite"), Out.StrideScale, 1.5f);
	TestTrue(TEXT("Farbe"), Out.BodyTint.Equals(In.BodyTint, 0.001f));
	TestTrue(TEXT("Einsatz"), Out.bUseInRuns);
	TestEqual(TEXT("pro Welle"), Out.PerWave, 3);
	if (TestEqual(TEXT("Teile"), Out.Props.Num(), 1))
	{
		TestTrue(TEXT("Teil-Ort"), Out.Props[0].Location.Equals(FVector(4.0, 5.0, 6.0), 0.01));
		TestEqual(TEXT("Teil-Knochen"), Out.Props[0].Bone, FName(TEXT("hand_R")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLALibraryTest, "LastArrow.Characters.LibrarySaveLoadDelete",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLALibraryTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("DDCharactersTest");
	IFileManager::Get().DeleteDirectory(*Dir, false, true);

	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	ULACharacterLibrary* Library = NewObject<ULACharacterLibrary>(GameInstance);
	Library->SetDirectory(Dir);
	TestEqual(TEXT("leer"), Library->GetAll().Num(), 0);

	FLAKoboldRecipe A = Library->MakeNew();
	TestEqual(TEXT("erste Id"), A.Id, FString(TEXT("kobold_01")));
	A.MaxHealth = 777.f;
	A.bUseInRuns = true;
	TestTrue(TEXT("Speichern"), Library->Save(A));
	FLAKoboldRecipe B = Library->MakeNew();
	TestEqual(TEXT("zweite Id"), B.Id, FString(TEXT("kobold_02")));
	TestTrue(TEXT("Speichern B"), Library->Save(B));
	TestEqual(TEXT("zwei"), Library->GetAll().Num(), 2);
	TestEqual(TEXT("ein Einsatz"), Library->GetRunRecipes().Num(), 1);

	Library->Reload();   // von der Platte
	TestEqual(TEXT("zwei nach Laden"), Library->GetAll().Num(), 2);
	if (const FLAKoboldRecipe* Found = Library->Find(TEXT("kobold_01")))
	{
		TestEqual(TEXT("Leben bleibt"), Found->MaxHealth, 777.f);
	}
	else
	{
		AddError(TEXT("kobold_01 fehlt"));
	}

	A.MaxHealth = 5.f;
	ULADuckTypeData* Type = Library->BuildType(A);
	TestNotNull(TEXT("Typ"), Type);
	if (Type)
	{
		TestEqual(TEXT("Leben im Typ"), Type->MaxHealth, 5.f);
		TestEqual(TEXT("Name im Typ"), Type->DisplayName.ToString(), A.DisplayName);
		TestTrue(TEXT("Klasse gesetzt"), Type->DuckClass != nullptr);
		TestTrue(TEXT("Teile als Override"), Type->PropOverrides.Num() == A.Props.Num());
		TestTrue(TEXT("derselbe Zeiger"), Library->BuildType(A) == Type);
	}

	TestTrue(TEXT("Löschen"), Library->Delete(TEXT("kobold_01")));
	TestFalse(TEXT("nochmal löschen"), Library->Delete(TEXT("kobold_01")));
	Library->Reload();
	TestEqual(TEXT("eins übrig"), Library->GetAll().Num(), 1);
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLATweakWalkTest, "LastArrow.Characters.TweakWalkScales",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLATweakWalkTest::RunTest(const FString& Parameters)
{
	using namespace LAKoboldRig;
	const FPose Stand = Idle(0.f);
	const FPose Step = Walk(0.25f, 1.f, false);

	const FPose Same = TweakWalk(Stand, Step, FVector::OneVector);
	TestTrue(TEXT("1 = unverändert"), Same[EBone::ThighL].Equals(Step[EBone::ThighL], 0.001f));
	TestTrue(TEXT("Becken unverändert"), Same.PelvisOffset.Equals(Step.PelvisOffset, 0.001));

	const FPose Flat = TweakWalk(Stand, Step, FVector::ZeroVector);
	TestTrue(TEXT("0 = Bein wie Stehen"), Flat[EBone::ThighL].Equals(Stand[EBone::ThighL], 0.001f));
	TestTrue(TEXT("0 = Arm wie Stehen"), Flat[EBone::UpperArmL].Equals(Stand[EBone::UpperArmL], 0.001f));
	TestTrue(TEXT("0 = kein Hüpfen"), Flat.PelvisOffset.Equals(Stand.PelvisOffset, 0.001));

	const FPose Big = TweakWalk(Stand, Step, FVector(2.0, 1.0, 1.0));
	const float AngleStep = Stand[EBone::ThighL].AngularDistance(Step[EBone::ThighL]);
	const float AngleBig = Stand[EBone::ThighL].AngularDistance(Big[EBone::ThighL]);
	TestTrue(TEXT("2 = doppelter Ausschlag"), FMath::IsNearlyEqual(AngleBig, 2.f * AngleStep, 0.02f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLAPlayAreaTest, "LastArrow.Layout.PlayAreaClamps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FLAPlayAreaTest::RunTest(const FString& Parameters)
{
	FVector Inside(-8000.0, 500.0, 300.0);
	TestFalse(TEXT("im Feld bleibt der Punkt"), LALayout::ClampToPlayArea(Inside));
	FVector Far(2000.0, 9000.0, 300.0);
	TestTrue(TEXT("weit draußen wird verschoben"), LALayout::ClampToPlayArea(Far));
	TestEqual(TEXT("Y an der Grenze"), Far.Y, LALayout::PlayMaxAbsY);
	TestTrue(TEXT("liegt außerhalb der Schildkuppel"), LALayout::ShieldDistance(Far) >= -0.5);
	TestEqual(TEXT("Höhe bleibt"), Far.Z, 300.0);
	FVector InsideShield(-1000.0, 0.0, 100.0);
	TestTrue(TEXT("im Schild wird hinausgeschoben"), LALayout::ClampToPlayArea(InsideShield));
	TestEqual(TEXT("an der Kuppel bei y = 0"), InsideShield.X, LALayout::ShieldCenterX - LALayout::ShieldRadius, 0.5);
	FVector Back(-12000.0, 0.0, 100.0);
	TestTrue(TEXT("hinter der Rückmauer wird verschoben"), LALayout::ClampToPlayArea(Back));
	TestEqual(TEXT("an der Rückgrenze"), Back.X, LALayout::PlayMinX);
	return true;
}

#endif
