#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Rules/LFShowdownRules.h"
#include "LFKaRound.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/**
 * A Ka round in the air. It flies the route it was given on real seconds, whatever the world's
 * clock is doing, and says so at every point. What it does there was decided at the trigger.
 */
UCLASS()
class ALFKaRound : public AActor
{
	GENERATED_BODY()

public:
	ALFKaRound();

	void Launch(const FLFKaRoute& InRoute);
	/** The showdown calls this, so a round holds still with everything else while the game is paused. */
	void Step(float RealSeconds, TFunctionRef<void(int32)> OnPoint);
	const FLFKaRoute& GetRoute() const { return Route; }
	/** The way behind it, from the muzzle to where it is. */
	TArray<FVector> Trail() const;
	/** The view just behind the round, and where it looks. Bounces swing it round instead of cutting. */
	void Follow(float RealSeconds, FVector& OutEye, FRotator& OutLook);

private:
	FLFKaRoute Route;
	TArray<FVector> Passed;
	FVector Heading = FVector::ZeroVector;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Slug;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Glow;
};
