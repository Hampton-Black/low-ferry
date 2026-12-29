#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game/LFInteract.h"
#include "World/LFFigure.h"
#include "World/LFFerrySet.h"
#include "World/LFFerryAudio.h"
#include "World/LFTelegraphSet.h"
#include "World/LFWellSet.h"
#include "World/LFPikeHouse.h"
#include "LFTown.generated.h"

struct FLFNightRecord;
class UDirectionalLightComponent;
class USkyLightComponent;
class USkyAtmosphereComponent;
class UExponentialHeightFogComponent;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/** The three ways the world is lit. */
enum class ELFLook : uint8
{
	/** Arriving and asking around: low warm sun from the west, long shadows. */
	Dusk,
	/** From the fight on: a cold dim moon, a low blue ambient, the deck lamp and the windows doing the work. */
	Night,
	/** Inside the laundromat: flat, white, shadowless. Nothing like the town. */
	Laundromat
};

/**
 * Low Ferry itself, built when the level loads: the lakebed, the one
 * street, the houses, the well, the sign, the telegraph office and its closet, the ticket
 * hut, the ferryboat with its deck and saloon, and (far off to the side, reached only by
 * the closet door) the laundromat. There is one of these in the world.
 *
 * World space: cm, +X is north, +Y is east, the ground is Z = 0. The street runs north
 * along Y = 0 from the lakebed (the player arrives at X = -6000) to the foot of the
 * gangway. LFDeck::StaticShapes() owns the playable surfaces. The visible
 * ferry follows those shapes. Its trim adds no collision or extra reflections.
 *
 * Layout, south to north (see the map in the spec, "The town"):
 *   X -6000        arrival, on the open lakebed
 *   X -4400, east  the ticket hut at the landing (its door faces the street)
 *   X -3600, east  the population sign          | west: the empty house, supper laid, seen through its window
 *   X -2000, east  the town well, with buckets
 *   X  -600, east  the telegraph office: counter, wire board, closet door behind the counter
 *          , west  Hester Pike's house: her photograph and the lamp in the window
 *   X  2500        foot of the gangway (LFDeck::GangwayBottom)
 *   X  3000-5600   the ferry deck (LFDeck)
 *   X  5600-6600   the saloon: the bar, Captain Bray, Nat, the family photograph, the logbook
 *   far east (Y around 30000): the laundromat, an enclosed room with a ceiling
 *
 * Everything the record can change is applied in Refresh, which is safe to call at any time.
 */
UCLASS()
class ALFTown : public AActor
{
	GENERATED_BODY()

public:
	ALFTown();

	/** Builds everything. Call once, before the player spawns. */
	void Build();

	/**
	 * Makes the town match the record. In particular:
	 * - the sign's text (LFStory::WorldText);
	 * - the look: Dusk in Arrive and AskAround, Night from the fight on (Laundromat is set by SetInLaundromat);
	 * - the deck lamp: lit, or out (its light off and its glass dark) when the record says so;
	 * - the winch and chain: the chain is shown run out once the winch is tripped;
	 * - the photograph behind the bar and the logbook on it: three figures and two written lines,
	 *   or two figures and one line while Teague is forgotten;
	 * - the chain on the well: on before the fight ends, lying off it afterwards;
	 * - the buckets: wet-dark, or dry-pale when Jubal Reese is forgotten;
	 * - Hester's window lamp: always lit;
	 * - the closet: shut on shelves until the record's DoorsOpen(), then open with flat white
	 *   light spilling across the office floor and out of the office door onto the street;
	 * - the ticket hut: chained until DoorsOpen(), then ajar with warm dusk light in the gap;
	 * - who is standing where: the five townspeople always; each of the four men stands with
	 *   his person (LFStory::PersonOf) only when the record's IsHere says so; a figure stands
	 *   in the lit window of the empty house once the other line is taken;
	 * - the four washing machines: each drum turns; a small label under each shows what
	 *   LFStory::Read says is inside;
	 * - which interact points are enabled, and their labels.
	 */
	void Refresh(const FLFNightRecord& Record);

	/** During the fight the gangway is barred and the saloon door is shut (both block the player). */
	void SetFightStaging(bool bFightOn);
	void PlayDeckEvent(const FLFFightEvent& Event, const FLFFightTracer* Tracer);
	void PlayDeckContact(ELFProp Prop);
	void PlayDeckCue(FName Key, float Gain, float Pitch) { FerryAudio.Play(Key, Gain, Pitch); }
	void HushDeck(float RealSeconds) { FerryAudio.Hush(RealSeconds); }
	const FLFFerrySet& GetFerry() const { return Ferry; }
	const FLFPikeHouse& GetPikeHouse() const { return PikeHouse; }
	const FLFWellSet& GetWell() const { return Waterworks; }
	const FLFTelegraphSet& GetOffice() const { return Telegraph; }
	void FrameInspection(const FLFInteractPoint* Point);
	const FLFFamilyPose* Performer(ELFFamilyRole Role) const;
	UStaticMeshComponent* CargoAt(int32 ShapeIndex) const { return Cargo.FindRef(ShapeIndex).Get(); }

	/** Switches to the Laundromat look and back to whatever the record implies. */
	void SetInLaundromat(bool bInside, const FLFNightRecord& Record);

	/** The lakebed, or the same approach just before the gangway with -LFLanding. */
	FTransform GetArrivalTransform() const;
	/** Where the player stands after stepping through the closet, and after stepping back. Feet positions, with a facing. */
	FVector GetLaundromatArrivalFeet() const;
	double GetLaundromatArrivalYaw() const;
	FVector GetClosetReturnFeet() const;
	double GetClosetReturnYaw() const;

	const TArray<FLFInteractPoint>& GetInteractPoints() const { return Points; }
	/** The point of this kind and id, or null. */
	const FLFInteractPoint* FindPoint(ELFInteractKind Kind, int32 Id) const;

	/**
	 * The walk from the lakebed to the bar as a list of feet positions that can be walked
	 * in straight lines, in order: up the street, up the gangway, across the deck, through
	 * the saloon door, to a spot in front of Captain Bray. Used by a scripted run to prove
	 * the street, the ramp and the doorways can actually be walked.
	 */
	TArray<FVector> GetWalkToBar() const;

	/** Good places to put a camera for an overview screenshot: looking up the street from the south, and down on the deck. Each is a position and a point to look at. */
	void GetStreetView(FVector& OutFrom, FVector& OutLookAt) const;
	void GetDeckView(FVector& OutFrom, FVector& OutLookAt) const;
	void GetLaundromatView(FVector& OutFrom, FVector& OutLookAt) const;

private:
	UPROPERTY()
	FLFFerrySet Ferry;
	TMap<int32, TWeakObjectPtr<UStaticMeshComponent>> Cargo;
	UPROPERTY()
	FLFFerryAudio FerryAudio;
	UPROPERTY()
	FLFTelegraphSet Telegraph;
	UPROPERTY()
	FLFWellSet Waterworks;
	UPROPERTY()
	FLFPikeHouse PikeHouse;

	/** Drives the ferry outside and turns the washing machines inside. */
	virtual void Tick(float DeltaSeconds) override;

	void BuildSky();
	void BuildGround();
	void BuildStreet();
	void BuildFerry();
	UStaticMeshComponent* Proxy(UStaticMeshComponent* Part) const;
	void BuildLaundromat();
	void BuildPeople();
	void ApplyLook(ELFLook Look, bool bLampLit);
	FLFInteractPoint& AddPoint(ELFInteractKind Kind, int32 Id, const FVector& Location, const FVector& StandFeet, const FString& Label);

	// The parts of the street, south to north.
	void BuildLanding();
	void BuildHouses();
	void BuildWell();
	void BuildTelegraphOffice();

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY()
	TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY()
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	// --- The deck ---------------------------------------------------------------

	/** The lamp over the deck: the only light in town that casts shadows. */
	UPROPERTY()
	TObjectPtr<UPointLightComponent> DeckLampLight;
	/** A tiny light under the lamp's glass, so the glass itself looks lit. */
	UPROPERTY()
	TObjectPtr<UPointLightComponent> DeckLampGlow;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> DeckLampGlass;
	/** The anchor chain lying run out across the deck. Shown once the winch is tripped. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> WinchChainOut;
	/** The second grown figure in the photograph behind the bar. Hidden while Teague is forgotten. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> PhotoThirdFigure;
	/** The first written line in the logbook on the bar. Hidden while Teague is forgotten. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> LogbookFirstLine;
	/** Seen and solid only during the fight: the bar across the gangway, the saloon door. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> StagingShown;
	/** Solid only during the fight and never seen: what makes the bar a wall. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> StagingUnseen;

	// --- The well ---------------------------------------------------------------

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> WellChainOn;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> WellChainOff;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> BucketWood;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> BucketInsides;
	/** Drips on the ground leading away from the buckets. Shown while somebody still carries water. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> BucketDrips;

	// --- The two doors ------------------------------------------------------------

	UPROPERTY()
	TObjectPtr<USceneComponent> ClosetHinge;
	/** The shelves: what the closet holds before the doors open. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ClosetShutOnly;
	/** The white rectangle at the back of the closet once it leads somewhere. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ClosetOpenOnly;
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> ClosetLights;
	/** The office's own warm lamp. Put out when the white light takes over. */
	UPROPERTY()
	TObjectPtr<UPointLightComponent> OfficeLamp;
	UPROPERTY()
	TObjectPtr<USceneComponent> HutHinge;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> HutChain;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> HutLight;

	// --- Text and the laundromat -----------------------------------------------------

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> SignText;
	/** One per machine, in ELFMan order. Turning the pivot turns the door and what is behind it. */
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> DrumPivots;
	/** The thing going round in each drum. Shown while the machine holds something. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> DrumItems;
	UPROPERTY()
	TArray<TObjectPtr<UTextRenderComponent>> MachineLabels;

	// --- People -----------------------------------------------------------------------

	FLFFigure TownFigures[LFTownspersonCount];
	FLFFigure ManFigures[LFManCount];
	FLFFigure StrangerFigure;
	/** Where each townsperson stands, where the player stands to talk to them, and the step from them to the man who stands beside them. */
	FVector PersonFeet[LFTownspersonCount];
	FVector PersonStand[LFTownspersonCount];
	FVector PersonBeside[LFTownspersonCount];
	FVector StrangerFeet = FVector::ZeroVector;

	// --- Worked out once in Build ---------------------------------------------------------

	TArray<FVector> WalkToBar;
	FVector DeckViewFrom = FVector::ZeroVector;
	FVector DeckViewAt = FVector::ZeroVector;

	// --- What Refresh last applied, so calling it again costs nothing ----------------------

	FString SignTextShown;
	FString MachineLabelShown[LFManCount];
	bool bDrumTurns[LFManCount] = { true, true, true, true };
	bool bLookApplied = false;
	bool bLampLitApplied = true;
	/** -1 before the first Refresh, then 0 or 1. */
	int32 DoorsApplied = -1;
	int32 BucketsApplied = -1;

	TArray<FLFInteractPoint> Points;
	ELFLook CurrentLook = ELFLook::Dusk;
	bool bBuilt = false;
	bool bInLaundromat = false;
	bool bFightStaging = false;
	float BarTime = 0.0f;
	float OfficeTime = 0.0f;
	float WellTime = 0.0f;
	float PikeTime = 0.0f;
};
