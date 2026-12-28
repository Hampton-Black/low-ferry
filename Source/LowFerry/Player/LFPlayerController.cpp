#include "Player/LFPlayerController.h"

#include "Dev/LFAutoPlaySubsystem.h"
#include "EnhancedPlayerInput.h"

ALFPlayerController::ALFPlayerController()
{
	// Config/DefaultInput.ini says the same; this makes a missing ini line harmless.
	OverridePlayerInputClass = UEnhancedPlayerInput::StaticClass();
}

void ALFPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (ULFAutoPlaySubsystem::IsRequested())
	{
		// A scripted run drives the game itself. Leave the real mouse and keyboard alone,
		// and do not capture the cursor of whoever is using the computer.
		SetIgnoreLookInput(true);
		SetIgnoreMoveInput(true);
		SetInputMode(FInputModeUIOnly());
		bShowMouseCursor = true;
		return;
	}

	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
}
