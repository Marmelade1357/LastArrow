#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Characters/LAKoboldRecipe.h"
#include "LACharacterLibrary.generated.h"

class ULADuckTypeData;

/**
 * Sammlung der selbst gebauten Kobolde (Architektur 8.4). Liest und schreibt JSON-Dateien in Saved/LACharacters und
 * baut aus jedem Rezept ein Typ-Asset (ULADuckTypeData) zur Laufzeit, das Waves und Schaufenster wie jede andere Art nutzen.
 */
UCLASS()
class LASTARROW_API ULACharacterLibrary : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Tests: anderer Ordner. Leerer Text = Standardordner. */
	void SetDirectory(const FString& Directory);
	FString GetDirectory() const;

	void Reload();
	const TArray<FLAKoboldRecipe>& GetAll() const { return Recipes; }
	const FLAKoboldRecipe* Find(const FString& Id) const;

	/** Neues Rezept mit eindeutiger Id (noch nicht gespeichert). */
	FLAKoboldRecipe MakeNew(const FString& Template = TEXT("Standard")) const;
	/** Speichert (neu oder überschreibend) in der Datei und der Liste. */
	bool Save(const FLAKoboldRecipe& Recipe);
	bool Delete(const FString& Id);

	/** Baut oder aktualisiert das Typ-Asset zu einem Rezept; derselbe Zeiger bleibt für dieselbe Id erhalten. */
	ULADuckTypeData* BuildType(const FLAKoboldRecipe& Recipe);

	/** Rezepte, die in Wellen eingesetzt werden sollen. */
	TArray<const FLAKoboldRecipe*> GetRunRecipes() const;

	/** Werte, Aussehen und Zubehör einer Vorlage (DA_Duck_<Name>) als Rezept. */
	static FLAKoboldRecipe RecipeFromTemplate(const FString& Template);

	static FString ToJson(const FLAKoboldRecipe& Recipe);
	static bool FromJson(const FString& Json, FLAKoboldRecipe& Out);

private:
	FString PathFor(const FString& Id) const;

	TArray<FLAKoboldRecipe> Recipes;
	FString DirectoryOverride;

	UPROPERTY(Transient) TMap<FString, TObjectPtr<ULADuckTypeData>> Types;
};
