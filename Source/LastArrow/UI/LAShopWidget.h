#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LAShopWidget.generated.h"

class ALAGameState;
class ALAPlayerCharacter;
class SBox;

/**
 * Fenster des Waffenhändlers am Stand in der Burg, reines Slate: Waffen kaufen, ausbauen (bis Stufe 3) und verkaufen. Der Standardbogen
 * auf Platz 1 bleibt immer. Läuft neben dem Spiel weiter (die Welle pausiert nicht). Öffnen und Schließen mit H am Stand.
 */
UCLASS()
class LASTARROW_API ULAShopWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float DeltaTime) override;

private:
	void BuildContent();
	FString MakeSignature() const;
	ALAPlayerCharacter* GetPlayer() const;
	const ALAGameState* GetState() const;
	void Close();

public:
	/** true, solange im Codefeld getippt wird (dann bleibt das Fenster stehen und Tasten wie H schließen es nicht). */
	bool IsTyping() const;

private:

	TSharedPtr<SBox> Content;
	FString LastSignature;
	/** Ware, für die gerade ein Pfeil zum Ersetzen gewählt wird (alle Slots voll); sonst -1. */
	int32 PendingReplace = -1;
	TSharedPtr<class SEditableTextBox> CodeBox;
	FString CodeText;
	FString CodeNote;
	float RefreshCooldown = 0.f;
};
