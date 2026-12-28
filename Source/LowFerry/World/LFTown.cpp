#include "World/LFTown.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "World/LFShapeKit.h"

ALFTown::ALFTown()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ALFTown::Build()
{
	BuildSky();
	BuildGround();
}

FTransform ALFTown::GetArrivalTransform() const
{
	// North is +X. The lakebed is south of town.
	return FTransform(FRotator(0.0, 0.0, 0.0), FVector(-6000.0, 0.0, 120.0));
}

void ALFTown::BuildSky()
{
	Sun = NewObject<UDirectionalLightComponent>(this);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(RootComponent);
	Sun->RegisterComponent();
	AddInstanceComponent(Sun);
	Sun->SetWorldRotation(FRotator(-12.0, 105.0, 0.0));
	Sun->SetIntensity(4.0f);
	Sun->SetLightColor(FLinearColor(1.0f, 0.62f, 0.38f));
	Sun->SetAtmosphereSunLight(true);

	Atmosphere = NewObject<USkyAtmosphereComponent>(this);
	Atmosphere->SetupAttachment(RootComponent);
	Atmosphere->RegisterComponent();
	AddInstanceComponent(Atmosphere);

	SkyLight = NewObject<USkyLightComponent>(this);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->RegisterComponent();
	AddInstanceComponent(SkyLight);
	SkyLight->SetRealTimeCapture(true);
	SkyLight->SetIntensity(1.0f);

	Fog = NewObject<UExponentialHeightFogComponent>(this);
	Fog->SetupAttachment(RootComponent);
	Fog->RegisterComponent();
	AddInstanceComponent(Fog);
	Fog->SetFogDensity(0.01f);
	Fog->SetFogInscatteringColor(FLinearColor(0.55f, 0.36f, 0.24f));
}

void ALFTown::BuildGround()
{
	// One slab for the lakebed and the street. Its top face is at Z = 0.
	LFShapeKit::AddBox(this, FVector(0.0, 0.0, -50.0), FVector(40000.0, 40000.0, 100.0), FLinearColor(0.42f, 0.36f, 0.28f));

	// A few boxes so the first screenshot proves shape, colour and shadow.
	LFShapeKit::AddBox(this, FVector(-5200.0, -300.0, 150.0), FVector(300.0, 300.0, 300.0), FLinearColor(0.5f, 0.5f, 0.5f));
	LFShapeKit::AddBox(this, FVector(-5000.0, 350.0, 100.0), FVector(200.0, 200.0, 200.0), FLinearColor(0.35f, 0.4f, 0.5f), LFTags::Metal);
	LFShapeKit::AddText(this, TEXT("LOW FERRY"), FVector(-5100.0, 0.0, 420.0), FRotator(0.0, 180.0, 0.0), 120.0f, FColor(235, 200, 140));
}
