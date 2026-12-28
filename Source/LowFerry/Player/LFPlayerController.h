#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LFPlayerController.generated.h"

/** The player's controller. Owns the switch between playing and typing. */
UCLASS()
class ALFPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ALFPlayerController();

protected:
	virtual void BeginPlay() override;
};
