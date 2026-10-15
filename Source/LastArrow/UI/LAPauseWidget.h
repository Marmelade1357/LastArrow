#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LAPauseWidget.generated.h"

class SBox;

/**
 * Pausenmenü (Architektur 8.16), geöffnet mit Esc oder P: weiterspielen, Einstellungen, zurück ins Hauptmenü, Spiel beenden.
 * Im Einzelspiel steht die Zeit still; im Mehrspielerspiel läuft die Welt weiter (Pause für alle wäre unfair).
 */
UCLASS()
class LASTARROW_API ULAPauseWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Entwicklung: -LAPause=<Reiter> öffnet gleich die Einstellungen. */
	void ShowSettings(int32 Tab);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float DeltaTime) override;

private:
	void ShowMain();
	TSharedRef<SWidget> BuildMain();
	TSharedRef<SWidget> BuildConfirm();
	void Resume();
	void SaveRun();
	void ReturnToMenu();

	TSharedPtr<SBox> Content;
	FString SaveStatus;
	double UnstuckHoldStart = -1.0;   // Echtzeit, seit der "Festgesessen"-Knopf gehalten wird
	static constexpr double UnstuckHoldSeconds = 5.0;
};
