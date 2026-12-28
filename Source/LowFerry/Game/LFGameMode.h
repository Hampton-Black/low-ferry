#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LFGameMode.generated.h"

class ALFTown;

/** Builds Low Ferry when the map loads and puts the player on the lakebed. */
UCLASS()
class ALFGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALFGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

	ALFTown* GetTown() const { return Town; }

private:
	UPROPERTY()
	TObjectPtr<ALFTown> Town;
};
