#include "World/LFTown.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "Fight/LFFightDirector.h"
#include "Game/LFGameMode.h"
#include "Player/LFPlayerCharacter.h"
#include "Player/LFPlayerController.h"
#include "UI/LFHudModel.h"
#include "Engine/TextureCube.h"
#include "LowFerry.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFShotScene.h"
#include "Rules/LFTypes.h"
#include "Rules/LFTuning.h"
#include "Story/LFStory.h"
#include "World/LFShapeKit.h"

namespace LFTownPrivate
{
	// =====================================================================================
	// The three looks. Auto-exposure is off in the config, so these numbers are what is seen.
	//
	// The sun and the moon are in lux. Point lights are in the engine's plain units: the light
	// falling on a surface d cm away is 16 * Intensity / (d * d) lux. The ambient is a flat grey
	// cube (about 0.78 bright) times the sky intensity, the same from every side, so it is a
	// floor that never follows the sun.
	// =====================================================================================

	// Dusk: low warm sun from the west, cool fill.
	const FRotator DuskSunRotation(-12.0, 105.0, 0.0);
	constexpr float DuskSunIntensity = 5.5f;
	const FLinearColor DuskSunColor(1.0f, 0.58f, 0.32f);
	constexpr float DuskSkyIntensity = 0.26f;
	const FLinearColor DuskSkyColor(0.72f, 0.70f, 0.88f);
	constexpr float DuskFogDensity = 0.002f;
	const FLinearColor DuskFogColor(0.55f, 0.36f, 0.24f);

	// Night: a dim moon from behind the saloon, a low blue floor. The lamp and the windows do the rest.
	const FRotator NightMoonRotation(-50.0, 200.0, 0.0);
	constexpr float NightMoonIntensity = 0.5f;
	const FLinearColor NightMoonColor(0.60f, 0.72f, 1.0f);
	constexpr float NightSkyIntensity = 0.18f;
	const FLinearColor NightSkyColor(0.45f, 0.60f, 1.0f);
	constexpr float NightFogDensity = 0.004f;
	const FLinearColor NightFogColor(0.012f, 0.018f, 0.035f);

	// The laundromat: no sun, a strong white floor, white tubes. Nothing casts a shadow.
	constexpr float LaundromatSkyIntensity = 0.30f;
	const FLinearColor LaundromatSkyColor(1.0f, 1.0f, 1.0f);
	constexpr float LaundromatTubeIntensity = 1300.0f;
	constexpr float LaundromatTubeRadius = 900.0f;
	const FLinearColor LaundromatTubeColor(1.0f, 1.0f, 1.0f);

	// The deck lamp. Its strength is set from how high it hangs, so the planks straight under it get this much.
	constexpr double DeckLampLuxBelow = 12.0;
	constexpr float DeckLampRadius = 3200.0f;
	const FLinearColor DeckLampColor(1.0f, 0.74f, 0.42f);
	constexpr float DeckLampGlowIntensity = 400.0f;
	/** How much brighter than its paint a lit lamp's glass shines, so the lamp is the brightest thing where it hangs. */
	constexpr float DeckLampGlassGlow = 4.0f;
	constexpr float WindowLampGlassGlow = 2.0f;

	// Warm lights in town. None of them casts a shadow.
	const FLinearColor WarmLightColor(1.0f, 0.72f, 0.42f);
	constexpr float HouseLightIntensity = 6000.0f;
	constexpr float HouseLightRadius = 700.0f;
	constexpr float SaloonLightIntensity = 8000.0f;
	/** Kept short of the saloon's south wall, so the deck stays dark when its own lamp is out. */
	constexpr float SaloonLightRadius = 560.0f;
	constexpr float SignLanternIntensity = 4000.0f;
	constexpr float SignLanternRadius = 600.0f;
	constexpr float WindowLampIntensity = 2500.0f;
	constexpr float WindowLampRadius = 600.0f;
	constexpr float WindowLampGlowIntensity = 300.0f;
	constexpr float OfficeLampIntensity = 5000.0f;
	constexpr float OfficeLampRadius = 650.0f;

	// The two strange doors.
	const FLinearColor ClosetLightColor(1.0f, 1.0f, 1.0f);
	constexpr float ClosetLightIntensity = 9000.0f;
	constexpr float ClosetLightRadius = 800.0f;
	constexpr float OfficeDoorLightIntensity = 24000.0f;
	constexpr float OfficeDoorLightRadius = 1500.0f;
	const FLinearColor HutLightColor(1.0f, 0.55f, 0.22f);
	constexpr float HutLightIntensity = 5000.0f;
	constexpr float HutLightRadius = 420.0f;

	constexpr float DrumDegreesPerSecond = 80.0f;

	// =====================================================================================
	// Colours: a handful, all weathered.
	// =====================================================================================

	const FLinearColor LakebedColor(0.58f, 0.52f, 0.42f);
	const FLinearColor StreetColor(0.36f, 0.31f, 0.25f);
	const FLinearColor WoodGrey(0.42f, 0.40f, 0.37f);
	const FLinearColor WoodBrown(0.36f, 0.27f, 0.19f);
	const FLinearColor WoodPale(0.52f, 0.47f, 0.39f);
	const FLinearColor WoodDark(0.20f, 0.15f, 0.11f);
	const FLinearColor StoneColor(0.45f, 0.44f, 0.42f);
	const FLinearColor IronColor(0.10f, 0.10f, 0.11f);
	const FLinearColor PaperColor(0.80f, 0.76f, 0.66f);
	const FLinearColor SepiaColor(0.55f, 0.46f, 0.34f);
	/** The people in a photograph: dark shapes on the sepia, and a paler one for a child in front. */
	const FLinearColor PhotoDarkColor(0.16f, 0.12f, 0.08f);
	const FLinearColor PhotoMidColor(0.30f, 0.23f, 0.15f);
	const FLinearColor TinColor(0.58f, 0.58f, 0.56f);
	const FLinearColor ClothColor(0.80f, 0.78f, 0.70f);
	const FLinearColor LampLitColor(1.0f, 0.88f, 0.55f);
	const FLinearColor LampOutColor(0.10f, 0.10f, 0.11f);
	const FLinearColor DeckPlankColor(0.30f, 0.21f, 0.13f);
	const FLinearColor DeckWallColor(0.45f, 0.44f, 0.42f);
	const FLinearColor HullColor(0.16f, 0.14f, 0.13f);
	const FLinearColor BucketWetColor(0.17f, 0.12f, 0.08f);
	const FLinearColor BucketDryColor(0.55f, 0.47f, 0.36f);
	const FLinearColor WaterDarkColor(0.04f, 0.06f, 0.08f);
	const FLinearColor DustColor(0.62f, 0.56f, 0.45f);
	const FLinearColor LaundromatWallColor(0.78f, 0.79f, 0.76f);
	const FLinearColor LaundromatFloorColor(0.46f, 0.56f, 0.49f);
	const FLinearColor MachineColor(0.90f, 0.92f, 0.96f);
	const FLinearColor ChairColor(0.80f, 0.42f, 0.16f);

	const FColor SignPaint(228, 216, 190);
	const FColor LetterPaint(215, 205, 180);

	// =====================================================================================
	// Where things are. +X is north, +Y is east.
	// =====================================================================================

	constexpr double StreetSouthX = -5000.0;
	constexpr double StreetWidth = 400.0;
	constexpr double ArrivalX = -6000.0;

	constexpr double LaundromatX = 0.0;
	constexpr double LaundromatY = 30000.0;
	constexpr double LaundromatHalfX = 450.0;
	constexpr double LaundromatHalfY = 350.0;
	constexpr double LaundromatHeight = 300.0;

	/** In front of the closet door, behind the telegraph counter. */
	const FVector ClosetStandFeet(-380.0, 930.0, 0.0);

	constexpr double ClosetShutYaw = 0.0;
	constexpr double ClosetOpenYaw = -165.0;
	constexpr double HutShutYaw = 180.0;
	constexpr double HutAjarYaw = 215.0;

	// =====================================================================================
	// Small builders.
	// =====================================================================================

	UStaticMeshComponent* AddPart(AActor* Owner, ELFShape Shape, const FVector& Center, const FVector& Size, const FRotator& Rotation, const FLinearColor& Color, bool bCollide, bool bCastShadow = true)
	{
		FLFShapeParams Params;
		Params.Shape = Shape;
		Params.Center = Center;
		Params.Size = Size;
		Params.Rotation = Rotation;
		Params.Color = Color;
		Params.bCollide = bCollide;
		Params.bCastShadow = bCastShadow;
		return LFShapeKit::AddShape(Owner, Params);
	}

	/** A box the player cannot walk through. */
	UStaticMeshComponent* Solid(AActor* Owner, const FVector& Center, const FVector& Size, const FLinearColor& Color, double YawDegrees = 0.0)
	{
		return AddPart(Owner, ELFShape::Box, Center, Size, FRotator(0.0, YawDegrees, 0.0), Color, true);
	}

	/** Something to look at that blocks nothing. */
	UStaticMeshComponent* Deco(AActor* Owner, ELFShape Shape, const FVector& Center, const FVector& Size, const FLinearColor& Color, double YawDegrees = 0.0)
	{
		return AddPart(Owner, Shape, Center, Size, FRotator(0.0, YawDegrees, 0.0), Color, false);
	}

	/** Thin posts would make the third-person camera jump as it swings past them. */
	void IgnoreCamera(UStaticMeshComponent* Part)
	{
		if (Part)
		{
			Part->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		}
	}

	/** A point light that casts no shadow. */
	UPointLightComponent* GlowLight(AActor* Owner, const FVector& Location, float Intensity, float Radius, const FLinearColor& Color)
	{
		UPointLightComponent* Light = LFShapeKit::AddPointLight(Owner, Location, Intensity, Radius, Color);
		if (Light)
		{
			Light->SetCastShadows(false);
		}
		return Light;
	}

	/** Lettering painted on something. YawDegrees is the way the lettering faces (0 = north). */
	UTextRenderComponent* WorldLabel(AActor* Owner, const FString& Text, const FVector& Location, double YawDegrees, float WorldSize, const FColor& Color)
	{
		UTextRenderComponent* Lettering = LFShapeKit::AddText(Owner, Text, Location, FRotator(0.0, YawDegrees, 0.0), WorldSize, Color);
		if (Lettering)
		{
			Lettering->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Lettering->SetCastShadow(false);
		}
		return Lettering;
	}

	/** An empty turning point: a door's hinge, a drum's axle. What is attached to it turns with it. */
	USceneComponent* AddPivot(AActor* Owner, const FVector& Location, const FRotator& Rotation)
	{
		if (!Owner)
		{
			return nullptr;
		}
		USceneComponent* Pivot = NewObject<USceneComponent>(Owner);
		Pivot->SetMobility(EComponentMobility::Movable);
		Pivot->SetupAttachment(Owner->GetRootComponent());
		Pivot->RegisterComponent();
		Owner->AddInstanceComponent(Pivot);
		Pivot->SetWorldLocationAndRotation(Location, Rotation);
		return Pivot;
	}

	/** A shape placed in a pivot's own space. */
	UStaticMeshComponent* AddOnPivot(AActor* Owner, USceneComponent* Pivot, ELFShape Shape, const FVector& LocalCenter, const FVector& Size, const FLinearColor& Color, bool bCollide)
	{
		FLFShapeParams Params;
		Params.Shape = Shape;
		Params.Center = LocalCenter;
		Params.Size = Size;
		Params.Color = Color;
		Params.bCollide = bCollide;
		Params.bRelative = true;
		return LFShapeKit::AddShape(Owner, Params, Pivot);
	}

	/** A door leaf. The hinge stands at the foot of one jamb and the leaf runs along the hinge's own forward when shut. */
	UStaticMeshComponent* AddLeaf(AActor* Owner, USceneComponent* Hinge, double Width, double Height, double Thick, const FLinearColor& Color)
	{
		return AddOnPivot(Owner, Hinge, ELFShape::Box, FVector(0.5 * Width, 0.0, 0.5 * Height), FVector(Width, Thick, Height), Color, true);
	}

	template <typename ComponentType>
	void ShowAll(const TArray<TObjectPtr<ComponentType>>& Parts, bool bShow)
	{
		for (const TObjectPtr<ComponentType>& Part : Parts)
		{
			if (Part)
			{
				Part->SetVisibility(bShow);
			}
		}
	}

	// ---- Walls with gaps -----------------------------------------------------------------

	/** A hole in a wall: a door (from the floor up) or a window. */
	struct FLFTownGap
	{
		/** World position of the gap's middle along the wall's run. */
		double Along = 0.0;
		double Width = 140.0;
		/** Heights above the wall's foot. */
		double Bottom = 0.0;
		double Top = 230.0;
	};

	FLFTownGap MakeGap(double Along, double Width, double Bottom, double Top)
	{
		FLFTownGap Gap;
		Gap.Along = Along;
		Gap.Width = Width;
		Gap.Bottom = Bottom;
		Gap.Top = Top;
		return Gap;
	}

	FLFTownGap DoorGap(double Along)
	{
		return MakeGap(Along, 140.0, 0.0, 230.0);
	}

	FLFTownGap WindowGap(double Along, double Width = 120.0)
	{
		return MakeGap(Along, Width, 95.0, 205.0);
	}

	/**
	 * One straight wall. It runs along X when bAlongX, else along Y; Fixed is its centre line
	 * on the other axis. Gaps are cut out and the wall is built as boxes around them.
	 */
	void AddWall(AActor* Owner, bool bAlongX, double Fixed, double From, double To, double BaseZ, double Height, double Thick, const FLinearColor& Color, const TArray<FLFTownGap>& Gaps, bool bOnlyCollision = false)
	{
		auto Stretch = [&](double RunFrom, double RunTo, double Low, double High)
		{
			if (RunTo - RunFrom < 1.0 || High - Low < 1.0)
			{
				return;
			}
			const double Mid = 0.5 * (RunFrom + RunTo);
			const double MidZ = BaseZ + 0.5 * (Low + High);
			const FVector Center = bAlongX ? FVector(Mid, Fixed, MidZ) : FVector(Fixed, Mid, MidZ);
			const FVector Size = bAlongX ? FVector(RunTo - RunFrom, Thick, High - Low) : FVector(Thick, RunTo - RunFrom, High - Low);
			UStaticMeshComponent* WallPart = LFShapeKit::AddBox(Owner, Center, Size, Color);
			if (bOnlyCollision && WallPart)
			{
				WallPart->SetHiddenInGame(true);
				WallPart->SetCastShadow(false);
			}
		};

		TArray<FLFTownGap> Sorted = Gaps;
		Sorted.Sort([](const FLFTownGap& Left, const FLFTownGap& Right) { return Left.Along < Right.Along; });

		double Cursor = From;
		for (const FLFTownGap& Gap : Sorted)
		{
			const double GapFrom = FMath::Max(Gap.Along - 0.5 * Gap.Width, Cursor);
			const double GapTo = FMath::Min(Gap.Along + 0.5 * Gap.Width, To);
			if (GapTo <= GapFrom)
			{
				continue;
			}
			Stretch(Cursor, GapFrom, 0.0, Height);
			Stretch(GapFrom, GapTo, 0.0, Gap.Bottom);
			Stretch(GapFrom, GapTo, Gap.Top, Height);
			Cursor = GapTo;
		}
		Stretch(Cursor, To, 0.0, Height);
	}

	/** A plain box of a building with no roof, so the camera can see in. The numbers are its outside. */
	struct FLFTownRoom
	{
		double X0 = 0.0;
		double X1 = 0.0;
		double Y0 = 0.0;
		double Y1 = 0.0;
		double BaseZ = 0.0;
		double Height = 320.0;
		double Thick = 25.0;
		FLinearColor Color = FLinearColor(0.42f, 0.40f, 0.37f);
	};

	FLFTownRoom MakeRoom(double X0, double X1, double Y0, double Y1, const FLinearColor& Color)
	{
		FLFTownRoom Room;
		Room.X0 = X0;
		Room.X1 = X1;
		Room.Y0 = Y0;
		Room.Y1 = Y1;
		Room.Color = Color;
		return Room;
	}

	/**
	 * The four walls. Gaps in the south and north walls are placed by their world Y; gaps in
	 * the west and east walls by their world X.
	 */
	void AddRoom(AActor* Owner, const FLFTownRoom& Room, const TArray<FLFTownGap>& South, const TArray<FLFTownGap>& North, const TArray<FLFTownGap>& West, const TArray<FLFTownGap>& East, bool bOnlyCollision = false)
	{
		const double Thick = Room.Thick;
		AddWall(Owner, false, Room.X0 + 0.5 * Thick, Room.Y0, Room.Y1, Room.BaseZ, Room.Height, Thick, Room.Color, South, bOnlyCollision);
		AddWall(Owner, false, Room.X1 - 0.5 * Thick, Room.Y0, Room.Y1, Room.BaseZ, Room.Height, Thick, Room.Color, North, bOnlyCollision);
		AddWall(Owner, true, Room.Y0 + 0.5 * Thick, Room.X0 + Thick, Room.X1 - Thick, Room.BaseZ, Room.Height, Thick, Room.Color, West, bOnlyCollision);
		AddWall(Owner, true, Room.Y1 - 0.5 * Thick, Room.X0 + Thick, Room.X1 - Thick, Room.BaseZ, Room.Height, Thick, Room.Color, East, bOnlyCollision);
	}

	/** A seat and a back. The sitter would face YawDegrees. */
	void AddChair(AActor* Owner, const FVector& Feet, double YawDegrees, const FLinearColor& Color, bool bOnlyCollision)
	{
		const FRotator Turn(0.0, YawDegrees, 0.0);
		auto* Seat = AddPart(Owner, ELFShape::Box, Feet + FVector(0.0, 0.0, 22.0), FVector(38.0, 38.0, 44.0), Turn, Color, true);
		auto* Back = AddPart(Owner, ELFShape::Box, Feet + Turn.RotateVector(FVector(-16.5, 0.0, 0.0)) + FVector(0.0, 0.0, 64.0), FVector(5.0, 38.0, 40.0), Turn, Color, true);
		if (bOnlyCollision)
		{
			for (auto* Panel : {Seat, Back})
			{
				Panel->SetHiddenInGame(true);
				Panel->SetCastShadow(false);
			}
		}
	}

	// ---- Small sums -----------------------------------------------------------------------

	int32 ReadableId(ELFReadable What)
	{
		return static_cast<int32>(What);
	}

	int32 PersonIndex(ELFTownsperson Who)
	{
		return static_cast<int32>(Who);
	}

	/** The yaw that looks from one spot toward another. */
	double FacingYaw(const FVector& From, const FVector& To)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(To.Y - From.Y, To.X - From.X));
	}

	/** Breaks a line into short rows so it fits on something narrow. */
	FString WrapText(const FString& Text, int32 MaxChars)
	{
		TArray<FString> Words;
		Text.ParseIntoArray(Words, TEXT(" "), true);

		FString Out;
		int32 RowLength = 0;
		for (const FString& Word : Words)
		{
			if (RowLength > 0 && RowLength + 1 + Word.Len() > MaxChars)
			{
				Out += TEXT("\n");
				RowLength = 0;
			}
			else if (RowLength > 0)
			{
				Out += TEXT(" ");
				++RowLength;
			}
			Out += Word;
			RowLength += Word.Len();
		}
		return Out;
	}

	/** Half the size of the ground a deck shape covers, measured along the world's X and Y. */
	void FootprintHalf(const FLFShape& Shape, double& OutHalfX, double& OutHalfY)
	{
		if (Shape.bSphere)
		{
			OutHalfX = Shape.Radius;
			OutHalfY = Shape.Radius;
			return;
		}
		const double Turn = FMath::DegreesToRadians(Shape.YawDegrees);
		const double CosTurn = FMath::Abs(FMath::Cos(Turn));
		const double SinTurn = FMath::Abs(FMath::Sin(Turn));
		OutHalfX = CosTurn * Shape.HalfSize.X + SinTurn * Shape.HalfSize.Y;
		OutHalfY = SinTurn * Shape.HalfSize.X + CosTurn * Shape.HalfSize.Y;
	}

	FLinearColor ColorForProp(ELFProp Prop)
	{
		switch (Prop)
		{
		case ELFProp::Deck:        return DeckPlankColor;
		case ELFProp::Cover:       return FLinearColor(0.40f, 0.29f, 0.18f);
		case ELFProp::Wheelhouse:  return FLinearColor(0.78f, 0.76f, 0.70f);
		// Dull old brass: it hangs beside the lamp and must not be taken for it.
		case ELFProp::Bell:        return FLinearColor(0.20f, 0.15f, 0.08f);
		case ELFProp::Winch:       return IronColor;
		case ELFProp::AnchorChain: return FLinearColor(0.30f, 0.31f, 0.33f);
		case ELFProp::Lamp:        return LampLitColor;
		default:                   return DeckWallColor;
		}
	}

	/** The colour of the thing going round in each man's machine. */
	FLinearColor ColorForMachineItem(int32 ManIndex)
	{
		switch (ManIndex)
		{
		case 0:  return FLinearColor(0.45f, 0.10f, 0.08f);
		case 1:  return FLinearColor(0.25f, 0.35f, 0.50f);
		case 2:  return FLinearColor(0.55f, 0.38f, 0.15f);
		default: return FLinearColor(0.50f, 0.55f, 0.50f);
		}
	}

	ELFLook PickLook(bool bInsideLaundromat, const FLFNightRecord& Record)
	{
		if (bInsideLaundromat)
		{
			return ELFLook::Laundromat;
		}
		const bool bBeforeTheFight = Record.Phase == ELFPhase::Arrive || Record.Phase == ELFPhase::AskAround;
		return bBeforeTheFight ? ELFLook::Dusk : ELFLook::Night;
	}

	// ---- Finding a way across the deck ------------------------------------------------------

	/** The ground one thing on the deck takes up. */
	struct FLFTownBlock
	{
		double X0 = 0.0;
		double X1 = 0.0;
		double Y0 = 0.0;
		double Y1 = 0.0;
	};

	bool ClearAlongX(const TArray<FLFTownBlock>& Blocks, double Y, double XFrom, double XTo, double Clear)
	{
		const double Low = FMath::Min(XFrom, XTo);
		const double High = FMath::Max(XFrom, XTo);
		for (const FLFTownBlock& Block : Blocks)
		{
			if (Y > Block.Y0 - Clear && Y < Block.Y1 + Clear && High > Block.X0 - Clear && Low < Block.X1 + Clear)
			{
				return false;
			}
		}
		return true;
	}

	bool ClearAlongY(const TArray<FLFTownBlock>& Blocks, double X, double YFrom, double YTo, double Clear)
	{
		const double Low = FMath::Min(YFrom, YTo);
		const double High = FMath::Max(YFrom, YTo);
		for (const FLFTownBlock& Block : Blocks)
		{
			if (X > Block.X0 - Clear && X < Block.X1 + Clear && High > Block.Y0 - Clear && Low < Block.Y1 + Clear)
			{
				return false;
			}
		}
		return true;
	}

	/**
	 * Feet positions from where the gangway lets onto the deck to a spot in front of the
	 * saloon doorway: sideways to a clear lane, north along it, sideways again to the door.
	 * The lanes are tried from the doorway's own line outward and the first clear one wins.
	 * Returns false (and one straight leg) if nothing is clear.
	 */
	bool RouteAcrossDeck(const TArray<FLFShape>& Shapes, int32 WallIndex, const FBox2D& Floor, const FVector& Entry, double WallSouthX, double DoorY, TArray<FVector>& Out)
	{
		TArray<FLFTownBlock> Blocks;
		for (int32 Index = 0; Index < Shapes.Num(); ++Index)
		{
			const FLFShape& Shape = Shapes[Index];
			if (Index == WallIndex || Shape.Prop == ELFProp::Deck)
			{
				continue;
			}
			const double HalfZ = Shape.bSphere ? Shape.Radius : Shape.HalfSize.Z;
			const bool bOverhead = Shape.Center.Z - HalfZ > LFDeck::FloorZ + 200.0;
			const bool bUnderfoot = Shape.Center.Z + HalfZ < LFDeck::FloorZ + 10.0;
			if (bOverhead || bUnderfoot)
			{
				continue;
			}
			double HalfX = 0.0;
			double HalfY = 0.0;
			FootprintHalf(Shape, HalfX, HalfY);
			FLFTownBlock Block;
			Block.X0 = Shape.Center.X - HalfX;
			Block.X1 = Shape.Center.X + HalfX;
			Block.Y0 = Shape.Center.Y - HalfY;
			Block.Y1 = Shape.Center.Y + HalfY;
			Blocks.Add(Block);
		}

		TArray<double> Lanes;
		Lanes.Add(DoorY);
		Lanes.AddUnique(Entry.Y);
		const double FurthestLane = FMath::Max(Floor.Max.Y - DoorY, DoorY - Floor.Min.Y);
		for (double Offset = 10.0; Offset <= FurthestLane; Offset += 10.0)
		{
			for (const double Side : { 1.0, -1.0 })
			{
				const double LaneY = DoorY + Side * Offset;
				if (LaneY > Floor.Min.Y + 60.0 && LaneY < Floor.Max.Y - 60.0)
				{
					Lanes.Add(LaneY);
				}
			}
		}

		for (const double Clear : { 80.0, 60.0, 45.0 })
		{
			for (const double StandOff : { 120.0, 90.0, 160.0, 220.0, 70.0 })
			{
				const double ApproachX = WallSouthX - StandOff;
				if (!ClearAlongX(Blocks, DoorY, ApproachX, WallSouthX, Clear))
				{
					continue;
				}
				for (const double LaneY : Lanes)
				{
					if (ClearAlongY(Blocks, Entry.X, Entry.Y, LaneY, Clear)
						&& ClearAlongX(Blocks, LaneY, Entry.X, ApproachX, Clear)
						&& ClearAlongY(Blocks, ApproachX, LaneY, DoorY, Clear))
					{
						Out.Add(FVector(Entry.X, LaneY, Entry.Z));
						Out.Add(FVector(ApproachX, LaneY, Entry.Z));
						Out.Add(FVector(ApproachX, DoorY, Entry.Z));
						return true;
					}
				}
			}
		}

		Out.Add(FVector(WallSouthX - 120.0, DoorY, Entry.Z));
		return false;
	}
}

// =========================================================================================

ALFTown::ALFTown()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ALFTown::Build()
{
	if (bBuilt)
	{
		return;
	}

	// The player controller keeps a pointer into this list, so it must never grow after Build.
	Points.Reset();
	Points.Reserve(48);

	BuildSky();
	Ferry.Build(this);
	if (Ferry.IsBuilt()) FerryAudio.Build(this);
	BuildGround();
	BuildStreet();
	BuildFerry();
	BuildLaundromat();
	BuildPeople();
	bBuilt = true;

	// Start as the night starts, in case nobody calls Refresh before the first frame.
	SetFightStaging(false);
	Refresh(FLFNightRecord());
}

void ALFTown::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bInLaundromat)
	{
		const ALFGameMode* Mode = GetWorld()->GetAuthGameMode<ALFGameMode>();
		const ALFFightDirector* Fight = Mode && bFightStaging ? Mode->GetFightDirector() : nullptr;
		const bool bStill = Fight && Fight->IsFightOn() && Fight->GetSim().Player().bStill;
		Ferry.Tick(DeltaSeconds, bStill);
		FerryAudio.Tick(DeltaSeconds, Mode ? Mode->GetLFPlayer() : nullptr, bStill);
		if (Mode && Mode->GetLFPlayer() && !bFightStaging && Ferry.IsBuilt())
		{
			const FVector Player = Mode->GetLFPlayer()->GetFeetLocation() + FVector::UpVector * LFDeck::PlayerEye;
			const int32 Bray = LFTownPrivate::PersonIndex(ELFTownsperson::Bray);
			const int32 Nat = LFTownPrivate::PersonIndex(ELFTownsperson::Nat);
			const int32 Ines = LFTownPrivate::PersonIndex(ELFTownsperson::Ines);
			ALFPlayerController* Controller = Mode->GetLFController();
			const FString* Speaker = Controller && Controller->IsSpeechOpen() ? &Controller->Hud().Speaker : nullptr;
			auto Due = [&](int32 Index, float& Elapsed)
			{
				Elapsed += DeltaSeconds;
				return Elapsed >= LFTuning::DistantPoseInterval ||
					FVector::DistSquared2D(Player, PersonFeet[Index]) < FMath::Square(LFTuning::CounterPoseReach);
			};
			if (Due(Bray, BarTime))
			{
				auto Perform = [&](FLFFigure& Figure, const TCHAR* Who)
				{
					if (Figure.Performance)
					{
						Figure.Performance->AtBar(BarTime, Player, Mode->GetRecord(), Speaker && *Speaker == Who, Ferry.GetCloth());
					}
				};
				Perform(TownFigures[Bray], LFStory::TownspersonName(ELFTownsperson::Bray));
				Perform(TownFigures[Nat], LFStory::TownspersonName(ELFTownsperson::Nat));
				Perform(ManFigures[LFIndex(ELFMan::Teague)], LFStory::ManName(ELFMan::Teague));
				BarTime = 0;
			}
			if (Due(Ines, OfficeTime))
			{
				const bool bClerk = Speaker && *Speaker == LFStory::TownspersonName(ELFTownsperson::Ines);
				const bool bWick = Speaker && *Speaker == LFStory::ManName(ELFMan::Marrow);
				Telegraph.Tick(OfficeTime, Player, bClerk, Mode->GetRecord());
				auto Perform = [&](FLFFigure& Figure, bool bSpeaking)
				{
					if (Figure.Performance)
					{
						Figure.Performance->AtOffice(OfficeTime, Player, Mode->GetRecord(), bSpeaking, Telegraph.Motion());
					}
				};
				Perform(TownFigures[Ines], bClerk);
				Perform(ManFigures[LFIndex(ELFMan::Marrow)], bWick);
				OfficeTime = 0;
			}
			const int32 Mother = LFTownPrivate::PersonIndex(ELFTownsperson::Hester);
			if (Due(Mother, PikeTime))
			{
				const bool bHester = Speaker && *Speaker == LFStory::TownspersonName(ELFTownsperson::Hester);
				const bool bOdell = Speaker && *Speaker == LFStory::ManName(ELFMan::Pike);
				const FLFNightRecord& Night = Mode->GetRecord();
				const FVector View = Controller ? Controller->GetControlRotation().Vector() : FVector::ZeroVector;
				PikeHouse.Tick(PikeTime, Player, View, bHester || bOdell, Night);
				if (FLFFamilyPose* MotherPose = TownFigures[Mother].Performance.Get())
					MotherPose->AtWindow(PikeTime, Player, Night, bHester, PikeHouse.Motion());
				if (FLFFamilyPose* SonPose = ManFigures[LFIndex(ELFMan::Pike)].Performance.Get())
					SonPose->AtWindow(PikeTime, Player, Night, bOdell, PikeHouse.Motion());
				PikeTime = 0;
			}
			const int32 Keeper = LFTownPrivate::PersonIndex(ELFTownsperson::Tobiah);
			if (Due(Keeper, WellTime))
			{
				const bool bOldMan = Speaker && *Speaker == LFStory::TownspersonName(ELFTownsperson::Tobiah);
				const bool bJubal = Speaker && *Speaker == LFStory::ManName(ELFMan::Reese);
				FLFFamilyPose* Tobiah = TownFigures[Keeper].Performance.Get();
				FLFFamilyPose* Jubal = ManFigures[LFIndex(ELFMan::Reese)].Performance.Get();
				const FLFNightRecord& Night = Mode->GetRecord();
				Waterworks.Tick(WellTime, Player, bJubal, Tobiah != nullptr, Jubal != nullptr, Night);
				const FLFWellMotion* Draw = Waterworks.IsBuilt() ? &Waterworks.Motion() : nullptr;
				if (Tobiah) Tobiah->AtWell(WellTime, Player, Night, bOldMan, Draw);
				if (Jubal) Jubal->AtWell(WellTime, Player, Night, bJubal, Draw);
				WellTime = 0;
			}
		}
		return;
	}

	const FRotator Turn(0.0, LFTownPrivate::DrumDegreesPerSecond * DeltaSeconds, 0.0);
	for (int32 Index = 0; Index < DrumPivots.Num(); ++Index)
	{
		const bool bTurns = !LFIsManIndex(Index) || bDrumTurns[Index];
		if (DrumPivots[Index] && bTurns)
		{
			DrumPivots[Index]->AddLocalRotation(Turn);
		}
	}
}

// =========================================================================================
// The sky and the three looks
// =========================================================================================

void ALFTown::BuildSky()
{
	Sun = NewObject<UDirectionalLightComponent>(this);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetupAttachment(RootComponent);
	Sun->RegisterComponent();
	AddInstanceComponent(Sun);
	Sun->SetAtmosphereSunLight(true);

	Atmosphere = NewObject<USkyAtmosphereComponent>(this);
	Atmosphere->SetupAttachment(RootComponent);
	Atmosphere->RegisterComponent();
	AddInstanceComponent(Atmosphere);

	// The ambient is a flat grey cube rather than a capture of the sky, so it does not go
	// black when the sun does and each look can set it outright.
	UTextureCube* GreyCube = LoadObject<UTextureCube>(nullptr, TEXT("/Engine/EngineResources/GrayLightTextureCube.GrayLightTextureCube"));
	SkyLight = NewObject<USkyLightComponent>(this);
	SkyLight->SetMobility(EComponentMobility::Movable);
	if (GreyCube)
	{
		SkyLight->SourceType = SLS_SpecifiedCubemap;
		SkyLight->Cubemap = GreyCube;
		SkyLight->bLowerHemisphereIsBlack = false;
	}
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->RegisterComponent();
	AddInstanceComponent(SkyLight);
	if (!GreyCube)
	{
		UE_LOG(LogLowFerry, Warning, TEXT("The grey sky cube did not load: the ambient light follows the sky instead and the night will be darker than intended."));
		SkyLight->SetRealTimeCapture(true);
	}

	Fog = NewObject<UExponentialHeightFogComponent>(this);
	Fog->SetupAttachment(RootComponent);
	Fog->RegisterComponent();
	AddInstanceComponent(Fog);
}

void ALFTown::ApplyLook(ELFLook Look, bool bLampLit)
{
	using namespace LFTownPrivate;

	if (bLookApplied && Look == CurrentLook && bLampLit == bLampLitApplied)
	{
		return;
	}
	CurrentLook = Look;
	bLampLitApplied = bLampLit;
	bLookApplied = true;
	Ferry.SetSky(Look == ELFLook::Night, Look == ELFLook::Laundromat);

	if (Sun && SkyLight && Fog)
	{
		switch (Look)
		{
		case ELFLook::Dusk:
			Sun->SetVisibility(true);
			Sun->SetWorldRotation(Ferry.IsBuilt() ? FRotator(-11, 45, 0) : DuskSunRotation);
			Sun->SetIntensity(Ferry.IsBuilt() ? 4.25f : DuskSunIntensity);
			Sun->SetLightColor(DuskSunColor);
			SkyLight->SetIntensity(Ferry.IsBuilt() ? 0.415f : DuskSkyIntensity);
			SkyLight->SetLightColor(DuskSkyColor);
			Fog->SetFogDensity(Ferry.IsBuilt() ? 0.026f : DuskFogDensity);
			Fog->SetFogInscatteringColor(DuskFogColor);
			break;

		case ELFLook::Night:
			Sun->SetVisibility(true);
			Sun->SetWorldRotation(Ferry.IsBuilt() ? FRotator(-27, 47, 0) : NightMoonRotation);
			Sun->SetIntensity(Ferry.IsBuilt() ? 0.92f : NightMoonIntensity);
			Sun->SetLightColor(NightMoonColor);
			SkyLight->SetIntensity(Ferry.IsBuilt() ? 0.295f : NightSkyIntensity);
			SkyLight->SetLightColor(NightSkyColor);
			Fog->SetFogDensity(Ferry.IsBuilt() ? 0.031f : NightFogDensity);
			Fog->SetFogInscatteringColor(Ferry.IsBuilt() ? FLinearColor(0.059f, 0.078f, 0.121f) : NightFogColor);
			break;

		case ELFLook::Laundromat:
			Sun->SetVisibility(false);
			SkyLight->SetIntensity(LaundromatSkyIntensity);
			SkyLight->SetLightColor(LaundromatSkyColor);
			Fog->SetFogDensity(0.0f);
			break;
		}
	}

	if (DeckLampLight)
	{
		DeckLampLight->SetVisibility(bLampLit);
	}
	if (DeckLampGlow)
	{
		DeckLampGlow->SetVisibility(bLampLit);
	}
	if (DeckLampGlass)
	{
		// Lit, the glass shines by itself: its own light sits inside it and cannot light its shell.
		if (bLampLit)
		{
			LFShapeKit::SetGlow(DeckLampGlass, LampLitColor * DeckLampGlassGlow);
		}
		else
		{
			LFShapeKit::SetColor(DeckLampGlass, LampOutColor);
		}
	}
}

// =========================================================================================
// The ground and the street
// =========================================================================================

void ALFTown::BuildGround()
{
	using namespace LFTownPrivate;

	// The dry lakebed: one slab with its top at Z = 0. It stops short of the laundromat,
	// which has a floor of its own.
	UStaticMeshComponent* Ground = AddPart(this, ELFShape::Box, FVector(0.0, 0.0, -50.0), FVector(80000.0, 40000.0, 100.0), FRotator::ZeroRotator, LakebedColor, true, false);

	if (Ferry.IsBuilt())
	{
		Ground->SetHiddenInGame(true);
		return;
	}

	// The street: packed earth from the landing to the foot of the gangway. It is only
	// drawn; the slab under it is what is walked on.
	const double North = FMath::Max(LFDeck::GangwayBottom().X, StreetSouthX + 1000.0);
	AddPart(this, ELFShape::Box, FVector(0.5 * (StreetSouthX + North), 0.0, 0.5), FVector(North - StreetSouthX, StreetWidth, 3.0), FRotator::ZeroRotator, StreetColor, false, false);
}

// Dressings never change movement, shoulder camera stops or projectile traces.
UStaticMeshComponent* ALFTown::Proxy(UStaticMeshComponent* Part) const
{
	if (Ferry.IsBuilt() && Part)
	{
		Part->SetHiddenInGame(true);
		Part->SetCastShadow(false);
	}
	return Part;
}

void ALFTown::BuildStreet()
{
	using namespace LFTownPrivate;

	BuildLanding();
	BuildHouses();
	BuildWell();
	BuildTelegraphOffice();

	// Freight left at the foot of the gangway, well off the street.
	Proxy(Solid(this, FVector(2250.0, 400.0, 40.0), FVector(80.0, 80.0, 80.0), WoodBrown, 12.0));
	Proxy(Solid(this, FVector(2335.0, 430.0, 30.0), FVector(60.0, 60.0, 60.0), WoodPale, -20.0));
	Proxy(Solid(this, FVector(2270.0, 395.0, 105.0), FVector(50.0, 50.0, 50.0), WoodPale, 30.0));
	Proxy(AddPart(this, ELFShape::Cylinder, FVector(2210.0, -380.0, 45.0), FVector(60.0, 60.0, 90.0), FRotator::ZeroRotator, WoodDark, true));
	Proxy(AddPart(this, ELFShape::Cylinder, FVector(2290.0, -410.0, 45.0), FVector(60.0, 60.0, 90.0), FRotator::ZeroRotator, WoodBrown, true));
}

void ALFTown::BuildLanding()
{
	using namespace LFTownPrivate;

	bool bDressed = false;

	// --- The ticket hut: the last door. Chained until the fight is over. ---------------------
	{
		FLFTownRoom Hut = MakeRoom(-4550.0, -4250.0, 450.0, 750.0, WoodGrey);
		Hut.Height = 280.0;
		Hut.Thick = 20.0;
		const double DoorX = -4400.0;
		const double DoorWidth = 110.0;
		const double DoorHeight = 220.0;

		HutHinge = AddPivot(this, FVector(DoorX + 0.5 * DoorWidth, Hut.Y0 + 6.0, 0.0), FRotator(0.0, HutShutYaw, 0.0));
		if (Ferry.IsBuilt()) Street.Build(this, HutHinge, FVector(LaundromatX, LaundromatY, 0));
		bDressed = Street.IsBuilt();

		// The door faces the street; a ticket window faces the lakebed.
		AddRoom(this, Hut,
			{ MakeGap(600.0, 80.0, 100.0, 180.0) },
			{},
			{ MakeGap(DoorX, DoorWidth, 0.0, DoorHeight) },
			{}, bDressed);
		// Nobody goes inside, so it can have a roof.
		auto* Roof = Solid(this, FVector(-4400.0, 600.0, Hut.Height + 6.0), FVector(330.0, 330.0, 12.0), WoodDark);

		auto* Leaf = AddLeaf(this, HutHinge, DoorWidth, DoorHeight, 6.0, WoodBrown);
		if (bDressed)
		{
			Proxy(Roof);
			Proxy(Leaf);
		}

		if (!bDressed)
		{
			HutChain.Add(Deco(this, ELFShape::Box, FVector(DoorX, Hut.Y0 - 4.0, 118.0), FVector(DoorWidth + 34.0, 5.0, 6.0), IronColor));
			HutChain.Add(Deco(this, ELFShape::Box, FVector(DoorX + 8.0, Hut.Y0 - 4.5, 96.0), FVector(DoorWidth + 34.0, 5.0, 6.0), IronColor));
			HutChain.Add(Deco(this, ELFShape::Box, FVector(DoorX, Hut.Y0 - 7.0, 107.0), FVector(12.0, 7.0, 15.0), IronColor));

			WorldLabel(this, TEXT("TICKETS"), FVector(DoorX, Hut.Y0 - 1.5, 250.0), -90.0, 26.0f, LetterPaint);
		}

		HutLight = GlowLight(this, FVector(DoorX, Hut.Y0 + 75.0, 150.0), bDressed ? LFTuning::BoothKey : HutLightIntensity, HutLightRadius, HutLightColor);

		AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::TicketHutDoor),
			FVector(DoorX, Hut.Y0, 120.0), FVector(DoorX, Hut.Y0 - 150.0, 0.0), TEXT("Try the ticket hut door"));
	}

	if (bDressed)
	{
		// The old waterline. Three short runs approximate the taper of the
		// beached skiff, leaving the gap beside the supper house walkable.
		const FVector Skiff(-4240,-704,0);
		const FVector Along = FRotator(0,74,0).Vector();
		for (const FVector& Run : {FVector(-149,119,105), FVector(-5,169,145), FVector(143,127,79)})
		{
			Proxy(Solid(this, Skiff + Along*Run.X + FVector(0,0,34), FVector(Run.Y,Run.Z,68), WoodDark, 74));
		}
		IgnoreCamera(Proxy(AddPart(this, ELFShape::Cylinder, FVector(-4134,-391,77),
			FVector(30,30,154), FRotator::ZeroRotator, WoodBrown, true)));
	}

	// --- The population sign: faces south, so it is read walking in. ---------------------------
	{
		const double SignX = -3600.0;
		const double SignY = 430.0;
		auto* Board = Solid(this, FVector(SignX, SignY, 250.0), FVector(10.0, 360.0, 170.0), WoodDark);
		if (bDressed) Proxy(Board);
		else SignText = WorldLabel(this, TEXT("LOW FERRY"), FVector(SignX - 6.5, SignY, 250.0), 180.0, 60.0f, SignPaint);

		for (const double Side : { -1.0, 1.0 })
		{
			const double PostY = SignY + Side * 170.0;
			auto* Post = Solid(this, FVector(SignX + 12.0, PostY, 172.0), FVector(14.0, 14.0, 344.0), WoodBrown);
			IgnoreCamera(Post);
			if (bDressed) Proxy(Post);

			// A lantern on an arm from each post, so the board can be read at night.
			if (!bDressed)
			{
				Deco(this, ELFShape::Box, FVector(SignX - 55.0, PostY, 341.0), FVector(130.0, 5.0, 5.0), IronColor);
				AddPart(this, ELFShape::Sphere, FVector(SignX - 118.0, PostY, 328.0), FVector(16.0, 16.0, 20.0), FRotator::ZeroRotator, LampLitColor, false, false);
			}

			GlowLight(this, FVector(SignX - 122.0, PostY, 310.0), SignLanternIntensity, SignLanternRadius, WarmLightColor);
		}

		AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::PopulationSign),
			FVector(SignX - 10.0, SignY, 140.0), FVector(SignX - 160.0, SignY - 60.0, 0.0), TEXT("Read the sign"));
	}
}

void ALFTown::BuildHouses()
{
	using namespace LFTownPrivate;

	const bool bStreet = Street.IsBuilt();
	auto StreetBlock = [&](UStaticMeshComponent* Part) { if (bStreet) Proxy(Part); };

	// --- The empty house: supper laid, nobody home. Its window and its shut door face the street. ---
	{
		const FLFTownRoom House = MakeRoom(-3950.0, -3250.0, -1000.0, -450.0, WoodPale);
		const double DoorX = -3400.0;
		const double WindowX = -3720.0;
		const double InsideY = House.Y1 - House.Thick;

		AddRoom(this, House,
			{ MakeGap(-700.0, 140.0, 95.0, 205.0) },
			{},
			{},
			{ DoorGap(DoorX), MakeGap(WindowX, 180.0, 85.0, 215.0) }, bStreet);
		StreetBlock(Solid(this, FVector(DoorX, House.Y1 - 0.5 * House.Thick, 115.0), FVector(140.0, 8.0, 230.0), WoodDark));

		// The table, set back from the window so someone can stand between them.
		const FVector Table(WindowX, -650.0, 0.0);
		StreetBlock(Solid(this, Table + FVector(0.0, 0.0, 72.0), FVector(150.0, 90.0, 6.0), WoodBrown));
		StreetBlock(Solid(this, Table + FVector(0.0, 0.0, 34.5), FVector(22.0, 22.0, 69.0), WoodBrown));
		if (!bStreet)
		{
			Deco(this, ELFShape::Cylinder, Table + FVector(-48.0, 14.0, 76.0), FVector(24.0, 24.0, 2.0), PaperColor);
			Deco(this, ELFShape::Cylinder, Table + FVector(48.0, 14.0, 76.0), FVector(24.0, 24.0, 2.0), PaperColor);
			Deco(this, ELFShape::Cylinder, Table + FVector(0.0, -22.0, 76.0), FVector(24.0, 24.0, 2.0), PaperColor);
			Deco(this, ELFShape::Cylinder, Table + FVector(-26.0, -8.0, 79.5), FVector(7.0, 7.0, 9.0), TinColor);
			Deco(this, ELFShape::Cylinder, Table + FVector(26.0, -8.0, 79.5), FVector(7.0, 7.0, 9.0), TinColor);
			// The dish under a cloth.
			Deco(this, ELFShape::Box, Table + FVector(0.0, 12.0, 81.0), FVector(30.0, 22.0, 12.0), ClothColor);
		}

		AddChair(this, Table + FVector(-108.0, 0.0, 0.0), 0.0, WoodBrown, bStreet);
		AddChair(this, Table + FVector(0.0, -78.0, 0.0), 90.0, WoodBrown, bStreet);
		// One chair pulled out.
		AddChair(this, Table + FVector(128.0, 26.0, 0.0), 205.0, WoodBrown, bStreet);

		// What lights the window.
		if (bStreet)
		{
			GlowLight(this, Table + FVector(0,0,185), LFTuning::SupperLamp, LFTuning::SupperReach, WarmLightColor);
			StreetBlock(Solid(this, FVector(-3600,-725,316), FVector(650,500,14), WoodDark));
			for (double X : {-3933., -3546., -3267.})
			{
				IgnoreCamera(Proxy(Solid(this, FVector(X,-352,123), FVector(15,15,246), WoodBrown)));
			}
		}
		else
		{
			GlowLight(this, Table + FVector(0.0, 0.0, 235.0), HouseLightIntensity, HouseLightRadius, WarmLightColor);
		}

		// Whoever the other line brings home stands between the table and the window, looking down the street.
		StrangerFeet = FVector(WindowX, InsideY - 45.0, 0.0);

		AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::LaidTable),
			FVector(WindowX, House.Y1, 150.0), FVector(WindowX, House.Y1 + 150.0, 0.0), TEXT("Look in the window"));
	}

	// --- Hester Pike's house: the lamp in the front window, the photograph on the shelf beside it. ---
	if (Ferry.IsBuilt()) PikeHouse.Build(this);
	if (PikeHouse.IsBuilt())
	{
		const FLFTownRoom House = MakeRoom(-950, -250, -1050, -450, WoodGrey);
		AddRoom(this, House, {}, {}, {}, { MakeGap(-745,310,84,222), MakeGap(-460,160,0,230) }, true);
		auto Block = [&](FVector At, FVector Extent)
		{
			Proxy(Solid(this, FLFPikeHouse::Centre + At, Extent, WoodBrown));
		};
		Block({0,0,312},{650,550,13});
		Block({-207,246,46},{162,56,92});  // worktop
		Block({-76,158,23},{46,49,46});
		Block({-76,137,64},{46,7,55});
		Block({-214,-199,26},{184,110,52});
		Block({-6,-226,90},{173,86,180});
		Block({222,-193,43},{79,79,86});
		Block({285,-8,40},{66,156,80});
		Block({227,193,111},{7,157,222});
		Block({282,338,18},{39,39,36});
		for (double X : {-334.,35.,331.}) Block({X,407,124},{16,16,248});
		const int32 Mother = PersonIndex(ELFTownsperson::Hester);
		PersonFeet[Mother] = FLFPikeHouse::Hester;
		PersonStand[Mother] = FLFPikeHouse::Hester + FVector(0,158,-1);
		PersonBeside[Mother] = FLFPikeHouse::Odell - FLFPikeHouse::Hester;
		AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::PikePhotograph), FLFPikeHouse::Print,
			FVector(-537,-652,0), TEXT("Look at the photograph"));
		AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::PikeLamp), FLFPikeHouse::Lamp+FVector(0,0,28),
			FVector(-862,-349,0), TEXT("Look at the lamp"));
	}
	else
	{
		const FLFTownRoom House = MakeRoom(-950.0, -250.0, -1050.0, -450.0, WoodGrey);
		const double DoorX = -520.0;
		const double WindowX = -800.0;
		const double InsideY = House.Y1 - House.Thick;
		const double SillZ = 95.0;

		AddRoom(this, House, {}, {}, {}, { DoorGap(DoorX), WindowGap(WindowX) });

		// The lamp on the sill, a small light over it so its glass looks lit, and a light for the room.
		const FVector LampAt(WindowX, House.Y1 - 0.5 * House.Thick, SillZ + 11.0);
		LFShapeKit::SetGlow(AddPart(this, ELFShape::Sphere, LampAt, FVector(22.0, 22.0, 22.0), FRotator::ZeroRotator, LampLitColor, false, false), LampLitColor * WindowLampGlassGlow);
		Deco(this, ELFShape::Cylinder, LampAt + FVector(0.0, 0.0, -9.0), FVector(14.0, 14.0, 4.0), TinColor);
		GlowLight(this, LampAt + FVector(0.0, 0.0, 26.0), WindowLampGlowIntensity, 70.0f, WarmLightColor);
		GlowLight(this, FVector(WindowX, InsideY - 45.0, 150.0), WindowLampIntensity, WindowLampRadius, WarmLightColor);

		// The shelf by the window, and the photograph on it.
		const double ShelfX = -893.0;
		Deco(this, ELFShape::Box, FVector(ShelfX, InsideY - 8.0, 134.0), FVector(52.0, 16.0, 3.0), WoodBrown);
		Deco(this, ELFShape::Box, FVector(ShelfX, InsideY - 3.0, 150.0), FVector(30.0, 3.0, 26.0), TinColor);
		Deco(this, ELFShape::Box, FVector(ShelfX, InsideY - 4.8, 150.0), FVector(24.0, 1.0, 20.0), SepiaColor);

		// A bed and a table.
		Solid(this, FVector(-800.0, -978.0, 25.0), FVector(190.0, 90.0, 50.0), WoodBrown);
		Deco(this, ELFShape::Box, FVector(-870.0, -978.0, 55.0), FVector(40.0, 70.0, 10.0), ClothColor);
		Solid(this, FVector(-380.0, -930.0, 37.5), FVector(110.0, 70.0, 75.0), WoodBrown);

		const int32 Hester = PersonIndex(ELFTownsperson::Hester);
		PersonFeet[Hester] = FVector(-560.0, -800.0, 0.0);
		PersonStand[Hester] = FVector(-560.0, -650.0, 0.0);
		PersonBeside[Hester] = FVector(-130.0, 0.0, 0.0);

		AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::PikePhotograph),
			FVector(ShelfX, InsideY - 3.0, 150.0), FVector(-870.0, -630.0, 0.0), TEXT("Look at the photograph"));
		// The lamp is set where it can be seen from the road, so that is where it is looked at from.
		AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::PikeLamp),
			FVector(WindowX, House.Y1, 110.0), FVector(WindowX, House.Y1 + 150.0, 0.0), TEXT("Look at the lamp"));
	}

	// --- The three walk-in shops. The original door and window gaps are unchanged. ----------------
	{
		const FLFTownRoom Opposite = MakeRoom(-2350.0, -1750.0, -1000.0, -450.0, WoodBrown);
		AddRoom(this, Opposite, {}, {}, {}, { DoorGap(-2050.0), WindowGap(-2230.0) }, bStreet);

		const FLFTownRoom Store = MakeRoom(450.0, 1150.0, 450.0, 1000.0, WoodPale);
		AddRoom(this, Store, {}, {}, { DoorGap(800.0), WindowGap(600.0) }, {}, bStreet);
		StreetBlock(Solid(this, FVector(1000.0, 820.0, 50.0), FVector(200.0, 60.0, 100.0), WoodDark));

		const FLFTownRoom Shed = MakeRoom(950.0, 1600.0, -1050.0, -450.0, WoodGrey);
		AddRoom(this, Shed, {}, {}, {}, { DoorGap(1275.0), WindowGap(1090.0) }, bStreet);

		if (bStreet)
		{
			auto Stop = [&](FVector At, FVector Size) { Proxy(Solid(this, At, Size, WoodBrown)); };
			auto Porch = [&](FVector Centre, double Width, double Depth)
			{
				Stop(Centre + FVector(0,0,318), FVector(Width-50, Depth-50, 16));
				const double Front = Centre.Y > 0 ? 344. : -344.;
				for (double Side : {-1., 1.})
				{
					const FVector Post(Centre.X + Side * (Width/2 - 39), Front, 125);
					IgnoreCamera(Proxy(Solid(this, Post, FVector(15,16,250), WoodBrown)));
				}
				LFShapeKit::GuardCamera(this, FVector(Centre.X,Front,250), FVector(Width/2,38,12));
			};
			Porch(FVector(-2050,-725,0),600,550);
			Stop({-2050,-920,44}, {413,78,88});
			Stop({-1870,-406,54}, {148,67,108});
			Stop({-1816,-725,58}, {52,339,116});
			Stop({-2284,-649,94}, {51,165,188});
			Porch(FVector(800,725,0),700,550);
			Stop({800,948,117}, {437,49,234});
			Stop({521,742,35}, {45,393,70});
			Stop({1075,652,35}, {48,256,70});
			Stop({948,391,36}, {103,99,72});
			Stop({1360,488,29}, {224,60,58});
			Stop({1360,523,91}, {314,12,17});
			for (double X : {1223.,1497.}) IgnoreCamera(Proxy(Solid(this, FVector(X,523,56), FVector(14,14,119), WoodBrown)));
			Porch(FVector(1275,-750,0),650,600);
			Stop({1275,-997,117}, {494,48,234});
			Stop({1031,-746,46}, {65,272,92});
			Stop({1544,-750,63}, {37,251,126});
		}
	}
}

void ALFTown::BuildWell()
{
	using namespace LFTownPrivate;

	const FVector Well = FLFWellSet::Centre;
	if (Ferry.IsBuilt()) Waterworks.Build(this);
	const bool bDressed = Waterworks.IsBuilt();
	const FVector FirstBucket = Well + FVector(-150.0, -60.0, 0.0);
	const int32 Tobiah = PersonIndex(ELFTownsperson::Tobiah);

	if (bDressed)
	{
		// Keep the original stone and bucket stops. Only the two runs of fence occupy new ground.
		Proxy(AddPart(this, ELFShape::Cylinder, Well + FVector(0,0,35), FVector(220,220,70), FRotator::ZeroRotator, StoneColor, true));
		for (int32 Side : {-1,1})
		{
			IgnoreCamera(Proxy(Solid(this, Well + FVector(122 * Side,0,114), FVector(16,19,228), WoodBrown)));
		}
		for (int32 I = 0; I < 3; ++I)
		{
			Proxy(AddPart(this, ELFShape::Cylinder, FirstBucket + FVector(-44*I,4*I,17), FVector(30,30,34), FRotator::ZeroRotator, BucketWetColor, true));
		}
		for (double X : {-272.5, 227.5})
		{
			Proxy(Solid(this, Well + FVector(X,289,56), FVector(345,20,112), WoodBrown));
		}
		Proxy(Solid(this, Well + FVector(-285,253,51), FVector(104,29,102), WoodBrown));
		// Backing under the eave should not put the sign between the player and the camera.
		Proxy(Solid(this, Well + FVector(0,-94,226), FVector(265,12,32), WoodBrown));
		Proxy(Solid(this, Well + FVector(0,0,251), FVector(332,227,30), WoodBrown));
		Proxy(Solid(this, Well + FVector(0,0,142), FVector(271,21,21), WoodBrown));
		PersonFeet[Tobiah] = FLFWellSet::Keeper;
		PersonStand[Tobiah] = FLFWellSet::Keeper - FVector(0,150,0);
		PersonBeside[Tobiah] = FLFWellSet::Carrier - FLFWellSet::Keeper;
	}
	else
	{
		// The stone ring and the dark of its mouth.
		AddPart(this, ELFShape::Cylinder, Well + FVector(0.0, 0.0, 35.0), FVector(220.0, 220.0, 70.0), FRotator::ZeroRotator, StoneColor, true);
		Deco(this, ELFShape::Cylinder, Well + FVector(0.0, 0.0, 70.5), FVector(176.0, 176.0, 2.0), WaterDarkColor);

		// The windlass: two posts, an axle across them, a crank and a rope.
		for (const double Side : { -1.0, 1.0 })
		{
			IgnoreCamera(Solid(this, Well + FVector(Side * 122.0, 0.0, 95.0), FVector(14.0, 14.0, 190.0), WoodBrown));
		}
		AddPart(this, ELFShape::Cylinder, Well + FVector(0.0, 0.0, 172.0), FVector(11.0, 11.0, 262.0), FRotator(90.0, 0.0, 0.0), WoodDark, false);
		Deco(this, ELFShape::Box, Well + FVector(136.0, 0.0, 158.0), FVector(5.0, 5.0, 34.0), IronColor);
		Deco(this, ELFShape::Box, Well + FVector(0.0, 0.0, 121.0), FVector(3.0, 3.0, 100.0), WoodPale);

		// The chain: across the mouth until the fight is over, then lying where it was dropped.
		WellChainOn.Add(Deco(this, ELFShape::Box, Well + FVector(0.0, 0.0, 74.0), FVector(250.0, 9.0, 7.0), IronColor, 38.0));
		WellChainOn.Add(Deco(this, ELFShape::Box, Well + FVector(0.0, 0.0, 75.0), FVector(250.0, 9.0, 7.0), IronColor, -38.0));
		WellChainOn.Add(Deco(this, ELFShape::Box, Well + FVector(0.0, -112.0, 62.0), FVector(16.0, 8.0, 20.0), IronColor));
		WellChainOff.Add(Deco(this, ELFShape::Box, Well + FVector(95.0, -150.0, 3.5), FVector(120.0, 9.0, 7.0), IronColor, 15.0));
		WellChainOff.Add(Deco(this, ELFShape::Box, Well + FVector(160.0, -122.0, 3.5), FVector(70.0, 9.0, 7.0), IronColor, -60.0));
		WellChainOff.Add(Deco(this, ELFShape::Box, Well + FVector(42.0, -164.0, 6.0), FVector(16.0, 20.0, 8.0), IronColor, 15.0));

		// The buckets, in a row. Wet while somebody still carries water at night.
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const FVector Bucket = FirstBucket + FVector(-44.0 * Index, 4.0 * Index, 0.0);
			BucketWood.Add(AddPart(this, ELFShape::Cylinder, Bucket + FVector(0.0, 0.0, 17.0), FVector(30.0, 30.0, 34.0), FRotator::ZeroRotator, BucketWetColor, true));
			BucketInsides.Add(Deco(this, ELFShape::Cylinder, Bucket + FVector(0.0, 0.0, 34.4), FVector(25.0, 25.0, 1.0), WaterDarkColor));
		}
		// The drips run off toward the houses.
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const FVector Drip = FirstBucket + FVector(30.0 + 36.0 * Index, -40.0 - 30.0 * Index, 0.4);
			BucketDrips.Add(AddPart(this, ELFShape::Cylinder, Drip, FVector(12.0, 12.0, 0.8), FRotator::ZeroRotator, FLinearColor(0.30f, 0.26f, 0.21f), false, false));
		}

		PersonFeet[Tobiah] = Well + FVector(240.0, -60.0, 0.0);
		PersonStand[Tobiah] = Well + FVector(240.0, -210.0, 0.0);
		PersonBeside[Tobiah] = FVector(130.0, 0.0, 0.0);
	}

	AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::Well),
		Well + FVector(0.0, 0.0, 110.0), Well + FVector(0.0, -175.0, 0.0), TEXT("Look at the well"));
	AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::WellBuckets),
		FirstBucket + FVector(-44.0, 4.0, 110.0), FirstBucket + FVector(-44.0, -150.0, 0.0), TEXT("Look at the buckets"));
}

void ALFTown::BuildTelegraphOffice()
{
	using namespace LFTownPrivate;

	const FLFTownRoom Office = MakeRoom(-1050.0, -250.0, 450.0, 1050.0, WoodBrown);
	const double DoorX = -600.0;
	const double ClosetX = ClosetStandFeet.X;
	const double ClosetWidth = 110.0;
	const double ClosetHeight = 220.0;
	const double BackWallY = Office.Y1 - Office.Thick;

	ClosetHinge = AddPivot(this, FVector(ClosetX - 0.5 * ClosetWidth, BackWallY + 3.0, 0.0), FRotator(0.0, ClosetShutYaw, 0.0));
	if (Ferry.IsBuilt()) Telegraph.Build(this, ClosetHinge);
	const bool bDressed = Telegraph.IsBuilt();
	auto Block = [&](UStaticMeshComponent* Part) { if (bDressed) Proxy(Part); };
	AddRoom(this, Office,
		{},
		{},
		{ DoorGap(DoorX), WindowGap(-880.0) },
		{ MakeGap(ClosetX, ClosetWidth, 0.0, ClosetHeight) }, bDressed);

	// The counter runs along the room and stops short of the north wall: that gap is the way round to the closet.
	const double CounterSouth = Office.X0 + Office.Thick;
	const double CounterNorth = -425.0;
	const double CounterY = 760.0;
	Block(Solid(this, FVector(0.5 * (CounterSouth + CounterNorth), CounterY, 52.5), FVector(CounterNorth - CounterSouth, 50.0, 105.0), WoodDark));
	const double BoardX = -900.0;
	const double AlcoveBackY = Office.Y1 + 150.0;
	Block(Solid(this, FVector(ClosetX - 0.5 * ClosetWidth - 10.0, 0.5 * (Office.Y1 + AlcoveBackY) + 5.0, 120.0), FVector(20.0, AlcoveBackY - Office.Y1 + 10.0, 240.0), WoodBrown));
	Block(Solid(this, FVector(ClosetX + 0.5 * ClosetWidth + 10.0, 0.5 * (Office.Y1 + AlcoveBackY) + 5.0, 120.0), FVector(20.0, AlcoveBackY - Office.Y1 + 10.0, 240.0), WoodBrown));
	Block(Solid(this, FVector(ClosetX, AlcoveBackY, 120.0), FVector(ClosetWidth + 40.0, 20.0, 240.0), WoodBrown));
	Block(Solid(this, FVector(ClosetX, 0.5 * (Office.Y1 + AlcoveBackY) + 5.0, 245.0), FVector(ClosetWidth + 40.0, AlcoveBackY - Office.Y1 + 30.0, 10.0), WoodBrown));

	Block(AddLeaf(this, ClosetHinge, ClosetWidth, ClosetHeight, 6.0, WoodDark));
	if (!bDressed)
	{
		WorldLabel(this, TEXT("TELEGRAPH"), FVector(DoorX, Office.Y0 - (Ferry.IsBuilt() ? 6.5 : 1.5), 275.0), -90.0, 30.0f, LetterPaint);
		Deco(this, ELFShape::Box, FVector(0.5 * (CounterSouth + CounterNorth), CounterY, 106.5), FVector(CounterNorth - CounterSouth, 60.0, 3.0), WoodPale);
		// The key, and a stack of forms.
		Deco(this, ELFShape::Box, FVector(-640.0, CounterY, 111.0), FVector(22.0, 12.0, 6.0), IronColor);
		Deco(this, ELFShape::Box, FVector(-720.0, CounterY, 110.0), FVector(22.0, 30.0, 4.0), PaperColor);

		// The board of pinned forms, behind the counter. The one near the middle is the wire.
		Deco(this, ELFShape::Box, FVector(BoardX, BackWallY - 3.0, 150.0), FVector(170.0, 6.0, 110.0), WoodDark);
		for (int32 Index = 0; Index < 5; ++Index)
		{
			const double Lift = (Index % 2 == 0) ? 4.0 : -10.0;
			Deco(this, ELFShape::Box, FVector(BoardX - 62.0 + 31.0 * Index, BackWallY - 7.0, 152.0 + Lift), FVector(24.0, 2.0, 32.0), PaperColor);
		}

		// Before: shelves and a back wall.
		for (int32 Index = 0; Index < 3; ++Index)
		{
			ClosetShutOnly.Add(Deco(this, ELFShape::Box, FVector(ClosetX, AlcoveBackY - 28.0, 70.0 + 55.0 * Index), FVector(ClosetWidth - 2.0, 36.0, 4.0), WoodDark));
		}
		ClosetShutOnly.Add(Deco(this, ELFShape::Box, FVector(ClosetX - 20.0, AlcoveBackY - 30.0, 136.0), FVector(34.0, 24.0, 18.0), PaperColor));
		ClosetShutOnly.Add(Deco(this, ELFShape::Cylinder, FVector(ClosetX + 28.0, AlcoveBackY - 30.0, 82.0), FVector(16.0, 16.0, 20.0), TinColor));

		// After: a white rectangle where the back wall was, and white light with it.
		ClosetOpenOnly.Add(AddPart(this, ELFShape::Box, FVector(ClosetX, AlcoveBackY - 13.0, 108.0), FVector(ClosetWidth - 2.0, 4.0, 214.0), FRotator::ZeroRotator, FLinearColor(0.95f, 0.95f, 0.95f), false, false));
		OfficeLamp = GlowLight(this, FVector(-640.0, 700.0, 250.0), OfficeLampIntensity, OfficeLampRadius, WarmLightColor);
	}

	// The threshold carries a little of the white light out onto the street.
	const FLinearColor Cold = bDressed ? FLinearColor(.72f, .88f, 1.f) : ClosetLightColor;
	ClosetLights.Add(GlowLight(this, FVector(ClosetX, Office.Y1 + (bDressed ? 26 : 75), bDressed ? 149 : 150),
		bDressed ? LFTuning::OfficeWhiteIntensity : ClosetLightIntensity,
		bDressed ? LFTuning::OfficeWhiteRange : ClosetLightRadius, Cold));
	ClosetLights.Add(GlowLight(this, FVector(DoorX, Office.Y0 + 70, 200),
		bDressed ? LFTuning::OfficeThresholdIntensity : OfficeDoorLightIntensity,
		bDressed ? LFTuning::OfficeThresholdRange : OfficeDoorLightRadius, Cold));

	// Ines stands behind the counter. Anyone beside her stands toward the closet end, clear of the board.
	const int32 Ines = PersonIndex(ELFTownsperson::Ines);
	PersonFeet[Ines] = FVector(-640.0, bDressed ? 830.0 : 850.0, 0.0);
	PersonStand[Ines] = FVector(-640.0, 665.0, 0.0);
	PersonBeside[Ines] = FVector(130.0, bDressed ? -8.0 : 0.0, 0.0);

	// The board is looked at across the counter, from the customers' side: the point sits on the
	// counter in line with it, so it is in reach of someone who cannot get any nearer.
	AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::WireBoard),
		FVector(BoardX, CounterY, 130.0), FVector(BoardX, 665.0, 0.0), TEXT("Look at the wire board"));
	AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::ClosetDoor),
		FVector(ClosetX, BackWallY, 120.0), ClosetStandFeet, TEXT("Try the closet door"));
}

// =========================================================================================
// The ferry: the deck from the rules' own table, the gangway, the saloon
// =========================================================================================

void ALFTown::BuildFerry()
{
	using namespace LFTownPrivate;

	const double FloorZ = LFDeck::FloorZ;
	const TArray<FLFShape>& Shapes = LFDeck::StaticShapes();
	const FBox2D Floor = LFDeck::FloorBounds();
	const double MidY = 0.5 * (Floor.Min.Y + Floor.Max.Y);

	// --- The saloon's south wall. The table holds it as one solid box across the deck's north
	//     edge; it is the northmost wide box marked Other. ------------------------------------
	int32 WallIndex = INDEX_NONE;
	for (int32 Index = 0; Index < Shapes.Num(); ++Index)
	{
		const FLFShape& Candidate = Shapes[Index];
		if (Candidate.bSphere || Candidate.Prop != ELFProp::Other)
		{
			continue;
		}
		double HalfX = 0.0;
		double HalfY = 0.0;
		FootprintHalf(Candidate, HalfX, HalfY);
		const bool bAcrossTheDeck = HalfY >= HalfX && HalfY >= 150.0;
		const bool bAtTheNorthEdge = Candidate.Center.X >= Floor.Max.X - 150.0;
		if (!bAcrossTheDeck || !bAtTheNorthEdge)
		{
			continue;
		}
		if (WallIndex == INDEX_NONE || Candidate.Center.X > Shapes[WallIndex].Center.X)
		{
			WallIndex = Index;
		}
	}

	FVector WallCentre(Floor.Max.X + 15.0, MidY, FloorZ + 160.0);
	double WallHalfX = 15.0;
	double WallHalfY = FMath::Max(0.5 * (Floor.Max.Y - Floor.Min.Y), 300.0);
	double WallHalfZ = 160.0;
	if (WallIndex != INDEX_NONE)
	{
		const FLFShape& Wall = Shapes[WallIndex];
		WallCentre = Wall.Center;
		FootprintHalf(Wall, WallHalfX, WallHalfY);
		WallHalfZ = Wall.HalfSize.Z;
	}
	else
	{
		UE_LOG(LogLowFerry, Warning, TEXT("The deck table has no saloon wall (a wide box marked Other): one was made up at the deck's north edge."));
	}

	const double WallSouth = WallCentre.X - WallHalfX;
	const double WallNorth = WallCentre.X + WallHalfX;
	const double WallTop = WallCentre.Z + WallHalfZ;
	const double SaloonY0 = WallCentre.Y - WallHalfY;
	const double SaloonY1 = WallCentre.Y + WallHalfY;
	const double DoorY = WallCentre.Y;
	const double DoorHalf = 80.0;
	const double DoorTop = FMath::Min(FloorZ + 230.0, WallTop);
	const double SaloonNorth = WallNorth + LFTuning::SaloonDepth;
	const double SaloonHeight = FMath::Clamp(WallTop - FloorZ, 240.0, 420.0);
	const double SaloonThick = 25.0;

	// Retain the old hull, ramp, solid walls, rail and cover as collision proxies.
	// These components also carry the old tags and camera responses.
	const bool bDressed = Ferry.IsBuilt();
	// --- The hull: under the deck and the saloon, a little wider than both, with room behind
	//     the saloon for the stacks. Its top sits just under the planks, and under the head of
	//     the gangway, so it never shows through either. ------------------------------------------
	const double HullY0 = FMath::Min(Floor.Min.Y, SaloonY0) - 40.0;
	const double HullY1 = FMath::Max(Floor.Max.Y, SaloonY1) + 40.0;
	const double HullSouth = Floor.Min.X - 4.0;
	const double HullNorth = SaloonNorth + 220.0;
	const double HullTop = FloorZ - 2.0;
	Proxy(Solid(this, FVector(0.5 * (HullSouth + HullNorth), 0.5 * (HullY0 + HullY1), 0.5 * HullTop), FVector(HullNorth - HullSouth, HullY1 - HullY0, HullTop), HullColor));

	// --- Everything in the table, drawn exactly as the rules hold it. ----------------------------
	for (int32 Index = 0; Index < Shapes.Num(); ++Index)
	{
		if (Index == WallIndex)
		{
			continue;
		}
		const FLFShape& Piece = Shapes[Index];

		FLFShapeParams Params;
		Params.Shape = Piece.bSphere ? ELFShape::Sphere : ELFShape::Box;
		Params.Center = Piece.Center;
		Params.Size = Piece.bSphere ? FVector(2.0 * Piece.Radius) : Piece.HalfSize * 2.0;
		Params.Rotation = FRotator(0.0, Piece.bSphere ? 0.0 : Piece.YawDegrees, 0.0);
		Params.Color = ColorForProp(Piece.Prop);
		// The bell and the lamp hang overhead; everything else is in the way.
		Params.bCollide = Piece.Prop != ELFProp::Bell && Piece.Prop != ELFProp::Lamp;
		// The lamp's light sits inside its glass, so the glass must not shade it.
		Params.bCastShadow = Piece.Prop != ELFProp::Lamp;
		if (Piece.Surface == ELFSurface::Metal)
		{
			Params.Tag = LFTags::Metal;
		}
		else if (Piece.Surface == ELFSurface::Glass)
		{
			Params.Tag = LFTags::Glass;
		}

		UStaticMeshComponent* Drawn = Proxy(LFShapeKit::AddShape(this, Params));
		if (LFDeck::IsCargo(Piece)) Cargo.Add(Index, Drawn);
		if (!bDressed && Piece.Prop == ELFProp::Lamp && !DeckLampGlass)
		{
			DeckLampGlass = Drawn;
		}
	}

	// --- What the lamp and the bell hang from: a rod straight up, an arm out over the rail and
	//     a post on the hull's edge. All of it thin, overhead or outside the rail, and none of it solid. ---
	auto Hang = [&](const FLFShape& Hung)
	{
		const double TopZ = Hung.Center.Z + (Hung.bSphere ? Hung.Radius : Hung.HalfSize.Z);
		const double ArmZ = FMath::Max(TopZ + 30.0, FloorZ + 270.0);
		const double PostY = Hung.Center.Y >= MidY ? HullY1 - 15.0 : HullY0 + 15.0;
		Deco(this, ELFShape::Box, FVector(Hung.Center.X, Hung.Center.Y, 0.5 * (TopZ + ArmZ)), FVector(4.0, 4.0, ArmZ - TopZ), IronColor);
		Deco(this, ELFShape::Box, FVector(Hung.Center.X, 0.5 * (Hung.Center.Y + PostY), ArmZ), FVector(7.0, FMath::Abs(PostY - Hung.Center.Y) + 7.0, 7.0), IronColor);
		Deco(this, ELFShape::Box, FVector(Hung.Center.X, PostY, 0.5 * (HullTop + ArmZ)), FVector(9.0, 9.0, ArmZ - HullTop), IronColor);
	};

	const int32 LampIndex = LFDeck::FindProp(ELFProp::Lamp);
	if (Shapes.IsValidIndex(LampIndex))
	{
		const FLFShape& Lamp = Shapes[LampIndex];
		if (!bDressed) Hang(Lamp);

		// The lamp's light: warm, and the only one that casts shadows.
		const FVector LampAt = LFDeck::PropCentre(ELFProp::Lamp);
		const double Drop = FMath::Clamp(LampAt.Z - FloorZ, 150.0, 600.0);
		const float Intensity = static_cast<float>(DeckLampLuxBelow * Drop * Drop / 16.0);
		DeckLampLight = LFShapeKit::AddPointLight(this, LampAt, Intensity, DeckLampRadius, DeckLampColor);
		if (bDressed && DeckLampLight)
		{
			DeckLampLight->SetLightColor(FLinearColor(1.0f, 0.555f, 0.23f));
			DeckLampLight->SetSourceRadius(15.0f);
			DeckLampLight->SetIntensity(Intensity * 0.445f);
			DeckLampLight->SetWorldLocation(LampAt - FVector(0, 0, 53));
		}

		// A second, tiny light under the glass: the glass cannot glow by itself.
		const double GlassHalf = Lamp.bSphere ? Lamp.Radius : Lamp.HalfSize.Z;
		DeckLampGlow = GlowLight(this, LampAt - FVector(0.0, 0.0, GlassHalf + 16.0), bDressed ? 48.0f : DeckLampGlowIntensity, static_cast<float>(GlassHalf + 60.0), DeckLampColor);
	}

	const int32 BellIndex = LFDeck::FindProp(ELFProp::Bell);
	if (!bDressed && Shapes.IsValidIndex(BellIndex))
	{
		Hang(Shapes[BellIndex]);
	}

	// --- The anchor chain run out: from the winch across the planks and over the side. ------------
	const int32 WinchIndex = LFDeck::FindProp(ELFProp::Winch);
	if (!bDressed && Shapes.IsValidIndex(WinchIndex))
	{
		const FVector Winch = Shapes[WinchIndex].Center;
		const bool bEastSide = Winch.Y >= MidY;
		const double EdgeY = bEastSide ? HullY1 : HullY0;
		const double OverY = bEastSide ? HullY1 + 6.0 : HullY0 - 6.0;
		WinchChainOut.Add(AddPart(this, ELFShape::Box, FVector(Winch.X, 0.5 * (Winch.Y + EdgeY), FloorZ + 3.0), FVector(10.0, FMath::Abs(EdgeY - Winch.Y) + 10.0, 6.0), FRotator::ZeroRotator, IronColor, false));
		WinchChainOut.Add(AddPart(this, ELFShape::Box, FVector(Winch.X, OverY, 0.5 * FloorZ + 2.0), FVector(10.0, 10.0, FloorZ + 4.0), FRotator::ZeroRotator, IronColor, false));
		WinchChainOut.Add(AddPart(this, ELFShape::Box, FVector(Winch.X + 40.0, OverY + (bEastSide ? 40.0 : -40.0), 4.0), FVector(120.0, 90.0, 8.0), FRotator(0.0, 25.0, 0.0), IronColor, false));
	}

	// --- The gangway: a ramp whose top face lies on the line from its foot to its head. -----------
	const FVector Foot = LFDeck::GangwayBottom();
	const FVector Head = LFDeck::GangwayTop();
	const FVector Rise = Head - Foot;
	const double RiseLength = Rise.Size();
	const FVector Inboard = FVector(Rise.X, Rise.Y, 0.0).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Abeam(-Inboard.Y, Inboard.X, 0.0);
	const double GangwayYaw = FacingYaw(FVector::ZeroVector, Inboard);
	if (RiseLength > 1.0)
	{
		const FVector Slope = Rise / RiseLength;
		const FRotator Tilt = Slope.Rotation();
		const FRotationMatrix Axes(Tilt);
		const FVector RampUp = Axes.GetUnitAxis(EAxis::Z);
		const FVector RampSide = Axes.GetUnitAxis(EAxis::Y);
		// It starts a little under the ground so there is no lip to trip on at its foot.
		const double Buried = 25.0;
		const double RampThick = 14.0;
		const double RampLength = RiseLength + Buried;
		const FVector Middle = Foot + Slope * (0.5 * RampLength - Buried);
		Proxy(AddPart(this, ELFShape::Box, Middle - RampUp * (0.5 * RampThick), FVector(RampLength, LFDeck::GangwayWidth, RampThick), Tilt, WoodBrown, true));
		if (!bDressed)
		{
			for (const double Side : { -1.0, 1.0 })
			{
				AddPart(this, ELFShape::Box, Middle + RampSide * (Side * (0.5 * LFDeck::GangwayWidth - 4.0)) + RampUp * 5.0, FVector(RampLength, 8.0, 10.0), Tilt, WoodDark, false);
			}
		}
	}

	// The bar across the head of the gangway while the fight is on: a rail to see, a wall to stop on.
	StagingShown.Add(Proxy(AddPart(this, ELFShape::Box, Head + FVector(0.0, 0.0, 95.0), FVector(10.0, LFDeck::GangwayWidth + 40.0, 10.0), FRotator(0.0, GangwayYaw, 0.0), IronColor, true)));
	for (const double Side : { -1.0, 1.0 })
	{
		StagingShown.Add(Proxy(AddPart(this, ELFShape::Box, Head + Abeam * (Side * (0.5 * LFDeck::GangwayWidth + 15.0)) + FVector(0.0, 0.0, 50.0), FVector(10.0, 10.0, 100.0), FRotator(0.0, GangwayYaw, 0.0), IronColor, true)));
	}
	if (UStaticMeshComponent* Gate = AddPart(this, ELFShape::Box, Head + FVector(0.0, 0.0, 130.0), FVector(20.0, LFDeck::GangwayWidth + 80.0, 260.0), FRotator(0.0, GangwayYaw, 0.0), IronColor, true, false))
	{
		Gate->SetVisibility(false);
		IgnoreCamera(Gate);
		StagingUnseen.Add(Gate);
	}

	// --- The saloon's south wall, rebuilt as two pieces and a lintel round a doorway, and the
	//     door that fills it during the fight: shut, the wall is the one box the rules know. ------
	Proxy(Solid(this, FVector(WallCentre.X, 0.5 * (SaloonY0 + DoorY - DoorHalf), WallCentre.Z), FVector(2.0 * WallHalfX, DoorY - DoorHalf - SaloonY0, 2.0 * WallHalfZ), DeckWallColor));
	Proxy(Solid(this, FVector(WallCentre.X, 0.5 * (DoorY + DoorHalf + SaloonY1), WallCentre.Z), FVector(2.0 * WallHalfX, SaloonY1 - DoorY - DoorHalf, 2.0 * WallHalfZ), DeckWallColor));
	if (WallTop - DoorTop > 1.0)
	{
		Proxy(Solid(this, FVector(WallCentre.X, DoorY, 0.5 * (DoorTop + WallTop)), FVector(2.0 * WallHalfX, 2.0 * DoorHalf, WallTop - DoorTop), DeckWallColor));
	}
	if (!bDressed && WallTop - DoorTop > 50.0)
	{
		WorldLabel(this, TEXT("SALOON"), FVector(WallSouth - 1.5, DoorY, 0.5 * (DoorTop + WallTop)), 180.0, 34.0f, LetterPaint);
	}
	StagingShown.Add(Proxy(Solid(this, FVector(WallCentre.X, DoorY, 0.5 * (FloorZ + DoorTop)), FVector(2.0 * WallHalfX, 2.0 * DoorHalf, DoorTop - FloorZ), WoodDark)));

	// --- The saloon: a floor level with the deck, three more walls, the bar. ---------------------
	Proxy(Solid(this, FVector(0.5 * (WallSouth + SaloonNorth), DoorY, FloorZ - 3.0), FVector(SaloonNorth - WallSouth, SaloonY1 - SaloonY0, 6.0), DeckPlankColor));
	const double SideWindowX = WallNorth + 480.0;
	AddWall(this, true, SaloonY0 + 0.5 * SaloonThick, WallNorth, SaloonNorth - SaloonThick, FloorZ, SaloonHeight, SaloonThick, DeckWallColor, { MakeGap(SideWindowX, 160.0, 100.0, 210.0) }, bDressed);
	AddWall(this, true, SaloonY1 - 0.5 * SaloonThick, WallNorth, SaloonNorth - SaloonThick, FloorZ, SaloonHeight, SaloonThick, DeckWallColor, { MakeGap(SideWindowX, 160.0, 100.0, 210.0) }, bDressed);
	AddWall(this, false, SaloonNorth - 0.5 * SaloonThick, SaloonY0, SaloonY1, FloorZ, SaloonHeight, SaloonThick, DeckWallColor, {}, bDressed);

	// Two stacks behind the saloon, so the boat reads as a boat from the far end of the street.
	for (const double Side : { -1.0, 1.0 })
	{
		Proxy(AddPart(this, ELFShape::Cylinder, FVector(SaloonNorth + 110.0, DoorY + Side * 150.0, HullTop + 260.0), FVector(70.0, 70.0, 520.0), FRotator::ZeroRotator, IronColor, true));
		Proxy(Deco(this, ELFShape::Cylinder, FVector(SaloonNorth + 110.0, DoorY + Side * 150.0, HullTop + 505.0), FVector(84.0, 84.0, 16.0), HullColor));
	}

	// The bar runs across the room. Bray stands behind it with the shelves at her back.
	const double BarX = WallNorth + 640.0;
	const double BarHalf = FMath::Clamp(WallHalfY - SaloonThick - 150.0, 150.0, 350.0);
	Proxy(Solid(this, FVector(BarX, DoorY, FloorZ + 52.5), FVector(50.0, 2.0 * BarHalf, 105.0), WoodDark));

	const double ShelvesY0 = DoorY - BarHalf;
	const double ShelvesY1 = FMath::Min(DoorY + BarHalf + 80.0, SaloonY1 - SaloonThick - 10.0);
	const double ShelvesFrontX = WallNorth + 745.0;
	Proxy(Solid(this, FVector(ShelvesFrontX + 15.0, 0.5 * (ShelvesY0 + ShelvesY1), FloorZ + 95.0), FVector(30.0, ShelvesY1 - ShelvesY0, 190.0), WoodBrown));
	const double PhotoY = FMath::Min(DoorY + 380.0, ShelvesY1 - 30.0);
	const double LogbookY = DoorY + FMath::Min(170.0, BarHalf - 30.0);
	if (!bDressed)
	{
		Deco(this, ELFShape::Box, FVector(BarX, DoorY, FloorZ + 106.5), FVector(60.0, 2.0 * BarHalf + 10.0, 3.0), WoodBrown);
		for (int32 Index = 0; Index < 5; ++Index)
		{
			Deco(this, ELFShape::Cylinder, FVector(ShelvesFrontX + 12.0, ShelvesY0 + 40.0 + 34.0 * Index, FloorZ + 203.0), FVector(9.0, 9.0, 26.0), FLinearColor(0.16f, 0.24f, 0.14f));
		}

		// The family photograph in its tin frame, behind the bar.
		Deco(this, ELFShape::Box, FVector(ShelvesFrontX - 1.5, PhotoY, FloorZ + 150.0), FVector(3.0, 34.0, 27.0), TinColor);
		Deco(this, ELFShape::Box, FVector(ShelvesFrontX - 3.3, PhotoY, FloorZ + 150.0), FVector(1.0, 27.0, 20.0), SepiaColor);
		// The people in it: two tall shapes and a small one in front. The second tall one is in the
		// picture only while the town remembers him.
		const double PhotoFootZ = FloorZ + 141.5;
		Deco(this, ELFShape::Box, FVector(ShelvesFrontX - 4.0, PhotoY - 3.0, PhotoFootZ + 6.5), FVector(0.6, 5.0, 13.0), PhotoDarkColor);
		PhotoThirdFigure = Deco(this, ELFShape::Box, FVector(ShelvesFrontX - 4.0, PhotoY + 5.0, PhotoFootZ + 7.0), FVector(0.6, 5.0, 14.0), PhotoDarkColor);
		Deco(this, ELFShape::Box, FVector(ShelvesFrontX - 4.4, PhotoY + 0.5, PhotoFootZ + 4.0), FVector(0.6, 3.5, 8.0), PhotoMidColor);

		// The logbook, open on the bar.
		Deco(this, ELFShape::Box, FVector(BarX, LogbookY, FloorZ + 110.0), FVector(26.0, 38.0, 4.0), PaperColor);
		Deco(this, ELFShape::Box, FVector(BarX, LogbookY, FloorZ + 110.5), FVector(27.0, 1.5, 4.0), WoodDark);
		// Ink on the right-hand page, as read from the customers' side: the date, then two lines
		// under it. The first line is on the page only while the town remembers who it is about.
		const double InkY = LogbookY + 10.0;
		const double InkZ = FloorZ + 112.1;
		Deco(this, ELFShape::Box, FVector(BarX + 8.0, InkY - 3.0, InkZ), FVector(0.9, 7.0, 0.4), IronColor);
		LogbookFirstLine = Deco(this, ELFShape::Box, FVector(BarX + 2.0, InkY, InkZ), FVector(0.9, 14.0, 0.4), IronColor);
		Deco(this, ELFShape::Box, FVector(BarX - 4.0, InkY - 1.0, InkZ), FVector(0.9, 12.0, 0.4), IronColor);
	}

	// A table and two stools on the side away from the photograph, if the room is wide enough for them.
	if (WallHalfY >= 450.0)
	{
		const FVector Table(WallNorth + 280.0, DoorY - 0.54 * WallHalfY, FloorZ);
		Proxy(AddPart(this, ELFShape::Cylinder, Table + FVector(0.0, 0.0, 37.5), FVector(90.0, 90.0, 75.0), FRotator::ZeroRotator, WoodBrown, true));
		Proxy(AddPart(this, ELFShape::Cylinder, Table + FVector(-75.0, 20.0, 23.0), FVector(32.0, 32.0, 46.0), FRotator::ZeroRotator, WoodDark, true));
		Proxy(AddPart(this, ELFShape::Cylinder, Table + FVector(30.0, -78.0, 23.0), FVector(32.0, 32.0, 46.0), FRotator::ZeroRotator, WoodDark, true));
	}

	// Keep the hanging shades' light below the ceiling. A downward cone casts
	// a single shadow map per pendant and lets a hat brim shade the eyes.
	for (const double Side : { -1.0, 1.0 })
	{
		const FVector Pendant(WallNorth + 600.0, DoorY + Side * 0.4 * WallHalfY, FloorZ + 250.0);
		if (!bDressed)
		{
			GlowLight(this, Pendant, SaloonLightIntensity, SaloonLightRadius, WarmLightColor);
			continue;
		}
		USpotLightComponent* Bulb = NewObject<USpotLightComponent>(this);
		Bulb->SetMobility(EComponentMobility::Movable);
		Bulb->SetupAttachment(GetRootComponent());
		Bulb->SetWorldLocationAndRotation(Pendant + FVector(9, 0, 0), FRotator(-77, 0, 0));
		Bulb->SetOuterConeAngle(LFTuning::BarPendantOuterAngle);
		Bulb->SetInnerConeAngle(LFTuning::BarPendantInnerAngle);
		Bulb->SetLightColor(WarmLightColor);
		Bulb->SetIntensity(LFTuning::BarPendantIntensity);
		Bulb->SetSourceRadius(LFTuning::BarPendantSourceRadius);
		Bulb->SetAttenuationRadius(SaloonLightRadius);
		Bulb->SetCastShadows(true);
		Bulb->ShadowResolutionScale = LFTuning::BarPendantShadowScale;
		AddInstanceComponent(Bulb);
		Bulb->RegisterComponent();
	}

	const double CustomerX = WallNorth + 560.0;

	const int32 Bray = PersonIndex(ELFTownsperson::Bray);
	PersonFeet[Bray] = FVector(WallNorth + 705.0, DoorY, FloorZ);
	PersonStand[Bray] = FVector(CustomerX, DoorY, FloorZ);
	// Her brother stands at the end of the bar nearest Nat, which is where she says he is.
	PersonBeside[Bray] = FVector(0.0, -(BarHalf - 40.0), 0.0);

	// Nat waits at the end of the bar, on the customers' side.
	const int32 Nat = PersonIndex(ELFTownsperson::Nat);
	const double NatY = FMath::Max(DoorY - BarHalf - 80.0, SaloonY0 + SaloonThick + 50.0);
	PersonFeet[Nat] = FVector(WallNorth + 570.0, NatY, FloorZ);
	PersonStand[Nat] = FVector(WallNorth + 450.0, NatY + 90.0, FloorZ);
	PersonBeside[Nat] = FVector(0.0, -110.0, 0.0);
	if (!bDressed)
	{
		AddPart(this, ELFShape::Cylinder, FVector(WallNorth + 585.0, NatY - 55.0, FloorZ + 24.0), FVector(30.0, 30.0, 48.0), FRotator::ZeroRotator, WoodDark, true);
	}
	// The tall stool sits under Nat in the dressed room and shares his existing blocker.

	AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::FamilyPhotograph),
		FVector(ShelvesFrontX - 3.0, PhotoY, FloorZ + 150.0), FVector(CustomerX, PhotoY, FloorZ), TEXT("Look at the photograph"));
	AddPoint(ELFInteractKind::Readable, ReadableId(ELFReadable::Logbook),
		FVector(BarX, LogbookY, FloorZ + 115.0), FVector(CustomerX, LogbookY, FloorZ), TEXT("Look at the logbook"));

	// --- A place to look down on the deck from: high off the south-west corner. ------------------
	const double DeckLength = Floor.Max.X - Floor.Min.X;
	DeckViewFrom = FVector(Floor.Min.X - 0.15 * DeckLength, Floor.Min.Y - 650.0, FloorZ + 1100.0);
	DeckViewAt = FVector(Floor.Min.X + 0.55 * DeckLength, MidY, FloorZ + 60.0);

	// --- The walk from the lakebed to the bar. ---------------------------------------------------
	WalkToBar.Reset();
	auto WalkTo = [this](const FVector& Feet)
	{
		if (WalkToBar.Num() == 0 || !WalkToBar.Last().Equals(Feet, 1.0))
		{
			WalkToBar.Add(Feet);
		}
	};

	WalkTo(FVector(ArrivalX, 0.0, 0.0));
	WalkTo(Foot);
	WalkTo(Head);
	const FVector Entry = FVector(Head.X, Head.Y, FloorZ) + Inboard * 120.0;
	WalkTo(Entry);

	TArray<FVector> Crossing;
	if (!RouteAcrossDeck(Shapes, WallIndex, Floor, Entry, WallSouth, DoorY, Crossing))
	{
		UE_LOG(LogLowFerry, Warning, TEXT("No clear way was found across the deck to the saloon door: the scripted walk goes straight and may catch on cover."));
	}
	for (const FVector& Feet : Crossing)
	{
		WalkTo(Feet);
	}
	WalkTo(FVector(WallCentre.X, DoorY, FloorZ));
	WalkTo(PersonStand[Bray]);
}

// =========================================================================================
// The laundromat
// =========================================================================================

void ALFTown::BuildLaundromat()
{
	using namespace LFTownPrivate;

	const bool bDressed = Street.IsBuilt();
	auto Stop = [&](FVector Centre, FVector Size, FLinearColor Colour)
	{
		auto* Shape = Solid(this, Centre, Size, Colour);
		if (bDressed) Proxy(Shape);
	};
	const double Thick = 20.0;
	const double North = LaundromatX + LaundromatHalfX;
	const double South = LaundromatX - LaundromatHalfX;
	const double West = LaundromatY - LaundromatHalfY;
	const double East = LaundromatY + LaundromatHalfY;

	// An enclosed box: four walls, a floor and a ceiling. Nothing of the town shows from inside.
	FLFTownRoom Room = MakeRoom(South - Thick, North + Thick, West - Thick, East + Thick, LaundromatWallColor);
	Room.Height = LaundromatHeight;
	Room.Thick = Thick;
	AddRoom(this, Room, {}, {}, {}, {}, bDressed);
	const FVector Slab(2.0 * (LaundromatHalfX + Thick), 2.0 * (LaundromatHalfY + Thick), 20.0);
	Stop(FVector(LaundromatX, LaundromatY, -10.0), Slab, LaundromatFloorColor);
	Stop(FVector(LaundromatX, LaundromatY, LaundromatHeight + 10.0), Slab, LaundromatWallColor);

	if (!bDressed)
	{
		// A skin the colour of the lakebed round the outside, so that from the town the room is a
		// low rock on the east horizon and not a white box. The room's own walls hide it from inside.
		AddPart(this, ELFShape::Box, FVector(LaundromatX, LaundromatY, 0.5 * LaundromatHeight),
			FVector(Slab.X + 8.0, Slab.Y + 8.0, LaundromatHeight + 48.0), FRotator::ZeroRotator, LakebedColor, false, false);
	}

	// White tubes on the ceiling, each with its light just under it.
	for (const double SideX : { -1.0, 1.0 })
	{
		for (const double SideY : { -1.0, 1.0 })
		{
			const FVector Tube(LaundromatX + SideX * 225.0, LaundromatY + SideY * 175.0, LaundromatHeight - 3.0);
			if (!bDressed) AddPart(this, ELFShape::Box, Tube, FVector(14.0, 130.0, 5.0), FRotator::ZeroRotator, FLinearColor(0.95f, 0.95f, 0.95f), false, false);
			GlowLight(this, Tube - FVector(0.0, 0.0, 27.0), LaundromatTubeIntensity, LaundromatTubeRadius, LaundromatTubeColor);
		}
	}

	// --- Four machines along the north wall, one per man, west to east in ELFMan order. -----------
	if (!bDressed) WorldLabel(this, TEXT("COIN-OP"), FVector(North - 1.5, LaundromatY, 215.0), 180.0, 42.0f, FColor(40, 95, 115));
	const double MachineFrontX = North - 80.0;
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const double MachineY = LaundromatY - 225.0 + 150.0 * Index;
		UStaticMeshComponent* Housing = Solid(this, FVector(North - 40.0, MachineY, 55.0), FVector(80.0, 85.0, 110.0), MachineColor);
		if (!bDressed) Deco(this, ELFShape::Box, FVector(MachineFrontX - 0.8, MachineY, 100.0), FVector(1.6, 62.0, 9.0), FLinearColor(0.35f, 0.36f, 0.38f));

		// The drum's axle points out of the front of the machine, into the room.
		USceneComponent* Axle = AddPivot(this, FVector(MachineFrontX, MachineY, 66.0), FRotator(90.0, 0.0, 0.0));
		DrumPivots.Add(Axle);
		UStaticMeshComponent* Item = nullptr;
		if (Index == LFIndex(ELFMan::Teague) || Index == LFIndex(ELFMan::Marrow))
		{
			Item = Street.FitLoad(Axle, Housing, Index == LFIndex(ELFMan::Marrow));
		}
		if (Index == LFIndex(ELFMan::Pike)) Item = PikeHouse.FitDrum(Axle, Housing);
		if (Index == LFIndex(ELFMan::Reese)) Item = Waterworks.FitDrum(Axle, Housing);
		if (Item && bDressed)
		{
			Street.FitControls(Axle);
		}
		else if (Item)
		{
			// In the recessed machine the paddle turns along the inside wall.
			AddOnPivot(this, Axle, ELFShape::Box, FVector(20.3, 0, -15.5), FVector(2.5, 4, 30), FLinearColor(.3f,.32f,.35f), false);
		}
		else
		{
			AddOnPivot(this, Axle, ELFShape::Cylinder, FVector(0.0, 0.0, 2.0), FVector(54.0, 54.0, 4.0), FLinearColor(0.60f, 0.62f, 0.65f), false);
			AddOnPivot(this, Axle, ELFShape::Cylinder, FVector(0.0, 0.0, 2.6), FVector(44.0, 44.0, 5.0), FLinearColor(0.05f, 0.06f, 0.08f), false);
			// A paddle that is always there, so a turning drum can be seen to turn even when empty.
			AddOnPivot(this, Axle, ELFShape::Box, FVector(11.0, 0.0, 5.6), FVector(18.0, 4.0, 1.2), FLinearColor(0.30f, 0.32f, 0.35f), false);
			if (Index == LFIndex(ELFMan::Marrow)) Item = Telegraph.FitBelt(Axle);
		}
		DrumItems.Add(Item ? Item : AddOnPivot(this, Axle, ELFShape::Box, FVector(-6.0, 9.0, 5.8), FVector(17.0, 12.0, 1.6), ColorForMachineItem(Index), false));

		UTextRenderComponent* Label = WorldLabel(this, FString(),
			FVector(MachineFrontX - (bDressed ? 4.8 : 1.2), MachineY, 20.0),
			180.0, bDressed ? LFTuning::WasherLabelSize : 9.0f, bDressed ? FColor(22, 70, 74) : FColor(45, 50, 55));
		if (bDressed && Label) Label->SetCullDistance(LFTuning::LaundryRange);
		MachineLabels.Add(Label);

		const ELFReadable Machine = static_cast<ELFReadable>(ReadableId(ELFReadable::MachineTeague) + Index);
		AddPoint(ELFInteractKind::Readable, ReadableId(Machine),
			FVector(MachineFrontX - 5.0, MachineY, 110.0), FVector(MachineFrontX - 140.0, MachineY, 0.0), TEXT("Look in the machine"));
	}

	// --- The payphone, on the wall opposite the machines. -----------------------------------------
	const double PhoneDepth = bDressed ? 40. : 18.;
	Stop(FVector(South + PhoneDepth * .5, LaundromatY, 140), FVector(PhoneDepth, 42, 62), FLinearColor(.07f,.07f,.08f));
	if (bDressed) Stop(FVector(South + 14,LaundromatY,80), FVector(28,84,5), WoodDark);
	if (!bDressed)
	{
		Deco(this, ELFShape::Box, FVector(South + 21.0, LaundromatY - 11.0, 148.0), FVector(6.0, 8.0, 26.0), FLinearColor(0.36f, 0.36f, 0.38f));
		Deco(this, ELFShape::Box, FVector(South + 19.0, LaundromatY + 8.0, 138.0), FVector(2.0, 16.0, 16.0), FLinearColor(0.60f, 0.60f, 0.60f));
	}

	AddPoint(ELFInteractKind::Phone, 0, FVector(South + PhoneDepth, LaundromatY, 140.0), FVector(South + 150.0, LaundromatY, 0.0), TEXT("Pick up the phone"));

	// --- The way back: the closet door, wood in a white wall. -------------------------------------
	Stop(FVector(LaundromatX, West + 2.5, 105.0), FVector(95.0, 5.0, 210.0), WoodDark);
	AddPoint(ELFInteractKind::LaundromatExit, 0, FVector(LaundromatX, West + 5.0, 120.0), FVector(LaundromatX, West + 150.0, 0.0), TEXT("Go back through the door"));

	// --- Plastic chairs along the east wall and a folding table. ----------------------------------
	for (int32 Index = 0; Index < 3; ++Index)
	{
		AddChair(this, FVector(LaundromatX - 260.0 + 60.0 * Index, East - 26.0, 0.0), -90.0, ChairColor, bDressed);
	}
	Stop(FVector(LaundromatX + 60.0, LaundromatY + 170.0, 72.0), FVector(70.0, 150.0, 4.0), FLinearColor(0.70f, 0.70f, 0.68f));
	Stop(FVector(LaundromatX + 60.0, LaundromatY + 110.0, 35.0), FVector(60.0, 4.0, 70.0), FLinearColor(0.45f, 0.45f, 0.46f));
	Stop(FVector(LaundromatX + 60.0, LaundromatY + 230.0, 35.0), FVector(60.0, 4.0, 70.0), FLinearColor(0.45f, 0.45f, 0.46f));
}

// =========================================================================================
// People
// =========================================================================================

void ALFTown::FrameInspection(const FLFInteractPoint* Point)
{
	const bool bReading = Point && Point->Kind == ELFInteractKind::Readable;
	Telegraph.InspectSupplies(bReading && Point->Id == int32(ELFReadable::ClosetDoor));
	// Keep the bottom plate and its lettering out of the inspection close-up.
	auto Label = [&](ELFMan Man, ELFReadable Machine)
	{
		const int32 Index = LFIndex(Man);
		if (MachineLabels.IsValidIndex(Index) && MachineLabels[Index])
		{
			MachineLabels[Index]->SetVisibility(!bReading || Point->Id != int32(Machine));
		}
	};
	if (Street.IsBuilt()) Label(ELFMan::Teague, ELFReadable::MachineTeague);
	if (Telegraph.IsBuilt()) Label(ELFMan::Marrow, ELFReadable::MachineMarrow);
	if (Waterworks.IsBuilt()) Label(ELFMan::Reese, ELFReadable::MachineReese);
	if (PikeHouse.IsBuilt()) Label(ELFMan::Pike, ELFReadable::MachinePike);
}

const FLFFamilyPose* ALFTown::Performer(ELFFamilyRole Role) const
{
	if (Role == ELFFamilyRole::Hester) return TownFigures[LFTownPrivate::PersonIndex(ELFTownsperson::Hester)].Performance.Get();
	if (Role == ELFFamilyRole::Odell) return ManFigures[LFIndex(ELFMan::Pike)].Performance.Get();
	if (Role == ELFFamilyRole::Tobiah) return TownFigures[LFTownPrivate::PersonIndex(ELFTownsperson::Tobiah)].Performance.Get();
	if (Role == ELFFamilyRole::Jubal) return ManFigures[LFIndex(ELFMan::Reese)].Performance.Get();
	if (Role == ELFFamilyRole::Wick) return ManFigures[LFIndex(ELFMan::Marrow)].Performance.Get();
	if (Role == ELFFamilyRole::Ines) return TownFigures[LFTownPrivate::PersonIndex(ELFTownsperson::Ines)].Performance.Get();
	if (Role == ELFFamilyRole::Teague) return ManFigures[LFIndex(ELFMan::Teague)].Performance.Get();
	if (Role == ELFFamilyRole::Nat) return TownFigures[LFTownPrivate::PersonIndex(ELFTownsperson::Nat)].Performance.Get();
	if (Role == ELFFamilyRole::Bray) return TownFigures[LFTownPrivate::PersonIndex(ELFTownsperson::Bray)].Performance.Get();
	return nullptr;
}

void ALFTown::BuildPeople()
{
	using namespace LFTownPrivate;

	// The townspeople, each turned toward where the player stands to talk to them.
	for (int32 Index = 0; Index < LFTownspersonCount; ++Index)
	{
		const ELFTownsperson Who = static_cast<ELFTownsperson>(Index);
		FLFFigure& Figure = TownFigures[Index];
		// People in town have bodies: the player walks round them, not through them.
		Figure = LFFigureKit::Build(this, LFFigureKit::LookFor(Who), true);
		if (Figure.IsBuilt())
		{
			Figure.SetFeet(PersonFeet[Index], FacingYaw(PersonFeet[Index], PersonStand[Index]));
			Figure.SetGunShown(false);
		}
		AddPoint(ELFInteractKind::Townsperson, Index,
			PersonFeet[Index] + FVector(0.0, 0.0, 0.72 * Figure.Look.Height), PersonStand[Index],
			LFStory::TalkPrompt(Who));
	}

	// The four men. Each has a place beside his person and is hidden until the record says he is here.
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const ELFMan Man = LFManAt(Index);
		const int32 Person = FMath::Clamp(PersonIndex(LFStory::PersonOf(Man)), 0, LFTownspersonCount - 1);
		const FVector Feet = PersonFeet[Person] + PersonBeside[Person];
		const FVector Stand = PersonStand[Person] + PersonBeside[Person];

		FLFFigure& Figure = ManFigures[Index];
		Figure = LFFigureKit::Build(this, LFFigureKit::LookFor(Man), true);
		if (Figure.IsBuilt())
		{
			Figure.SetFeet(Feet, FacingYaw(Feet, Stand));
			Figure.SetGunShown(false);
			Figure.SetVisible(false);
		}
		// His name goes on the prompt only while he is here: see Refresh.
		FLFInteractPoint& Point = AddPoint(ELFInteractKind::Man, Index, Feet + FVector(0.0, 0.0, LFDeck::ChestStanding), Stand, TEXT("Talk"));
		Point.bEnabled = false;
	}

	// Whoever the other line brings home.
	if (!Street.IsBuilt()) StrangerFigure = LFFigureKit::Build(this, LFFigureKit::LookForStranger(), true);
	if (StrangerFigure.IsBuilt())
	{
		StrangerFigure.SetFeet(StrangerFeet, 125.0);
		StrangerFigure.SetGunShown(false);
		StrangerFigure.SetVisible(false);
	}
}

// =========================================================================================
// What the record changes
// =========================================================================================

void ALFTown::Refresh(const FLFNightRecord& Record)
{
	using namespace LFTownPrivate;

	if (!bBuilt)
	{
		return;
	}

	// The sign.
	const FString Sign = LFStory::WorldText(ELFReadable::PopulationSign, Record);
	if (SignText && !Sign.Equals(SignTextShown, ESearchCase::CaseSensitive))
	{
		SignText->SetText(FText::FromString(Sign));
		SignTextShown = Sign;
	}

	// The light, and the deck lamp with it.
	ApplyLook(PickLook(bInLaundromat, Record), !Record.bLampOut || Ferry.BeforeGlass());

	// The winch.
	ShowAll(WinchChainOut, Record.bWinchTripped);
	Ferry.Refresh(Record.bLampOut, Record.bWinchTripped);
	Ferry.DressBar(Record);
	Telegraph.Refresh(Record);
	Waterworks.Refresh(Record);
	PikeHouse.Refresh(Record);
	Street.Refresh(Record);

	// The Captain's photograph and logbook: one figure and one line fewer while Teague is forgotten.
	const bool bTeagueRemembered = !Record.IsForgotten(ELFMan::Teague);
	if (PhotoThirdFigure)
	{
		PhotoThirdFigure->SetVisibility(bTeagueRemembered);
	}
	if (LogbookFirstLine)
	{
		LogbookFirstLine->SetVisibility(bTeagueRemembered);
	}

	// The two doors and the chain on the well all change at the same moment: when the fight ends.
	const int32 Doors = Record.DoorsOpen() ? 1 : 0;
	if (Doors != DoorsApplied)
	{
		DoorsApplied = Doors;
		const bool bOpen = Doors == 1;

		if (ClosetHinge)
		{
			ClosetHinge->SetWorldRotation(FRotator(0.0, bOpen ? ClosetOpenYaw : ClosetShutYaw, 0.0));
		}
		ShowAll(ClosetShutOnly, !bOpen);
		ShowAll(ClosetOpenOnly, bOpen);
		ShowAll(ClosetLights, bOpen);
		if (OfficeLamp)
		{
			OfficeLamp->SetVisibility(!bOpen);
		}

		if (HutHinge)
		{
			HutHinge->SetWorldRotation(FRotator(0.0, bOpen ? HutAjarYaw : HutShutYaw, 0.0));
		}
		ShowAll(HutChain, !bOpen);
		if (HutLight)
		{
			HutLight->SetVisibility(bOpen);
		}

		ShowAll(WellChainOn, !bOpen);
		ShowAll(WellChainOff, bOpen);
	}

	// The buckets.
	const int32 Buckets = Record.IsForgotten(ELFMan::Reese) ? 0 : 1;
	if (!Waterworks.IsBuilt() && Buckets != BucketsApplied)
	{
		BucketsApplied = Buckets;
		const bool bWet = Buckets == 1;
		for (const TObjectPtr<UStaticMeshComponent>& Wood : BucketWood)
		{
			LFShapeKit::SetColor(Wood, bWet ? BucketWetColor : BucketDryColor);
		}
		for (const TObjectPtr<UStaticMeshComponent>& Inside : BucketInsides)
		{
			LFShapeKit::SetColor(Inside, bWet ? WaterDarkColor : DustColor);
		}
		ShowAll(BucketDrips, bWet);
	}

	// Who is standing where.
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		FLFFigure& Figure = ManFigures[Index];
		if (Figure.IsBuilt())
		{
			const bool bHere = Record.IsHere(LFManAt(Index));
			Figure.SetVisible(bHere);
			if (bHere)
			{
				Figure.SetGunShown(false);
			}
		}
	}
	if (StrangerFigure.IsBuilt())
	{
		const bool bHome = Record.OtherLineTaken();
		StrangerFigure.SetVisible(bHome);
		if (bHome)
		{
			StrangerFigure.SetGunShown(false);
		}
	}

	// The machines: a returned man's machine has stopped; a forgotten man's holds something of his.
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const ELFMan Man = LFManAt(Index);
		bDrumTurns[Index] = !Record.IsReturned(Man);
		if (DrumItems.IsValidIndex(Index) && DrumItems[Index])
		{
			DrumItems[Index]->SetVisibility(Record.IsForgotten(Man));
		}

		if (MachineLabels.IsValidIndex(Index) && MachineLabels[Index])
		{
			FString Label;
			if (Street.IsBuilt())
			{
				// Save the contents and the man's name for the inspection.
				Label = FString::Printf(TEXT("WASHER  %02d\n%s"), Index + 1,
					bDrumTurns[Index] ? TEXT("IN USE") : TEXT("COMPLETE"));
			}
			else
			{
				const ELFReadable Machine = static_cast<ELFReadable>(ReadableId(ELFReadable::MachineTeague) + Index);
				const TArray<FLFSpeech> Lines = LFStory::Read(Machine, Record);
				Label = Lines.Num() > 0 ? WrapText(Lines[0].Text, 24) : FString();
			}
			if (!Label.Equals(MachineLabelShown[Index], ESearchCase::CaseSensitive))
			{
				MachineLabels[Index]->SetText(FText::FromString(Label));
				MachineLabelShown[Index] = Label;
			}
		}
	}

	// What can be used, and what the prompt calls it.
	const bool bDoorsOpen = Doors == 1;
	for (FLFInteractPoint& Point : Points)
	{
		switch (Point.Kind)
		{
		case ELFInteractKind::Townsperson:
			Point.bEnabled = Record.Phase != ELFPhase::Fight;
			break;

		case ELFInteractKind::Man:
		{
			const bool bHere = LFIsManIndex(Point.Id) && Record.IsHere(LFManAt(Point.Id));
			Point.bEnabled = bHere;
			// A man who is not here is never named, in case he is forgotten.
			Point.Label = bHere ? LFStory::TalkToManPrompt(LFManAt(Point.Id), Record) : FString(TEXT("Talk"));
			break;
		}

		case ELFInteractKind::Readable:
			if (Point.Id == ReadableId(ELFReadable::ClosetDoor))
			{
				Point.Label = bDoorsOpen ? TEXT("Go through the door") : TEXT("Try the closet door");
			}
			else if (Point.Id == ReadableId(ELFReadable::TicketHutDoor))
			{
				Point.Label = bDoorsOpen ? TEXT("The ticket hut") : TEXT("Try the ticket hut door");
			}
			Point.bEnabled = true;
			break;

		case ELFInteractKind::Phone:
			Point.bEnabled = Record.Phone == ELFPhoneState::Ringing || Record.Phone == ELFPhoneState::Dead;
			Point.Label = Record.Phone == ELFPhoneState::Dead ? TEXT("The phone") : TEXT("Pick up the phone");
			break;

		case ELFInteractKind::LaundromatExit:
			Point.bEnabled = true;
			break;
		}
	}
}

void ALFTown::PlayDeckEvent(const FLFFightEvent& Event, const FLFFightTracer* Tracer)
{
	if (Event.Type == ELFFightEventType::Fired)
	{
		Ferry.OnShot(Event.Shot);
	}
	FerryAudio.Respond(Event, Tracer);
}

void ALFTown::PlayDeckContact(ELFProp Prop)
{
	const bool bChanged = Ferry.Contact(Prop);
	if (Prop == ELFProp::Lamp && bChanged) ApplyLook(CurrentLook, false);
	FerryAudio.Strike(Prop, bChanged);
}

void ALFTown::SetFightStaging(bool bFightOn)
{
	if (bFightOn && !bFightStaging) FerryAudio.Draw();
	bFightStaging = bFightOn;
	Ferry.SetGates(bFightOn);

	const ECollisionEnabled::Type Collision = bFightOn ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision;
	for (const TObjectPtr<UStaticMeshComponent>& Part : StagingShown)
	{
		if (Part)
		{
			Part->SetVisibility(bFightOn);
			Part->SetCollisionEnabled(Collision);
		}
	}
	for (const TObjectPtr<UStaticMeshComponent>& Part : StagingUnseen)
	{
		if (Part)
		{
			Part->SetCollisionEnabled(Collision);
		}
	}
}

void ALFTown::SetInLaundromat(bool bInside, const FLFNightRecord& Record)
{
	bInLaundromat = bInside;
	if (bInside) FerryAudio.Silence();
	ApplyLook(LFTownPrivate::PickLook(bInLaundromat, Record), !Record.bLampOut);
}

// =========================================================================================
// Places
// =========================================================================================

FTransform ALFTown::GetArrivalTransform() const
{
	// A closer arrival for art checks. The ordinary night and all its records are unchanged.
	if (FParse::Param(FCommandLine::Get(), TEXT("LFPike")))
	{
		return FTransform(FRotator(0, -94, 0), FVector(-647,112,120));
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("LFWell")))
	{
		return FTransform(FRotator(0, 94, 0), FLFWellSet::Centre + FVector(43,-665,120));
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("LFOffice")))
	{
		return FTransform(FRotator(0, 90, 0), FVector(-600, 42, 120));
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("LFLanding")))
	{
		return FTransform(LFDeck::GangwayBottom() + FVector(-400, 0, 120));
	}
	// North is +X. The lakebed is south of town.
	return FTransform(FRotator(0.0, 0.0, 0.0), FVector(LFTownPrivate::ArrivalX, 0.0, 120.0));
}

FVector ALFTown::GetLaundromatArrivalFeet() const
{
	using namespace LFTownPrivate;
	// Far enough into the room that the third-person camera fits between the player and the door
	// wall behind, and short of the folding table.
	return FVector(LaundromatX, LaundromatY - LaundromatHalfY + 360.0, 0.0);
}

double ALFTown::GetLaundromatArrivalYaw() const
{
	// Let the machines and folding table share the first view through the closet.
	return Street.IsBuilt() ? 32.0 : 90.0;
}

FVector ALFTown::GetClosetReturnFeet() const
{
	return LFTownPrivate::ClosetStandFeet;
}

double ALFTown::GetClosetReturnYaw() const
{
	// Back to the closet, looking over the counter toward the street.
	return -90.0;
}

const FLFInteractPoint* ALFTown::FindPoint(ELFInteractKind Kind, int32 Id) const
{
	for (const FLFInteractPoint& Point : Points)
	{
		if (Point.Kind == Kind && Point.Id == Id)
		{
			return &Point;
		}
	}
	return nullptr;
}

FLFInteractPoint& ALFTown::AddPoint(ELFInteractKind Kind, int32 Id, const FVector& Location, const FVector& StandFeet, const FString& Label)
{
	FLFInteractPoint& Point = Points.AddDefaulted_GetRef();
	Point.Kind = Kind;
	Point.Id = Id;
	Point.Location = Location;
	Point.StandFeet = StandFeet;
	Point.Label = Label;
	Point.bEnabled = true;
	return Point;
}

TArray<FVector> ALFTown::GetWalkToBar() const
{
	return WalkToBar;
}

void ALFTown::GetStreetView(FVector& OutFrom, FVector& OutLookAt) const
{
	// From over the landing, a little west of the street, looking north up it.
	OutFrom = FVector(-5450.0, -140.0, 360.0);
	OutLookAt = FVector(-2800.0, 120.0, 120.0);
}

void ALFTown::GetDeckView(FVector& OutFrom, FVector& OutLookAt) const
{
	OutFrom = DeckViewFrom;
	OutLookAt = DeckViewAt;
}

void ALFTown::GetLaundromatView(FVector& OutFrom, FVector& OutLookAt) const
{
	using namespace LFTownPrivate;
	// From the corner beside the phone's wall, looking across at the four machines and the door.
	// The phone is on the wall behind the camera's shoulder.
	OutFrom = FVector(LaundromatX - LaundromatHalfX + 30.0, LaundromatY + LaundromatHalfY - 25.0, 235.0);
	OutLookAt = FVector(LaundromatX + 230.0, LaundromatY - 140.0, 70.0);
}
