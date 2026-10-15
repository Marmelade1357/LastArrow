#include "Characters/LACharacterLibrary.h"
#include "Data/LADuckTypeData.h"
#include "Enemies/LADuckBase.h"
#include "HAL/FileManager.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

void ULACharacterLibrary::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Reload();
}

void ULACharacterLibrary::SetDirectory(const FString& Directory)
{
	DirectoryOverride = Directory;
	Reload();
}

FString ULACharacterLibrary::GetDirectory() const
{
	return DirectoryOverride.IsEmpty() ? FPaths::ProjectSavedDir() / TEXT("DDCharacters") : DirectoryOverride;
}

FString ULACharacterLibrary::PathFor(const FString& Id) const
{
	return GetDirectory() / (Id + TEXT(".json"));
}

FString ULACharacterLibrary::ToJson(const FLAKoboldRecipe& Recipe)
{
	FString Json;
	FJsonObjectConverter::UStructToJsonObjectString(Recipe, Json, 0, 0);
	return Json;
}

bool ULACharacterLibrary::FromJson(const FString& Json, FLAKoboldRecipe& Out)
{
	return FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Out, 0, 0);
}

void ULACharacterLibrary::Reload()
{
	Recipes.Reset();
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(GetDirectory() / TEXT("*.json")), true, false);
	Files.Sort();
	for (const FString& File : Files)
	{
		FString Text;
		FLAKoboldRecipe Recipe;
		if (FFileHelper::LoadFileToString(Text, *(GetDirectory() / File)) && FromJson(Text, Recipe))
		{
			Recipe.Id = FPaths::GetBaseFilename(File);   // der Dateiname ist die Id
			Recipes.Add(Recipe);
		}
	}
}

const FLAKoboldRecipe* ULACharacterLibrary::Find(const FString& Id) const
{
	return Recipes.FindByPredicate([&](const FLAKoboldRecipe& R) { return R.Id == Id; });
}

FLAKoboldRecipe ULACharacterLibrary::RecipeFromTemplate(const FString& Template)
{
	FLAKoboldRecipe Recipe;
	Recipe.Template = Template;
	const FString Asset = FString::Printf(TEXT("DA_Duck_%s"), *Template);
	const ULADuckTypeData* Type = LoadObject<ULADuckTypeData>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Data/Ducks/%s.%s"), *Asset, *Asset), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Type)
	{
		LAKoboldProps::DefaultPlacements(ELAKoboldProp::Club, Recipe.Props);
		return Recipe;
	}
	Recipe.BodyScale = Type->BodyScale;
	Recipe.MaxHealth = Type->MaxHealth;
	Recipe.WalkSpeed = Type->WalkSpeed;
	Recipe.StructureDamage = Type->StructureDamage * Type->StructureDamageMultiplier;
	Recipe.AttackInterval = Type->AttackInterval;
	Recipe.HeartDamage = Type->HeartDamage;
	Recipe.StealAmount = Type->StealAmount;
	Recipe.KillGold = Type->KillGold;
	Recipe.RushDistance = Type->RushDistance;
	Recipe.ShieldFrontFactor = Type->ShieldFrontFactor;
	Recipe.HealAmount = Type->HealAmount;
	Recipe.HealRadius = Type->HealRadius;
	Recipe.StandOff = Type->AttackStandOff;
	Recipe.DeathExplosionRadius = Type->DeathExplosionRadius;
	Recipe.DeathExplosionStructureDamage = Type->DeathExplosionStructureDamage;
	Recipe.FuseTime = Type->FuseTime;
	Recipe.FuseBlastDamage = Type->FuseBlastDamage;
	Recipe.BodyTint = Type->BodyTint;
	Recipe.Props = Type->PropOverrides.Num() > 0 ? Type->PropOverrides : LAKoboldProps::PlacementsFromMask(LAKoboldProps::MaskOf(Type->Props));
	Recipe.StrideScale = float(Type->AnimTweaks.X);
	Recipe.ArmSwingScale = float(Type->AnimTweaks.Y);
	Recipe.BobScale = float(Type->AnimTweaks.Z);
	return Recipe;
}

FLAKoboldRecipe ULACharacterLibrary::MakeNew(const FString& Template) const
{
	FLAKoboldRecipe Recipe = RecipeFromTemplate(Template);
	for (int32 Number = 1;; ++Number)
	{
		const FString Id = FString::Printf(TEXT("kobold_%02d"), Number);
		if (!Find(Id))
		{
			Recipe.Id = Id;
			Recipe.DisplayName = FString::Printf(TEXT("Kobold %d"), Number);
			break;
		}
	}
	return Recipe;
}

bool ULACharacterLibrary::Save(const FLAKoboldRecipe& Recipe)
{
	if (Recipe.Id.IsEmpty())
	{
		return false;
	}
	if (!FFileHelper::SaveStringToFile(ToJson(Recipe), *PathFor(Recipe.Id), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		return false;
	}
	if (FLAKoboldRecipe* Existing = Recipes.FindByPredicate([&](const FLAKoboldRecipe& R) { return R.Id == Recipe.Id; }))
	{
		*Existing = Recipe;
	}
	else
	{
		Recipes.Add(Recipe);
	}
	return true;
}

bool ULACharacterLibrary::Delete(const FString& Id)
{
	const int32 Index = Recipes.IndexOfByPredicate([&](const FLAKoboldRecipe& R) { return R.Id == Id; });
	if (Index == INDEX_NONE)
	{
		return false;
	}
	Recipes.RemoveAt(Index);
	Types.Remove(Id);
	IFileManager::Get().Delete(*PathFor(Id));
	return true;
}

ULADuckTypeData* ULACharacterLibrary::BuildType(const FLAKoboldRecipe& Recipe)
{
	TObjectPtr<ULADuckTypeData>& Slot = Types.FindOrAdd(Recipe.Id);
	if (!Slot)
	{
		Slot = NewObject<ULADuckTypeData>(this);
	}
	ULADuckTypeData* Type = Slot;

	// Klasse und Verhalten stammen aus der Vorlage; fehlt sie, aus dem Standardkobold
	const FString Asset = FString::Printf(TEXT("DA_Duck_%s"), *Recipe.Template);
	ULADuckTypeData* Base = LoadObject<ULADuckTypeData>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Data/Ducks/%s.%s"), *Asset, *Asset), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Base)
	{
		Base = LoadObject<ULADuckTypeData>(nullptr, TEXT("/Game/LastArrow/Data/Ducks/DA_Duck_Standard.DA_Duck_Standard"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	}
	if (Base)
	{
		Type->DuckClass = Base->DuckClass;
		Type->StateTree = Base->StateTree;
	}
	if (!Type->DuckClass)
	{
		Type->DuckClass = ALADuckBase::StaticClass();
	}
	Type->DisplayName = FText::FromString(Recipe.DisplayName);
	Type->BodyScale = FMath::Clamp(Recipe.BodyScale, 0.3f, 3.f);
	Type->MaxHealth = FMath::Max(1.f, Recipe.MaxHealth);
	Type->WalkSpeed = FMath::Max(50.f, Recipe.WalkSpeed);
	Type->StructureDamage = FMath::Max(0.f, Recipe.StructureDamage);
	Type->AttackInterval = FMath::Max(0.1f, Recipe.AttackInterval);
	Type->HeartDamage = FMath::Max(0.f, Recipe.HeartDamage);
	Type->StealAmount = FMath::Max(0, Recipe.StealAmount);
	Type->KillGold = FMath::Max(0, Recipe.KillGold);
	Type->RushDistance = FMath::Max(0.f, Recipe.RushDistance);
	Type->ShieldFrontFactor = FMath::Clamp(Recipe.ShieldFrontFactor, 0.f, 1.f);
	Type->HealAmount = FMath::Max(0.f, Recipe.HealAmount);
	Type->HealRadius = FMath::Max(0.f, Recipe.HealRadius);
	Type->AttackStandOff = FMath::Max(0.f, Recipe.StandOff);
	Type->DeathExplosionRadius = FMath::Max(0.f, Recipe.DeathExplosionRadius);
	Type->DeathExplosionStructureDamage = FMath::Max(0.f, Recipe.DeathExplosionStructureDamage);
	Type->FuseTime = FMath::Max(0.f, Recipe.FuseTime);
	Type->FuseBlastDamage = FMath::Max(0.f, Recipe.FuseBlastDamage);
	Type->BodyTint = Recipe.BodyTint;
	Type->Props.Reset();   // die Platzierungen stehen vollständig in den Overrides
	Type->PropOverrides = Recipe.Props;
	Type->AnimTweaks = FVector(Recipe.StrideScale, Recipe.ArmSwingScale, Recipe.BobScale);
	return Type;
}

TArray<const FLAKoboldRecipe*> ULACharacterLibrary::GetRunRecipes() const
{
	TArray<const FLAKoboldRecipe*> Out;
	for (const FLAKoboldRecipe& R : Recipes)
	{
		if (R.bUseInRuns)
		{
			Out.Add(&R);
		}
	}
	return Out;
}
