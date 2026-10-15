#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Characters/LAKoboldRecipe.h"
#include "Run/LARunTypes.h"
#include "LAMenuWidget.generated.h"

class ALAShowcase;
class SBox;
class SScrollBox;
class ULACharacterLibrary;

/**
 * Hauptmenü und Character Builder (Architektur 8.4), komplett in Slate gebaut. Das Menü erscheint beim Start, bis "Spiel
 * starten" gedrückt wird. Der Builder lässt eigene Kobolde erstellen (Werte, Fähigkeiten, Aussehen, Zubehör mit Platzierung,
 * Animations-Feinabstimmung, Einsatz in den Wellen) und zeigt sie live auf der Bühne (ALAShowcase im Builder-Modus).
 */
UCLASS()
class LASTARROW_API ULAMenuWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void ShowMenu();
	void ShowUnlocks();
	void ShowTutorial();
	TSharedRef<SWidget> BuildTutorial();
	void ShowSettings(int32 Tab = 0);
	TSharedRef<SWidget> BuildUnlocks();
	void OpenBuilder();
	void CloseBuilder();
	void RebuildBuilder();
	void StartGame(ELAArea Area = ELAArea::Forest);
	void ShowAreas();
	TSharedRef<SWidget> BuildAreas();
	void SetInputCaptured(bool bCaptured);

	TSharedRef<SWidget> BuildMenu();
	TSharedRef<SWidget> BuildBuilder();
	TSharedRef<SWidget> BuildPropsSection();

	// Rezeptliste
	void SelectRecipe(const FString& Id);
	void NewRecipe();
	void DuplicateRecipe();
	void DeleteRecipe();
	bool SaveCurrent();
	void Changed();   // etwas am Rezept wurde geändert: Vorschau aktualisieren
	void PushPreview();
	ULACharacterLibrary* GetLibrary() const;

	TSharedPtr<SBox> Content;
	TSharedPtr<SScrollBox> Scroll;
	TWeakObjectPtr<ALAShowcase> Stage;

	FLAKoboldRecipe Edit;
	bool bHasEdit = false;
	bool bDirty = false;
	bool bInBuilder = false;
	bool bConfirmDelete = false;
	FString StatusText;
};
