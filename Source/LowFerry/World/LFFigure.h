#pragma once

#include "CoreMinimal.h"
#include "Rules/LFTypes.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

enum class ELFFigurePose : uint8
{
	Standing,
	/** Knees bent behind cover: about 105 cm tall. */
	Crouched,
	/** Lying on the deck. */
	Down
};

/** What a blocky person looks like. Colours are flat; there are no textures. */
struct FLFFigureLook
{
	FLinearColor Coat = FLinearColor(0.20f, 0.18f, 0.16f);
	FLinearColor Legs = FLinearColor(0.12f, 0.11f, 0.10f);
	FLinearColor Skin = FLinearColor(0.72f, 0.55f, 0.42f);
	FLinearColor Hat = FLinearColor(0.10f, 0.09f, 0.08f);
	bool bHat = true;
	/** Standing height in cm. Nat is small (about 120). */
	double Height = 175.0;
};

/**
 * A person made of engine shapes under one root component, so the whole figure can be
 * moved, crouched, laid down, hidden and labelled as one thing. The parts do not collide
 * with anything; what a round can hit is decided by the rules, not by these meshes.
 * The owning actor keeps the components alive.
 */
struct FLFFigure
{
	USceneComponent* Root = nullptr;
	UStaticMeshComponent* Legs = nullptr;
	UStaticMeshComponent* Coat = nullptr;
	UStaticMeshComponent* Head = nullptr;
	UStaticMeshComponent* HatBrim = nullptr;
	UStaticMeshComponent* HatCrown = nullptr;
	UStaticMeshComponent* Gun = nullptr;
	/** Floats above the head. Hidden until SetLabel is given text. */
	UTextRenderComponent* Label = nullptr;
	FLFFigureLook Look;
	ELFFigurePose Pose = ELFFigurePose::Standing;

	bool IsBuilt() const { return Root != nullptr; }
	/** Puts the figure's feet at a world position, facing YawDegrees (0 = north, +X). */
	void SetFeet(const FVector& WorldFeet, double YawDegrees);
	void SetPose(ELFFigurePose InPose);
	void SetGunShown(bool bShown);
	void SetVisible(bool bVisible);
	/** Empty text hides the label. */
	void SetLabel(const FString& Text, const FColor& Color);
	/** Turns the label to face a camera. Call each frame while the label shows. */
	void FaceLabelTo(const FVector& CameraLocation);
};

namespace LFFigureKit
{
	/** Builds a figure owned by Owner, standing at the owner's origin. */
	FLFFigure Build(AActor* Owner, const FLFFigureLook& Look);

	/** Each of the four men has his own coat colour so they can be told apart across a dark deck: Teague a long dark red coat, Odell dusty blue, Wick ochre, Jubal grey-green. */
	FLFFigureLook LookFor(ELFMan Man);
	/** Bray in a faded captain's blue with a cap; Nat small, no hat; Hester in grey; Ines in a clerk's dark green, no hat; Tobiah in sun-bleached tan with a wide hat. */
	FLFFigureLook LookFor(ELFTownsperson Who);
	/** The figure in the window of the house with the laid table: a plain dark shape. */
	FLFFigureLook LookForStranger();
}
