#include "World/LFPikeHouse.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "LowFerry.h"
#include "Materials/MaterialInterface.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "World/LFShapeKit.h"
#include "World/LFWellSet.h"

const FVector FLFPikeHouse::Centre(-600,-750,0);
const FVector FLFPikeHouse::Hester = Centre + FVector(-174,195,1);
const FVector FLFPikeHouse::Odell = Centre + FVector(-76,178,1);
const FVector FLFPikeHouse::Lamp = Centre + FVector(-220,242,94);
const FVector FLFPikeHouse::Print = Centre + FVector(35,267.4,145);

namespace LFPikePrivate
{
	UStaticMesh* Load(const TCHAR* Key)
	{
		const FString Path = FString::Printf(TEXT("/Game/Ferry/SM_Pike%s.SM_Pike%s"), Key, Key);
		return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
	}
}

UStaticMesh* FLFPikeHouse::CapMesh()
{
	return LFPikePrivate::Load(TEXT("Cap"));
}

FLFPikeMotion FLFPikeMotion::Sample(float Work, float Visit, bool bHome, bool bReturned)
{
	FLFPikeMotion M;
	const float Stitch = FMath::Fmod(Work, LFTuning::PikeSewCycle);
	M.Mend = .5f + .5f * FMath::Sin(Work * 4.9f);
	M.Tend = FMath::SmoothStep(3.7f,4.65f,Stitch) - FMath::SmoothStep(6.27f,7.31f,Stitch);
	M.Straighten = FMath::SmoothStep(4.72f,5.54f,Stitch);
	if (!bHome || Visit < 0) return M;

	const auto Ramp = [Visit](float A, float B) { return FMath::SmoothStep(A, B, Visit); };
	// He lifts the peak clear before moving it forward. The return diverges at his fingers.
	M.Seek = Ramp(.08f,.22f) - (bReturned ? Ramp(1.67f,1.89f) : Ramp(.73f,.97f));
	M.Meet = Ramp(.27f,.86f) - (bReturned ? Ramp(2.02f,2.71f) : Ramp(1.1f,1.68f));
	M.Touch = Ramp(.32f,1.28f) - (bReturned ? Ramp(2.52f,3.43f) : Ramp(3.45f,4.32f));
	M.Reach = Ramp(.77f,2.54f) - (bReturned ? Ramp(4.13f,5.52f) : 0.f);
	if (bReturned)
	{
		// He has decided before his fingers come away from the peak.
		// Let her wait for a moment after he has already dropped his hand.
		M.Road = Ramp(1.87f,2.07f);
		M.LookUp = Ramp(.37f,.89f) - Ramp(3.02f,4.16f);
		M.Wait = Ramp(1.7f,2.49f) - Ramp(4.12f,5.35f);
		M.Sit = Ramp(3.53f,5.15f);
	}
	else
	{
		M.CheckHand = Ramp(.79f,.93f) - Ramp(1.65f,2.13f);
		M.LookUp = Ramp(2.54f,2.94f) - Ramp(3.78f,4.56f);
		M.Lift = Ramp(1.27f,1.94f);
		M.Pass = Ramp(1.77f,3.22f);
		M.Release = Ramp(3.48f,4.51f);
		M.Settle = Ramp(4.32f,5.72f);
	}
	return M;
}

FTransform FLFPikeMotion::InHands() const
{
	// A shared world-space target avoids a one-frame jump when the grip changes sides.
	const FVector Offer = FLFPikeHouse::Centre + FVector(-124,221,125);
	const FVector AtApron = FLFPikeHouse::Centre + FVector(-166,235,98.2);
	// Turn the peak towards Hester so his elbow stays bent until she takes the weight.
	const FRotator Tilt(-5 * (1-Settle), 221 - 129 * Settle, -17 * (1-Settle));
	return FTransform(Tilt, FMath::Lerp(Offer, AtApron, double(Settle)) + FVector(-6*Release*(1-Settle), 0, 5*Release*(1-Settle)));
}

void FLFPikeHouse::Build(AActor* Owner)
{
	if (IsBuilt()) return;
	const TCHAR* Keys[] = {TEXT("Shell"), TEXT("Porch"), TEXT("Roof"), TEXT("Linen"), TEXT("Furniture"),
		TEXT("Frame"), TEXT("Print"), TEXT("Lamp"), TEXT("Chimney"), TEXT("Flame"), TEXT("Sewing")};
	TMap<FName, UStaticMesh*> Kit;
	for (const TCHAR* Key : Keys)
	{
		UStaticMesh* Piece = LFPikePrivate::Load(Key);
		if (!Piece)
		{
			UE_LOG(LogLowFerry, Warning, TEXT("Using blockout home. Missing SM_Pike%s"), Key);
			return;
		}
		Kit.Add(FName(Key), Piece);
	}
	Pair = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Family/M_Pikes.M_Pikes"));
	Solo = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Family/M_Solo.M_Solo"));
	BothPrint = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Family/T_Pikes.T_Pikes"));
	OnePrint = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Family/T_Solo.T_Solo"));
	if (!Pair || !Solo || !BothPrint || !OnePrint || !CapMesh()) return;

	auto Place = [&](FName Key, const FVector& At, bool bShadows = true)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetStaticMesh(Kit.FindChecked(Key));
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetupAttachment(Owner->GetRootComponent());
		Part->SetRelativeLocation(At);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(bShadows);
		Owner->AddInstanceComponent(Part);
		Part->RegisterComponent();
		return Part;
	};
	for (const TCHAR* Key : {TEXT("Shell"),TEXT("Porch"),TEXT("Roof"),TEXT("Linen"),TEXT("Furniture"),TEXT("Frame"),TEXT("Sewing")})
	{
		Place(Key,Centre);
	}
	Frame = Place(TEXT("Print"), Print, false);
	Burner = Place(TEXT("Lamp"), Lamp);
	Place(TEXT("Chimney"), Lamp, false);
	Flame = Place(TEXT("Flame"), Lamp + FVector(0,0,24.56), false);
	auto Glow = [&](FVector At, float Intensity, float Radius, FLinearColor Tint, float Size)
	{
		UPointLightComponent* Point = LFShapeKit::AddPointLight(Owner, At, Intensity, Radius, Tint);
		Point->SetSourceRadius(Size);
		Point->SetSpecularScale(.12f);
		Point->SetCastShadows(false);
		return Point;
	};
	Light = Glow(Lamp + FVector(0,0,30), LFTuning::PikeFlameIntensity, LFTuning::PikeFlameRadius, {1.f,.48f,.152f}, 9.f);
	Glow(Centre+FVector(-131,347,191), LFTuning::PikeWindowIntensity, LFTuning::PikeWindowRadius, {1.f,.77f,.56f}, 34.f);
	Glow(Centre+FVector(28,34,248), LFTuning::PikeInteriorIntensity, LFTuning::PikeInteriorRadius, {1.f,.68f,.39f}, 48.f);
	LFShapeKit::GuardCamera(Owner, Lamp+FVector(0,0,25), FVector(10,10,27));
	if (Owner->GetWorld()->AllowAudioPlayback())
	{
		WickSound = LoadObject<USoundWave>(nullptr, TEXT("/Game/Ferry/S_PikeWick.S_PikeWick"));
		BrimSound = LoadObject<USoundWave>(nullptr, TEXT("/Game/Ferry/S_PikeBrim.S_PikeBrim"));
		CapSound = LoadObject<USoundWave>(nullptr, TEXT("/Game/Ferry/S_PikeCap.S_PikeCap"));
		SeatSound = LoadObject<USoundWave>(nullptr, TEXT("/Game/Ferry/S_PikeSeat.S_PikeSeat"));
		Falloff = NewObject<USoundAttenuation>(Owner);
		Falloff->Attenuation.AttenuationShapeExtents = FVector(190,0,0);
		Falloff->Attenuation.FalloffDistance = LFTuning::PikeHearing;
	}
	UE_LOG(LogLowFerry, Display, TEXT("Pike house ready. Window and deck lights independent. Room sounds %s."),
		WickSound && BrimSound && CapSound && SeatSound ? TEXT("ready") : TEXT("off"));
}

UStaticMeshComponent* FLFPikeHouse::FitDrum(USceneComponent* Axle, UStaticMeshComponent* Housing)
{
	if (!IsBuilt()) return nullptr;
	Load = FLFWellSet::Recess(Axle, Housing, CapMesh());
	if (Load)
	{
		// Axle local X is up. Tip the peak towards the glass without crossing the rim.
		Load->SetRelativeLocationAndRotation(FVector(-1,0,-13.4), FRotator(62,12,37));
		Load->SetRelativeScale3D(FVector(1.06));
	}
	return Load;
}

void FLFPikeHouse::Refresh(const FLFNightRecord& Night)
{
	if (!IsBuilt()) return;
	UMaterialInterface* Image = Night.IsForgotten(ELFMan::Pike) ? Solo.Get() : Pair.Get();
	if (Frame->GetMaterial(0) != Image) Frame->SetMaterial(0, Image);
	// Neither answering the phone nor refreshing a prompt restarts a homecoming.
	const int32 Key = Night.Night * 4 + (Night.IsReturned(ELFMan::Pike) ? 3 : Night.IsHere(ELFMan::Pike) ? 2 : Night.IsForgotten(ELFMan::Pike) ? 1 : 0);
	if (Key != LastVisit)
	{
		LastVisit = Key;
		Visit = -1;
		Work = 0;
		Action = {};
	}
}

void FLFPikeHouse::Tick(float Seconds, const FVector& Player, const FVector& Facing, bool bTalking, const FLFNightRecord& Night)
{
	if (!IsBuilt()) return;
	const bool bHome = Night.IsHere(ELFMan::Pike);
	const bool bReturned = Night.IsReturned(ELFMan::Pike);
	const FVector ToWindow = .5 * (Hester + Odell) - Player;
	const bool bAtSash = ToWindow.SizeSquared2D() < FMath::Square(LFTuning::PikeApproach)
		&& Player.Y > -460 && FMath::Abs(Player.X-Hester.X) < 403
		&& FVector::DotProduct(Facing.GetSafeNormal2D(), ToWindow.GetSafeNormal2D()) > .79;
	if (Visit < 0 && (bAtSash || bTalking))
	{
		Visit = 0;
	}
	else if (Visit >= 0)
	{
		Visit = FMath::Min(Visit + Seconds, LFTuning::PikeVisitDuration);
	}
	// On homecoming the cap occupies both hands. Resume the sewing only after a refused offer.
	if (!bHome || (bReturned && Visit > 5.52f)) Work += Seconds;
	const FLFPikeMotion Before = Action;
	Action = FLFPikeMotion::Sample(Work, Visit, bHome, bReturned);
	// Take the contacts from the same motion as the hands, even on a long frame.
	if (Falloff && FVector::DistSquared2D(Player, Hester) < FMath::Square(LFTuning::PikeHearing))
	{
		auto Contact = [&](float Old, float Now, float Mark, USoundWave* Wave, const FVector& At, float Gain)
		{
			if (Wave && Old < Mark && Now >= Mark)
			{
				UGameplayStatics::PlaySoundAtLocation(Burner, Wave, At, FRotator::ZeroRotator, Gain, 1.f, 0.f, Falloff);
				UE_LOG(LogLowFerry, Verbose, TEXT("Pike contact %s"), *Wave->GetName());
			}
		};
		Contact(Before.Straighten, Action.Straighten, .36f, WickSound, Lamp + FVector(0,0,22), LFTuning::PikeWickGain);
		Contact(Before.Touch, Action.Touch, .96f, BrimSound, Odell + FVector(0,16,168), LFTuning::PikeBrimGain);
		Contact(Before.Settle, Action.Settle, .87f, CapSound, Action.InHands().GetLocation(), LFTuning::PikeCapGain);
		Contact(Before.Sit, Action.Sit, .82f, SeatSound, Odell + FVector(0,-21,45), LFTuning::PikeSeatGain);
	}
	FlameTime += Seconds;
	const float Flicker = FMath::Sin(FlameTime*5.3f) + .42f*FMath::Sin(FlameTime*11.7f);
	Flame->SetRelativeScale3D(FVector(1,1,1+.059*Flicker));
	Flame->SetRelativeRotation(FRotator(2.3*Flicker,0,0));
	// Turn the brass, never the light. A dressing motion cannot put it out.
	const float Turn = FMath::FloorToInt(Work / LFTuning::PikeSewCycle) % 2 ? 1 - Action.Straighten : Action.Straighten;
	Burner->SetRelativeRotation(FRotator(0,11*Turn,0));
}

UTexture2D* FLFPikeHouse::Photograph() const
{
	return Frame && Frame->GetMaterial(0) == Solo.Get() ? OnePrint.Get() : BothPrint.Get();
}

bool FLFPikeHouse::Matches(const FLFNightRecord& Night) const
{
	const bool bForgotten = Night.IsForgotten(ELFMan::Pike);
	return IsBuilt() && Light && Light->IsVisible() && Light->Intensity > 0 && Flame->IsVisible()
		&& Load && Load->IsVisible() == bForgotten
		&& Frame->GetMaterial(0) == (bForgotten ? Solo.Get() : Pair.Get())
		&& Photograph() == (bForgotten ? OnePrint.Get() : BothPrint.Get());
}
