#include "UI/LAUiInput.h"
#include "GameFramework/PlayerController.h"

namespace
{
	TMap<TWeakObjectPtr<const APlayerController>, TSet<const void*>>& Tokens()
	{
		static TMap<TWeakObjectPtr<const APlayerController>, TSet<const void*>> Map;
		return Map;
	}

	void ApplyUi(APlayerController* PC)
	{
		PC->SetShowMouseCursor(true);
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
		PC->SetIgnoreLookInput(true);
		PC->SetIgnoreMoveInput(true);
	}
}

void LAUiInput::Acquire(APlayerController* PC, const void* Token)
{
	if (!PC)
	{
		return;
	}
	// Abgelaufene Einträge (zerstörte Spieler) aufräumen
	for (auto It = Tokens().CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	Tokens().FindOrAdd(PC).Add(Token);
	ApplyUi(PC);   // auch bei einer zweiten Anmeldung erneut setzen: andere Codewege könnten den Modus verstellt haben
}

void LAUiInput::Release(APlayerController* PC, const void* Token)
{
	if (!PC)
	{
		return;
	}
	TSet<const void*>* Set = Tokens().Find(PC);
	if (Set)
	{
		Set->Remove(Token);
	}
	if (Set && !Set->IsEmpty())
	{
		ApplyUi(PC);   // ein anderes Fenster ist noch offen: die Maus bleibt
		return;
	}
	Tokens().Remove(PC);
	PC->SetShowMouseCursor(false);
	PC->SetInputMode(FInputModeGameOnly());
	PC->ResetIgnoreLookInput();
	PC->ResetIgnoreMoveInput();
}

bool LAUiInput::IsAnyOpen(const APlayerController* PC)
{
	const TSet<const void*>* Set = Tokens().Find(PC);
	return Set && !Set->IsEmpty();
}
