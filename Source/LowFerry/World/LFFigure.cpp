#include "World/LFFigure.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Rules/LFDeckLayout.h"
#include "World/LFShapeKit.h"

namespace LFFigurePrivate
{
	// Every size here is in cm for a man 175 cm tall, feet at Z = 0, facing +X, with Y across
	// his shoulders. A figure of another height is the same shape, scaled.
	constexpr double DesignHeight = 175.0;

	constexpr double LegsDeep = 28.0;
	constexpr double LegsWide = 45.0;
	constexpr double LegsTall = 85.0;
	constexpr double CoatDeep = 32.0;
	constexpr double CoatWide = 55.0;
	constexpr double CoatTall = 70.0;
	constexpr double HeadSize = 26.0;
	constexpr double BrimAcross = 55.0;
	constexpr double BrimThick = 4.0;
	constexpr double CrownAcross = 28.0;
	constexpr double CrownTall = 14.0;
	constexpr double GunLong = 30.0;
	constexpr double GunWide = 6.0;
	constexpr double GunTall = 10.0;

	// Heights measured from the middle of the head, so the hat and collar follow it down into a crouch.
	constexpr double CollarBelowHead = 8.0;
	constexpr double BrimAboveHead = 7.0;
	constexpr double CrownAboveHead = 15.0;
	constexpr double HatTopAboveHead = 22.0;
	constexpr double BareTopAboveHead = 13.0;

	// Crouched: the coat hunches and the legs fold forward under it.
	constexpr double CrouchedCoatTall = 46.0;
	constexpr double CrouchedLegsDeep = 44.0;
	constexpr double CrouchedLegsForward = 6.0;

	/** The unseen box that stops the player: this much across, and as tall as the figure. */
	constexpr double BlockerAcross = 50.0;

	/** A bare pivot on the owner. With no parent it becomes the owner's root. */
	USceneComponent* AddPivot(AActor* Owner, USceneComponent* Parent)
	{
		USceneComponent* Pivot = NewObject<USceneComponent>(Owner);
		Pivot->SetMobility(EComponentMobility::Movable);
		if (Parent)
		{
			Pivot->SetupAttachment(Parent);
		}
		else
		{
			Owner->SetRootComponent(Pivot);
		}
		Pivot->RegisterComponent();
		Owner->AddInstanceComponent(Pivot);
		return Pivot;
	}

	UStaticMeshComponent* AddPart(AActor* Owner, USceneComponent* Body, ELFShape Shape, const FLinearColor& Color)
	{
		FLFShapeParams Params;
		Params.Shape = Shape;
		Params.Color = Color;
		Params.bCollide = false;
		Params.bCastShadow = true;
		Params.bRelative = true;
		return LFShapeKit::AddShape(Owner, Params, Body);
	}

	void Place(UStaticMeshComponent* Part, const FVector& Centre, const FVector& Size, double Scale, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		if (Part)
		{
			Part->SetRelativeLocationAndRotation(Centre * Scale, Rotation);
			// Engine shapes are 100 cm across.
			Part->SetRelativeScale3D(Size * Scale / 100.0);
		}
	}

	/** The pivot the body parts hang from. It sits on the root and is only turned to lay the figure down. */
	USceneComponent* BodyOf(const FLFFigure& Figure)
	{
		USceneComponent* Body = Figure.Legs ? Figure.Legs->GetAttachParent() : nullptr;
		return Body != Figure.Root ? Body : nullptr;
	}

	/** Puts every part where the figure's pose and height say it goes. */
	void Layout(const FLFFigure& Figure)
	{
		if (!Figure.Root)
		{
			return;
		}

		const double Scale = FMath::Max(Figure.Look.Height, 1.0) / DesignHeight;
		const bool bCrouched = Figure.Pose == ELFFigurePose::Crouched;
		const bool bDown = Figure.Pose == ELFFigurePose::Down;

		// Crouched, the top of the hat comes down to the height the rules give a crouching man.
		const double HeadZ = bCrouched
			? LFDeck::BodyCrouched.Z - HatTopAboveHead
			: LegsTall + CoatTall + CollarBelowHead;
		const double CoatHeight = bCrouched ? CrouchedCoatTall : CoatTall;
		const double CoatTop = HeadZ - CollarBelowHead;
		const double LegsHeight = CoatTop - CoatHeight;
		const double CoatMidZ = CoatTop - CoatHeight * 0.5;

		if (USceneComponent* Body = BodyOf(Figure))
		{
			// Down: tipped onto his back, head away from where he was facing, and raised by half
			// his depth so his back rests on the floor rather than in it.
			Body->SetRelativeLocationAndRotation(
				bDown ? FVector(0.0, 0.0, CoatDeep * 0.5 * Scale) : FVector::ZeroVector,
				bDown ? FRotator(90.0, 0.0, 0.0) : FRotator::ZeroRotator);
		}

		Place(Figure.Legs,
			FVector(bCrouched ? CrouchedLegsForward : 0.0, 0.0, LegsHeight * 0.5),
			FVector(bCrouched ? CrouchedLegsDeep : LegsDeep, LegsWide, LegsHeight), Scale);
		Place(Figure.Coat, FVector(0.0, 0.0, CoatMidZ), FVector(CoatDeep, CoatWide, CoatHeight), Scale);
		Place(Figure.Head, FVector(0.0, 0.0, HeadZ), FVector(HeadSize), Scale);

		if (bDown)
		{
			// Lying down, the body's own X points at the sky and the floor is half a coat's depth
			// below its middle. The hat has come off and lies flat beside his head; the gun lies by his hand.
			const double FloorX = -CoatDeep * 0.5;
			const FRotator Flat(-90.0, 0.0, 0.0);
			Place(Figure.HatBrim, FVector(FloorX + BrimThick * 0.5, 48.0, HeadZ + 14.0), FVector(BrimAcross, BrimAcross, BrimThick), Scale, Flat);
			Place(Figure.HatCrown, FVector(FloorX + BrimThick + CrownTall * 0.5, 48.0, HeadZ + 14.0), FVector(CrownAcross, CrownAcross, CrownTall), Scale, Flat);
			Place(Figure.Gun, FVector(FloorX + GunTall * 0.5, 42.0, CoatMidZ - 18.0), FVector(GunLong, GunWide, GunTall), Scale, FRotator(90.0, 0.0, 0.0));
		}
		else
		{
			Place(Figure.HatBrim, FVector(0.0, 0.0, HeadZ + BrimAboveHead), FVector(BrimAcross, BrimAcross, BrimThick), Scale);
			Place(Figure.HatCrown, FVector(0.0, 0.0, HeadZ + CrownAboveHead), FVector(CrownAcross, CrownAcross, CrownTall), Scale);
			// Held out in front of the right side of the chest.
			Place(Figure.Gun, FVector(CoatDeep * 0.5 + GunLong * 0.5 + 4.0, 22.0, CoatMidZ + 10.0), FVector(GunLong, GunWide, GunTall), Scale);
		}
	}
}

void FLFFigure::SetFeet(const FVector& WorldFeet, double YawDegrees)
{
	if (Root)
	{
		Root->SetWorldLocationAndRotation(WorldFeet, FRotator(0.0, YawDegrees, 0.0));
	}
}

void FLFFigure::SetPose(ELFFigurePose InPose)
{
	if (!Root || Pose == InPose)
	{
		return;
	}
	Pose = InPose;
	LFFigurePrivate::Layout(*this);
}

// The whole figure is shown or hidden with the components' visible flag; the gun uses the
// separate hidden-in-game flag, so it keeps its own state while the figure is hidden.

void FLFFigure::SetGunShown(bool bShown)
{
	if (Gun)
	{
		Gun->SetHiddenInGame(!bShown || Performance.IsValid());
	}
}

void FLFFigure::SetVisible(bool bVisible)
{
	// Asking again for the same state would still dirty every part, so only act on a change.
	if (Root && Root->GetVisibleFlag() != bVisible)
	{
		Root->SetVisibility(bVisible, true);
		if (!bVisible && Performance) Performance->LeaveFrame();
		if (Blocker)
		{
			// Nobody is stopped by a man who is not there.
			Blocker->SetCollisionEnabled(bVisible ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		}
	}
}

void FLFFigure::HoldGunAt(const FVector& WorldPoint)
{
	if (Gun)
	{
		Gun->SetWorldLocation(WorldPoint);
		bGunAtHand = true;
	}
}

void FLFFigure::HoldGunAtChest()
{
	if (bGunAtHand)
	{
		bGunAtHand = false;
		LFFigurePrivate::Layout(*this);
	}
}

FLFFigure LFFigureKit::Build(AActor* Owner, const FLFFigureLook& Look, bool bBlocksPlayer)
{
	FLFFigure Figure;
	Figure.Look = Look;
	if (!Owner)
	{
		return Figure;
	}

	Figure.Root = LFFigurePrivate::AddPivot(Owner, Owner->GetRootComponent());
	USceneComponent* Body = LFFigurePrivate::AddPivot(Owner, Figure.Root);

	Figure.Legs = LFFigurePrivate::AddPart(Owner, Body, ELFShape::Box, Look.Legs);
	Figure.Coat = LFFigurePrivate::AddPart(Owner, Body, ELFShape::Box, Look.Coat);
	Figure.Head = LFFigurePrivate::AddPart(Owner, Body, ELFShape::Sphere, Look.Skin);
	if (Look.bHat)
	{
		Figure.HatBrim = LFFigurePrivate::AddPart(Owner, Body, ELFShape::Cylinder, Look.Hat);
		Figure.HatCrown = LFFigurePrivate::AddPart(Owner, Body, ELFShape::Cylinder, Look.Hat);
	}
	Figure.Gun = LFFigurePrivate::AddPart(Owner, Body, ELFShape::Box, FLinearColor(0.04f, 0.04f, 0.05f));

	if (bBlocksPlayer)
	{
		// One plain box on the root, so it stays upright whatever the body does. It is never drawn,
		// and it stops the player's body only: the camera, and anything else that asks, passes through.
		const double Scale = FMath::Max(Look.Height, 1.0) / LFFigurePrivate::DesignHeight;
		const double Tall = LFFigurePrivate::DesignHeight * Scale;
		FLFShapeParams Params;
		Params.Shape = ELFShape::Box;
		Params.Center = FVector(0.0, 0.0, Tall * 0.5);
		Params.Size = FVector(LFFigurePrivate::BlockerAcross * Scale, LFFigurePrivate::BlockerAcross * Scale, Tall);
		Params.bCollide = false;
		Params.bCastShadow = false;
		Params.bRelative = true;
		Figure.Blocker = LFShapeKit::AddShape(Owner, Params, Figure.Root);
		if (Figure.Blocker)
		{
			Figure.Blocker->SetHiddenInGame(true);
			Figure.Blocker->SetCollisionObjectType(ECC_WorldDynamic);
			Figure.Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
			Figure.Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
			Figure.Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		}
	}

	Figure.Pose = ELFFigurePose::Standing;
	LFFigurePrivate::Layout(Figure);
	if (Look.Family != ELFFamilyRole::None && !FParse::Param(FCommandLine::Get(), TEXT("LFBlockout")))
	{
		TSharedPtr<FLFFamilyPose> Actor = MakeShared<FLFFamilyPose>();
		if (Actor->Build(Figure.Root, Look.Family, Look.Height, !bBlocksPlayer))
		{
			Figure.Performance = MoveTemp(Actor);
			Body->SetHiddenInGame(true, true);
		}
	}
	return Figure;
}

FLFFigureLook LFFigureKit::LookFor(ELFMan Man)
{
	// Muted, but far enough apart in hue to tell the four men apart by lamplight.
	FLFFigureLook Look;
	switch (Man)
	{
	case ELFMan::Teague:
		Look.Family = ELFFamilyRole::Teague;
		Look.Height = 181.0;
		// The coat is long: the legs take its colour.
		Look.Coat = FLinearColor(0.34f, 0.07f, 0.06f);
		Look.Legs = FLinearColor(0.26f, 0.06f, 0.05f);
		Look.Hat = FLinearColor(0.07f, 0.05f, 0.05f);
		Look.Skin = FLinearColor(0.66f, 0.50f, 0.40f);
		break;
	case ELFMan::Pike:
		Look.Family = ELFFamilyRole::Odell;
		if (!FParse::Param(FCommandLine::Get(), TEXT("LFBlockout"))) Look.Height = 181.;
		Look.Coat = FLinearColor(0.27f, 0.38f, 0.50f);
		Look.Legs = FLinearColor(0.13f, 0.14f, 0.17f);
		Look.Hat = FLinearColor(0.16f, 0.18f, 0.22f);
		Look.Skin = FLinearColor(0.74f, 0.57f, 0.44f);
		break;
	case ELFMan::Marrow:
		Look.Family = ELFFamilyRole::Wick;
		if (!FParse::Param(FCommandLine::Get(), TEXT("LFBlockout"))) Look.Height = 179.0;
		Look.Coat = FLinearColor(0.62f, 0.45f, 0.15f);
		Look.Legs = FLinearColor(0.18f, 0.14f, 0.09f);
		Look.Hat = FLinearColor(0.30f, 0.22f, 0.10f);
		Look.Skin = FLinearColor(0.76f, 0.60f, 0.48f);
		break;
	case ELFMan::Reese:
		Look.Family = ELFFamilyRole::Jubal;
		if (!FParse::Param(FCommandLine::Get(), TEXT("LFBlockout"))) Look.Height = 189.0;
		Look.Coat = FLinearColor(0.32f, 0.42f, 0.30f);
		Look.Legs = FLinearColor(0.13f, 0.15f, 0.12f);
		Look.Hat = FLinearColor(0.17f, 0.20f, 0.15f);
		Look.Skin = FLinearColor(0.58f, 0.43f, 0.33f);
		break;
	}
	return Look;
}

FLFFigureLook LFFigureKit::LookFor(ELFTownsperson Who)
{
	FLFFigureLook Look;
	switch (Who)
	{
	case ELFTownsperson::Bray:
		Look.Family = ELFFamilyRole::Bray;
		Look.Height = 171.0;
		// A captain's blue gone pale at the seams, and a dark cap.
		Look.Coat = FLinearColor(0.17f, 0.23f, 0.37f);
		Look.Legs = FLinearColor(0.10f, 0.11f, 0.16f);
		Look.Hat = FLinearColor(0.07f, 0.08f, 0.14f);
		Look.Skin = FLinearColor(0.70f, 0.53f, 0.41f);
		break;
	case ELFTownsperson::Nat:
		Look.Family = ELFFamilyRole::Nat;
		Look.Coat = FLinearColor(0.44f, 0.33f, 0.22f);
		Look.Legs = FLinearColor(0.20f, 0.17f, 0.14f);
		Look.Skin = FLinearColor(0.76f, 0.59f, 0.46f);
		Look.bHat = false;
		Look.Height = 120.0;
		break;
	case ELFTownsperson::Hester:
		Look.Family = ELFFamilyRole::Hester;
		Look.Coat = FLinearColor(0.43f, 0.43f, 0.45f);
		Look.Legs = FLinearColor(0.33f, 0.33f, 0.35f);
		Look.Skin = FLinearColor(0.72f, 0.57f, 0.47f);
		Look.bHat = false;
		Look.Height = 162.0;
		break;
	case ELFTownsperson::Ines:
		Look.Family = ELFFamilyRole::Ines;
		Look.Coat = FLinearColor(0.10f, 0.25f, 0.17f);
		Look.Legs = FLinearColor(0.09f, 0.12f, 0.10f);
		Look.Skin = FLinearColor(0.64f, 0.47f, 0.36f);
		Look.bHat = false;
		Look.Height = 165.0;
		break;
	case ELFTownsperson::Tobiah:
		Look.Family = ELFFamilyRole::Tobiah;
		Look.Coat = FLinearColor(0.66f, 0.56f, 0.40f);
		Look.Legs = FLinearColor(0.36f, 0.30f, 0.22f);
		Look.Hat = FLinearColor(0.56f, 0.48f, 0.34f);
		Look.Skin = FLinearColor(0.52f, 0.37f, 0.27f);
		Look.Height = 170.0;
		break;
	}
	return Look;
}

FLFFigureLook LFFigureKit::LookForStranger()
{
	// Seen against a lit window: one dark shape, nothing to know them by.
	FLFFigureLook Look;
	const FLinearColor Dark(0.035f, 0.035f, 0.04f);
	Look.Coat = Dark;
	Look.Legs = Dark;
	Look.Skin = Dark;
	Look.Hat = Dark;
	Look.bHat = false;
	return Look;
}
