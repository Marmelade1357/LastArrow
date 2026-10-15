#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LATowerCommandWidget.generated.h"

class ALATowerSite;
class SBox;

/**
 * Turmkommando (Händler): Die Kamera schwebt über dem Burgvorfeld, über jedem Turmplatz liegt eine Schaltfläche (leer = bauen, sonst Art und Stufen).
 * Ein Klick wählt den Platz; das Fenster rechts (ULATowerWidget) baut, verbessert oder verkauft dort. Das Fenster fängt alle Mausklicks ab, damit im
 * Hintergrund kein Pfeil losgeht. Nur Anzeige und Auswahl: die Aktionen laufen weiter über Server_TowerAction.
 */
UCLASS()
class LASTARROW_API ULATowerCommandWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetSelected(ALATowerSite* Site);
	ALATowerSite* GetSelected() const { return Selected.Get(); }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float DeltaTime) override;

private:
	void BuildContent();
	int32 MakeSignature() const;
	FVector2D ProjectSite(TWeakObjectPtr<ALATowerSite> Site) const;
	void Choose(TWeakObjectPtr<ALATowerSite> Site);

	TSharedPtr<SBox> Content;
	TWeakObjectPtr<ALATowerSite> Selected;
	int32 LastSignature = -1;
};
