#include "Game/LFGameMode.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "LowFerry.h"
#include "Player/LFPlayerCharacter.h"
#include "Player/LFPlayerController.h"
#include "World/LFTown.h"

ALFGameMode::ALFGameMode()
{
	DefaultPawnClass = ALFPlayerCharacter::StaticClass();
	PlayerControllerClass = ALFPlayerController::StaticClass();
}

void ALFGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// The start map is empty. The town has to exist before the player's pawn spawns.
	Town = GetWorld()->SpawnActor<ALFTown>(ALFTown::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	if (Town)
	{
		Town->Build();
		UE_LOG(LogLowFerry, Display, TEXT("Town built on map %s"), *MapName);
	}
}

APawn* ALFGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	// Ignore the engine map's player start: the player always arrives on the lakebed.
	const FTransform Arrival = Town ? Town->GetArrivalTransform() : SpawnTransform;
	return Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, Arrival);
}

void ALFGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);

	if (NewPlayer && Town)
	{
		NewPlayer->SetControlRotation(Town->GetArrivalTransform().Rotator());
	}
}
