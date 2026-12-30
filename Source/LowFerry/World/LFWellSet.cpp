#include "World/LFWellSet.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "LowFerry.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "World/LFShapeKit.h"

const FVector FLFWellSet::Centre(-2000, 560, 0);
const FVector FLFWellSet::Keeper = Centre + FVector(300, -34, 0);
const FVector FLFWellSet::Carrier = Centre + FVector(185, 43, 0);

namespace LFWellPrivate
{
	// Local origins correspond to the exported pivots in the Blender set.
	const FVector Spindle(0, 0, 142);
	const FVector Bottom(0, -12, 28.7908);
	const FVector FirstPail(-150, -60, 29);
	const FVector GripAtRest(157, 0, -LFTuning::WellCrankRadius);
	constexpr double KnotHeight = 20.8;
	const double LooseLine = Spindle.Z - Bottom.Z - KnotHeight;

	UStaticMeshComponent* Place(UStaticMesh* Mesh, USceneComponent* Parent, const FVector& Local)
	{
		AActor* Owner = Parent->GetOwner();
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetupAttachment(Parent);
		Part->SetRelativeLocation(Local);
		Owner->AddInstanceComponent(Part);
		Part->RegisterComponent();
		return Part;
	}

	UStaticMesh* Mesh(const TCHAR* Key)
	{
		const FString Path = FString::Printf(TEXT("/Game/Ferry/SM_Well%s.SM_Well%s"), Key, Key);
		return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
	}
}

FLFWellMotion FLFWellMotion::Sample(float Seconds, bool bReturned)
{
	// On the return, hold the full bucket at the trip while he looks up the road.
	const float Delay = bReturned ? LFTuning::WellSecondLook : 0.f;
	const float Time = FMath::Fmod(Seconds, LFTuning::WellDrawSeconds + Delay);
	const auto Window = [Time](float Start, float End, float Ramp)
	{
		return FMath::SmoothStep(Start, Start + Ramp, Time) * (1.f - FMath::SmoothStep(End - Ramp, End, Time));
	};
	FLFWellMotion Motion;
	Motion.Turn = FMath::SmoothStep(.62f, 3.08f, Time) - FMath::SmoothStep(5.22f + Delay, 7.26f + Delay, Time);
	Motion.Tilt = Window(3.08f, 5.17f + Delay, .54f);
	Motion.Pour = Window(LFTuning::WellPourStart, 4.91f + Delay, .25f);
	Motion.Race = Window(3.49f, 5.08f + Delay, .29f);
	Motion.Stream = Window(3.94f, 5.57f + Delay, .32f);
	Motion.Watch = bReturned ? Window(2.56f, 6.73f, .8f) : 0.f;
	return Motion;
}

FQuat FLFWellMotion::Rotation() const
{
	return FQuat(FVector::ForwardVector, -Turn * 2. * UE_DOUBLE_PI);
}

FVector FLFWellMotion::Grip() const
{
	return FLFWellSet::Centre + LFWellPrivate::Spindle + Rotation().RotateVector(LFWellPrivate::GripAtRest);
}

double FLFWellMotion::Rise() const
{
	return Turn * LFTuning::WellLiftTravel;
}

void FLFWellSet::Build(AActor* Owner)
{
	using namespace LFWellPrivate;
	if (IsBuilt()) return;
	const TCHAR* Keys[] = {
		TEXT("Ring"), TEXT("Frame"), TEXT("Rail"), TEXT("Yard"), TEXT("Axle"), TEXT("Locked"),
		TEXT("Loose"), TEXT("Damp"), TEXT("Dry"), TEXT("Hoops"), TEXT("Water"), TEXT("Full"), TEXT("Trail"),
		TEXT("Overflow"), TEXT("Lift"), TEXT("Bail"), TEXT("Rope"), TEXT("Flume"), TEXT("Pour"),
		TEXT("Race"), TEXT("Stream"), TEXT("Spray"), TEXT("Crook")
	};
	// Resolve the complete landmark before hiding a single grey shape.
	TMap<FName, UStaticMesh*> Kit;
	for (const TCHAR* Key : Keys)
	{
		UStaticMesh* Asset = Mesh(Key);
		if (!Asset)
		{
			UE_LOG(LogLowFerry, Warning, TEXT("Using the blockout well. Missing SM_Well%s"), Key);
			return;
		}
		Kit.Add(FName(Key), Asset);
	}
	const TMap<FName, FVector> Pivots = {
		{TEXT("Axle"), Spindle}, {TEXT("Bail"), Bottom}, {TEXT("Lift"), Bottom},
		{TEXT("Rope"), FVector(0,-12,142)}, {TEXT("Pour"), FVector(0,-17.6,93.5)},
		{TEXT("Race"), FVector(18,-40,85)}, {TEXT("Stream"), FVector(-144,-59.1,76.7)},
		{TEXT("Spray"), FirstPail}, {TEXT("Crook"), FVector(329,-62,0)}
	};
	for (const auto& Entry : Kit)
	{
		const FVector* At = Pivots.Find(Entry.Key);
		Parts.Add(Entry.Key, Place(Entry.Value, Owner->GetRootComponent(), Centre + (At ? *At : FVector::ZeroVector)));
	}
	for (FName Key : {FName("Pour"), FName("Stream"), FName("Spray"), FName("Race"), FName("Trail"), FName("Water"), FName("Full")})
	{
		Parts[Key]->SetCastShadow(false);
	}
	Parts[TEXT("Crook")]->SetVisibility(false);
	for (const FVector& At : {FVector(122,-40,177), FVector(-122,-40,157)})
	{
		LFShapeKit::GuardCamera(Owner, Centre + At, FVector(12,12,20));
	}
	for (const FVector& At : {FVector(122,-59,172), FVector(-122,-60,146)})
	{
		UPointLightComponent* Light = LFShapeKit::AddPointLight(Owner, Centre + At, LFTuning::WellLampIntensity,
			LFTuning::WellLampRange, FLinearColor(1,.60f,.31f));
		Light->SetSourceRadius(16.f);
		Light->SetCastShadows(false);
	}
	UPointLightComponent* Bounce = LFShapeKit::AddPointLight(Owner, Centre + FVector(263,-155,176),
		LFTuning::WellBounceIntensity, LFTuning::WellBounceRange, FLinearColor(1.f,.81f,.66f));
	Bounce->SetSourceRadius(36.f);
	Bounce->SetCastShadows(false);
	if (Owner->GetWorld()->AllowAudioPlayback())
	{
		Creak = LoadObject<USoundWave>(nullptr, TEXT("/Game/Ferry/S_WellCreak.S_WellCreak"));
		Pour = LoadObject<USoundWave>(nullptr, TEXT("/Game/Ferry/S_WellPour.S_WellPour"));
		Drip = LoadObject<USoundWave>(nullptr, TEXT("/Game/Ferry/S_WellDrip.S_WellDrip"));
		Falloff = NewObject<USoundAttenuation>(Owner);
		Falloff->Attenuation.AttenuationShapeExtents = FVector(205,0,0);
		Falloff->Attenuation.FalloffDistance = LFTuning::WellHearing;
	}
	UE_LOG(LogLowFerry, Display, TEXT("Well ready. %d parts, water sounds %s."), Parts.Num(), Creak && Pour && Drip ? TEXT("ready") : TEXT("off"));
}

UStaticMeshComponent* FLFWellSet::FitDrum(USceneComponent* Axle, UStaticMeshComponent* Housing)
{
	if (!IsBuilt()) return nullptr;
	UStaticMeshComponent* Item = Recess(Axle, Housing, LFWellPrivate::Mesh(TEXT("Load")));
	if (Item) Parts.Add(TEXT("Load"), Item);
	return Item;
}

UStaticMeshComponent* FLFWellSet::Recess(USceneComponent* Axle, UStaticMeshComponent* Housing, UStaticMesh* Payload)
{
	using namespace LFWellPrivate;
	if (!Axle || !Housing || !Payload) return nullptr;
	UStaticMesh* Shell = Mesh(TEXT("Drum"));
	if (!Shell) return nullptr;
	// Cut a real recess while keeping the closed box for the player's collision.
	UStaticMeshComponent* Drum = Place(Shell, Axle->GetAttachParent(), Axle->GetRelativeLocation());
	Drum->SetRelativeRotation(Axle->GetRelativeRotation());
	Drum->SetMaterialByName(TEXT("Foolscap"), Housing->GetMaterial(0));
	Housing->SetHiddenInGame(true);
	Housing->SetCastShadow(false);
	UStaticMeshComponent* Item = Place(Payload, Axle, FVector::ZeroVector);
	// The walls, shell and payload must leave the horizon together.
	for (auto* Part : {Drum, Item})
	{
		Part->SetCullDistance(LFTuning::LaundryRange);
		Part->SetCastShadow(false);
	}
	return Item;
}

void FLFWellSet::Refresh(const FLFNightRecord& Night)
{
	if (!IsBuilt()) return;
	const bool bOpen = Night.DoorsOpen();
	const bool bDry = Night.IsForgotten(ELFMan::Reese);
	const bool bFull = Night.IsReturned(ELFMan::Reese);
	const int32 State = int32(bOpen) | (int32(bDry) << 1) | (int32(bFull) << 2);
	if (Applied == State) return;
	Applied = State;
	Parts[TEXT("Locked")]->SetVisibility(!bOpen);
	Parts[TEXT("Loose")]->SetVisibility(bOpen);
	Parts[TEXT("Dry")]->SetVisibility(bDry);
	Parts[TEXT("Damp")]->SetVisibility(!bDry);
	Parts[TEXT("Trail")]->SetVisibility(!bDry);
	Parts[TEXT("Water")]->SetVisibility(!bDry && !bFull);
	Parts[TEXT("Full")]->SetVisibility(bFull);
	Parts[TEXT("Overflow")]->SetVisibility(bFull);
	Work = Drop = 0.f;
	Draw = {};
	ApplyDraw();
}

void FLFWellSet::ApplyDraw()
{
	using namespace LFWellPrivate;
	const FVector Pivot = Centre + Bottom + FVector::UpVector * Draw.Rise();
	Parts[TEXT("Axle")]->SetRelativeRotation(Draw.Rotation());
	Parts[TEXT("Lift")]->SetWorldLocationAndRotation(Pivot, FQuat(FVector::ForwardVector, FMath::DegreesToRadians(LFTuning::WellTiltDegrees * Draw.Tilt)));
	Parts[TEXT("Bail")]->SetWorldLocation(Pivot);
	Parts[TEXT("Rope")]->SetRelativeScale3D(FVector(1,1,1 - Draw.Rise() / LooseLine));

	// The water reaches the trough, then the end of the spout, then the surface in the first pail.
	const auto Flow = [this](FName Key, double Amount, const FVector& Axis)
	{
		auto* Piece = Parts[Key].Get();
		Piece->SetVisibility(Amount > .018);
		if (Amount > .018) Piece->SetRelativeScale3D(FVector::OneVector + Axis * (Amount - 1));
	};
	Flow(TEXT("Pour"), Draw.Pour, FVector(1,0,0));
	Flow(TEXT("Race"), Draw.Race, FVector(1,1,1));
	Flow(TEXT("Stream"), Draw.Stream, FVector(0,1,0));
	Flow(TEXT("Spray"), Draw.Stream, FVector(.3,.3,1));
	if (Draw.Stream > .018f)
	{
		auto* Spray = Parts[TEXT("Spray")].Get();
		const double Rise = Parts[TEXT("Full")]->IsVisible() ? 4.85 : 0;
		Spray->SetWorldLocationAndRotation(Centre + FirstPail + FVector::UpVector * Rise, FRotator(0, Work * LFTuning::WellRippleSpeed, 0));
	}
}

void FLFWellSet::Tick(float Seconds, const FVector& Player, bool bSpeaking, bool bKeeper, bool bCarrier, const FLFNightRecord& Night)
{
	using namespace LFWellPrivate;
	if (!IsBuilt()) return;
	auto* Crook = Parts[TEXT("Crook")].Get();
	if (Crook->IsVisible() != bKeeper) Crook->SetVisibility(bKeeper);
	if (Night.IsForgotten(ELFMan::Reese)) return;
	const auto Sound = [&](USoundWave* Wave, FVector Here, float Gain, float Pitch = 1.f, float Start = 0.f)
	{
		if (Wave && Falloff && FVector::DistSquared2D(Player, Here) < FMath::Square(LFTuning::WellHearing))
		{
			UGameplayStatics::PlaySoundAtLocation(Crook, Wave, Here, FRotator::ZeroRotator, Gain, Pitch, Start, Falloff);
		}
	};
	if (bCarrier && Night.IsHere(ELFMan::Reese))
	{
		const bool bReturned = Night.IsReturned(ELFMan::Reese);
		const float Period = LFTuning::WellDrawSeconds + (bReturned ? LFTuning::WellSecondLook : 0.f);
		const float BeforeWork = Work;
		const FLFWellMotion Before = Draw;
		// Finish the lift before stopping for conversation. Never leave a stream hanging in air.
		if (!bSpeaking || Draw.Turn > 0) Work = FMath::Fmod(Work + Seconds, Period);
		Draw = FLFWellMotion::Sample(Work, bReturned);
		if (Before.Turn > 0 || Draw.Turn > 0) ApplyDraw();
		if (Before.Turn < .08f && Draw.Turn >= .08f) Sound(Creak, Centre + Spindle, LFTuning::WellCreakGain);
		if (Before.Turn > .89f && Draw.Turn <= .89f) Sound(Creak, Centre + Spindle, LFTuning::WellCreakGain * .65f, 1.12f);
		if (Before.Pour < .1f && Draw.Pour >= .1f)
		{
			Sound(Pour, Centre + FirstPail, LFTuning::WellPourGain);
		}
		// Sustain the extra spill through the longer hold, skipping the strike on the wood.
		constexpr float Spill = LFTuning::WellPourStart + LFTuning::WellSecondLook;
		if (bReturned && BeforeWork < Spill && Work >= Spill)
		{
			Sound(Pour, Centre + FirstPail, LFTuning::WellPourGain * .63f, .91f, .61f);
		}
	}
	const float BeforeDrop = Drop;
	Drop = FMath::Fmod(Drop + Seconds, LFTuning::WellDropSeconds);
	if (BeforeDrop < 1.3f && Drop >= 1.3f && Draw.Stream == 0)
	{
		Sound(Drip, Centre + FirstPail, LFTuning::WellDropGain);
	}
}

bool FLFWellSet::Matches(const FLFNightRecord& Night) const
{
	using namespace LFWellPrivate;
	if (!IsBuilt()) return false;
	const bool bOpen = Night.DoorsOpen();
	const bool bDry = Night.IsForgotten(ELFMan::Reese);
	const bool bFull = Night.IsReturned(ELFMan::Reese);
	const auto Visible = [this](FName Key) { return Parts.Contains(Key) && Parts[Key]->IsVisible(); };
	const FVector Actual = Parts[TEXT("Axle")]->GetComponentTransform().TransformPosition(GripAtRest);
	const double End = Parts[TEXT("Rope")]->GetComponentTransform().TransformPosition(FVector(0,0,-LooseLine)).Z;
	return Visible(TEXT("Locked")) == !bOpen && Visible(TEXT("Loose")) == bOpen
		&& Visible(TEXT("Damp")) == !bDry && Visible(TEXT("Dry")) == bDry && Visible(TEXT("Trail")) == !bDry
		&& Visible(TEXT("Water")) == (!bDry && !bFull) && Visible(TEXT("Full")) == bFull
		&& Visible(TEXT("Overflow")) == bFull && Visible(TEXT("Load")) == bDry
		&& Visible(TEXT("Pour")) == (Draw.Pour > .018f) && Visible(TEXT("Race")) == (Draw.Race > .018f)
		&& Visible(TEXT("Stream")) == (Draw.Stream > .018f) && Visible(TEXT("Spray")) == (Draw.Stream > .018f)
		&& Actual.Equals(Draw.Grip(), .03) && FMath::Abs(End - Parts[TEXT("Bail")]->GetComponentLocation().Z - KnotHeight) < .03
		&& (Night.IsHere(ELFMan::Reese) || (Draw.Turn == 0 && Draw.Stream == 0));
}
