#pragma once

#include "CoreMinimal.h"
#include "Rules/LFTypes.h"
#include "World/LFFamilyPose.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;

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
	ELFFamilyRole Family = ELFFamilyRole::None;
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
 * moved, crouched, laid down and hidden as one thing. The parts that are seen do not collide
 * with anything; what a round can hit is decided by the rules, not by these meshes. A figure
 * built to stand in the town also has one unseen box the player cannot walk through.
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
	/** The unseen box that stops the player walking through him, or null for a figure that blocks nothing. It blocks only while the figure is visible. */
	UStaticMeshComponent* Blocker = nullptr;
	/** The gun has been moved to the hand he draws with: see HoldGunAt. */
	bool bGunAtHand = false;
	FLFFigureLook Look;
	TSharedPtr<FLFFamilyPose> Performance;
	ELFFigurePose Pose = ELFFigurePose::Standing;

	bool IsBuilt() const { return Root != nullptr; }
	/** Puts the figure's feet at a world position, facing YawDegrees (0 = north, +X). */
	void SetFeet(const FVector& WorldFeet, double YawDegrees);
	void SetPose(ELFFigurePose InPose);
	void SetGunShown(bool bShown);
	void SetVisible(bool bVisible);
	/** Puts the gun at a point in the world: the hand the rules say he draws with. Call after SetPose and SetFeet, each frame it applies. */
	void HoldGunAt(const FVector& WorldPoint);
	/** Puts the gun back in front of his chest, where it is by default. */
	void HoldGunAtChest();
};

namespace LFFigureKit
{
	/**
	 * Builds a figure owned by Owner, standing at the owner's origin.
	 * bBlocksPlayer gives him a body the player cannot walk through, as people in the town have.
	 * The men in the gunfight are built without one: where they are is the rules' business.
	 */
	FLFFigure Build(AActor* Owner, const FLFFigureLook& Look, bool bBlocksPlayer = true);

	/** Each of the four men has his own coat colour so they can be told apart across a dark deck: Teague a long dark red coat, Odell dusty blue, Wick ochre, Jubal grey-green. */
	FLFFigureLook LookFor(ELFMan Man);
	/** Bray in a faded captain's blue with a cap; Nat small, no hat; Hester in grey; Ines in a clerk's dark green, no hat; Tobiah in sun-bleached tan with a wide hat. */
	FLFFigureLook LookFor(ELFTownsperson Who);
	/** The figure in the window of the house with the laid table: a plain dark shape. */
	FLFFigureLook LookForStranger();
}
