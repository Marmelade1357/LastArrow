#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LATowerWidget.generated.h"

class ALAPlayerCharacter;
class ALATowerSite;
class SBox;

/**
 * Fenster eines Turmplatzes (Architektur 8.27), reines Slate: leerer Platz = Turm bauen; mit Turm = zwei Verbesserungswege mit je drei
 * Stufen, Zielwahl, Verkaufen. Öffnen mit T am Platz, Schließen mit Esc oder T. Die Welt läuft weiter.
 */
UCLASS()
class LASTARROW_API ULATowerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetSite(ALATowerSite* InSite);
	ALATowerSite* GetSite() const { return Site.Get(); }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float DeltaTime) override;

private:
	void BuildContent();
	int32 MakeSignature() const;
	void Send(uint8 Action);
	void Close();
	ALAPlayerCharacter* GetPlayer() const;

	TSharedPtr<SBox> Content;
	TWeakObjectPtr<ALATowerSite> Site;
	int32 LastSignature = -1;
};
