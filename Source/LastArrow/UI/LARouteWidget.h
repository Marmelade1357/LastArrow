#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LARouteWidget.generated.h"

class SBox;

/**
 * Wahl vor jeder normalen Welle (Architektur 8.9): leichte Route (weniger und schwächere Kobolde, normale Belohnung) oder
 * schwere Route (mehr und stärkere Kobolde, bessere Belohnung). Slate, zeigt Gegner und Belohnung beider Wege.
 */
UCLASS()
class LASTARROW_API ULARouteWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	TSharedPtr<SBox> Content;
};
