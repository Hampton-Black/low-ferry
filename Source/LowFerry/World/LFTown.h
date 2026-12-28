#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFTown.generated.h"

class UDirectionalLightComponent;
class USkyLightComponent;
class USkyAtmosphereComponent;
class UExponentialHeightFogComponent;

/**
 * Low Ferry itself: the ground, the sky and every grey box, built from code
 * when the night begins. There is one of these in the world.
 */
UCLASS()
class ALFTown : public AActor
{
	GENERATED_BODY()

public:
	ALFTown();

	/** Builds the whole town. Call once, before the player spawns. */
	void Build();

	/** Where the player starts: on the dry lakebed, facing north up the street. */
	FTransform GetArrivalTransform() const;

private:
	void BuildSky();
	void BuildGround();

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY()
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY()
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Fog;
};
