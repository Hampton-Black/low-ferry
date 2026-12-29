#include "Fight/LFKaRound.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Rules/LFDeckLayout.h"
#include "World/LFShapeKit.h"

ALFKaRound::ALFKaRound()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ALFKaRound::Launch(const FLFKaRoute& InRoute)
{
	Route = InRoute;
	Passed.Reset();
	Passed.Add(Route.Position());
	Heading = Route.Direction();

	FLFShapeParams Params;
	Params.Shape = ELFShape::Sphere;
	Params.Size = FVector(11.0, 3.4, 3.4);
	Params.bCollide = false;
	Params.bCastShadow = false;
	Params.bRelative = true;
	Slug = LFShapeKit::AddShape(this, Params);
	LFShapeKit::SetGlow(Slug, FLinearColor(6.0f, 3.1f, 2.3f));
	Glow = LFShapeKit::AddPointLight(this, Route.Position(), 900.0f, 420.0f, FLinearColor(1.0f, 0.66f, 0.52f), RootComponent);
	if (Glow)
	{
		Glow->SetCastShadows(false);
		Glow->SetRelativeLocation(FVector::ZeroVector);
	}
	SetActorLocationAndRotation(Route.Position(), Heading.Rotation());
}

void ALFKaRound::Step(float RealSeconds, TFunctionRef<void(int32)> OnPoint)
{
	Route.Advance(RealSeconds, [this, &OnPoint](int32 Index)
	{
		Passed.Add(Route.Points[Index]);
		OnPoint(Index);
	});
	SetActorLocationAndRotation(Route.Position(), Route.Direction().Rotation());
}

TArray<FVector> ALFKaRound::Trail() const
{
	TArray<FVector> Out = Passed;
	Out.Add(Route.Position());
	return Out;
}

void ALFKaRound::Follow(float RealSeconds, FVector& OutEye, FRotator& OutLook)
{
	const float Ease = 1.0f - FMath::Exp(-11.0f * RealSeconds);
	// Turning into a hop shorter than the camera's own distance would put what was struck in the way.
	if (Route.LegLength() >= LFShowdownTuning::BulletCamTurnLeast)
	{
		Heading = FMath::Lerp(Heading, Route.Direction(), static_cast<double>(Ease)).GetSafeNormal();
	}
	if (Heading.IsNearlyZero()) Heading = Route.Direction();
	const FVector At = Route.Position();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Heading).GetSafeNormal();
	OutEye = At - Heading * 118.0 + Right * 24.0 + FVector::UpVector * 20.0;
	// Never under the planks or out over the water.
	const FBox2D Floor = LFDeck::FloorBounds();
	OutEye.X = FMath::Clamp(OutEye.X, Floor.Min.X + 25.0, Floor.Max.X - 25.0);
	OutEye.Y = FMath::Clamp(OutEye.Y, Floor.Min.Y + 25.0, Floor.Max.Y - 25.0);
	OutEye.Z = FMath::Max(OutEye.Z, LFDeck::FloorZ + 35.0);
	OutLook = (At + Heading * 60.0 - OutEye).Rotation();
}
