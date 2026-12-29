#include "World/LFTelegraphSet.h"

#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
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

namespace LFTelegraphPrivate
{
	// Local origins recorded in SourceArt/Ferry/art/office.json.
	const FVector Shop(-650, 750, 0);
	const FVector Board = Shop + FVector(-250, 263, 161);
	const FVector FormsAt = Shop + FVector(-14, 17, 108.32);
	const FVector KeyAt = Shop + FVector(32, 20.55, 115.41);

	void Pendant(AActor* Owner, double X)
	{
		USpotLightComponent* Light = NewObject<USpotLightComponent>(Owner);
		Light->SetupAttachment(Owner->GetRootComponent());
		Light->SetWorldLocationAndRotation(Shop + FVector(X, -18, 214), FRotator(-60, 90, 0));
		Light->SetOuterConeAngle(LFTuning::BarPendantOuterAngle);
		Light->SetInnerConeAngle(LFTuning::BarPendantInnerAngle);
		Light->SetLightColor(FLinearColor(1.f, .68f, .4f));
		Light->SetIntensity(LFTuning::OfficePendantIntensity);
		Light->SetSourceRadius(LFTuning::BarPendantSourceRadius);
		Light->SetAttenuationRadius(LFTuning::OfficePendantRange);
		Light->SetCastShadows(true);
		Light->ShadowResolutionScale = LFTuning::BarPendantShadowScale;
		Owner->AddInstanceComponent(Light);
		Light->RegisterComponent();
	}

	UPointLightComponent* Fill(AActor* Owner, const FVector& At, float Intensity, float Radius)
	{
		UPointLightComponent* Light = LFShapeKit::AddPointLight(Owner, At, Intensity, Radius, FLinearColor(1, .79f, .59f));
		Light->SetCastShadows(false);
		Light->SetSourceRadius(24.f);
		return Light;
	}
}

FLFDeskMotion FLFDeskMotion::Sample(float Seconds, bool bQuiet)
{
	const float Beat = FMath::Fmod(Seconds, LFTuning::TelegraphPeriod);
	const auto Move = [Beat](float Start, float End, float Ramp)
	{
		return FMath::SmoothStep(Start, Start + Ramp, Beat) * (1.f - FMath::SmoothStep(End - Ramp, End, Beat));
	};
	FLFDeskMotion Result;
	if (!bQuiet)
	{
		Result.Press = Move(.59f,.81f,.069f) + Move(.93f,1.27f,.074f) + Move(1.43f,1.63f,.064f)
			+ Move(2.5f,2.72f,.069f) + Move(2.88f,3.22f,.078f);
	}
	Result.Square = Move(4.1f, 5.68f, .54f) + .29f * Move(5.82f, 6.33f, .19f);
	return Result;
}

void FLFTelegraphSet::Build(AActor* Owner, USceneComponent* Hinge)
{
	using namespace LFTelegraphPrivate;
	if (IsBuilt() || !Hinge) return;
	const TCHAR* Names[] = {
		TEXT("Shell"), TEXT("Front"), TEXT("Counter"), TEXT("Fittings"), TEXT("Cupboard"),
		TEXT("Leaf"), TEXT("Stock"), TEXT("Beyond"), TEXT("Board"), TEXT("Ink"),
		TEXT("Forms"), TEXT("Draft"), TEXT("Key"), TEXT("Lever"), TEXT("Post")
	};
	TMap<FName, UStaticMesh*> Kit;
	for (const TCHAR* Name : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Ferry/SM_Office%s.SM_Office%s"), Name, Name);
		UStaticMesh* Asset = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
		if (!Asset)
		{
			UE_LOG(LogLowFerry, Warning, TEXT("Using the blockout office. Missing %s"), *Path);
			return;
		}
		Kit.Add(FName(Name), Asset);
	}

	auto Place = [&](FName Key, const FVector& At, USceneComponent* Parent = nullptr)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Owner);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Kit.FindChecked(Key));
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetupAttachment(Parent ? Parent : Owner->GetRootComponent());
		Part->SetRelativeLocation(At);
		Owner->AddInstanceComponent(Part);
		Part->RegisterComponent();
		return Part;
	};
	for (const TCHAR* Name : {TEXT("Shell"), TEXT("Front"), TEXT("Counter"), TEXT("Fittings"),
		TEXT("Cupboard"), TEXT("Key"), TEXT("Post")})
	{
		Place(FName(Name), Shop);
	}
	Place(TEXT("Board"), Board);
	Ink = Place(TEXT("Ink"), Board);
	Ink->SetCastShadow(false);
	Draft = Place(TEXT("Draft"), Shop + FVector(119, 17, 108.05));
	Forms = Place(TEXT("Forms"), FormsAt);
	Lever = Place(TEXT("Lever"), KeyAt);
	Leaf = Place(TEXT("Leaf"), FVector::ZeroVector, Hinge);
	Stock = Place(TEXT("Stock"), Shop);
	Beyond = Place(TEXT("Beyond"), Shop);
	Beyond->SetCastShadow(false);
	Pendant(Owner, -237);
	Pendant(Owner, 96);
	Fill(Owner, Shop + FVector(-40, -61, 179), LFTuning::OfficeFillIntensity, 385.f);
	Fill(Owner, Board + FVector(0, -101, 49), LFTuning::OfficeBoardIntensity, 235.f);
	ShelfLight = Fill(Owner, Shop + FVector(270, 311, 168), LFTuning::SupplyIntensity, 212.f);
	ShelfLight->SetVisibility(false);

	if (Owner->GetWorld()->AllowAudioPlayback())
	{
		KeyDown = LoadObject<USoundWave>(nullptr, TEXT("/Game/Ferry/S_KeyDown.S_KeyDown"));
		KeyUp = LoadObject<USoundWave>(nullptr, TEXT("/Game/Ferry/S_KeyUp.S_KeyUp"));
		Falloff = NewObject<USoundAttenuation>(Owner);
		Falloff->Attenuation.AttenuationShapeExtents = FVector(230, 0, 0);
		Falloff->Attenuation.FalloffDistance = LFTuning::TelegraphReach;
	}
	UE_LOG(LogLowFerry, Display, TEXT("Telegraph ready. %d meshes, key sounds %s."), Kit.Num(), KeyDown && KeyUp ? TEXT("ready") : TEXT("off"));
}

UStaticMeshComponent* FLFTelegraphSet::FitBelt(USceneComponent* Axle) const
{
	if (!IsBuilt() || !Axle) return nullptr;
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Ferry/SM_OfficeBelt.SM_OfficeBelt"), nullptr, LOAD_NoWarn);
	if (!Mesh) return nullptr;
	UStaticMeshComponent* Belt = NewObject<UStaticMeshComponent>(Axle->GetOwner());
	Belt->SetStaticMesh(Mesh);
	Belt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Belt->SetGenerateOverlapEvents(false);
	Belt->SetCanEverAffectNavigation(false);
	Belt->SetupAttachment(Axle);
	Axle->GetOwner()->AddInstanceComponent(Belt);
	Belt->RegisterComponent();
	return Belt;
}

void FLFTelegraphSet::Refresh(const FLFNightRecord& Record)
{
	if (!IsBuilt()) return;
	Ink->SetVisibility(!Record.IsForgotten(ELFMan::Marrow));
	Draft->SetVisibility(Record.IsReturned(ELFMan::Marrow));
	Stock->SetVisibility(!Record.DoorsOpen());
	Beyond->SetVisibility(Record.DoorsOpen());
	if (Record.DoorsOpen()) InspectSupplies(false);
}

void FLFTelegraphSet::InspectSupplies(bool bInspect)
{
	if (!IsBuilt()) return;
	// Only the visible leaf moves for this shot. The passage stays blocked until the fight ends.
	const bool bPeek = bInspect && Stock->IsVisible();
	Leaf->SetRelativeRotation(FRotator(0, bPeek ? -115. : 0., 0));
	ShelfLight->SetVisibility(bPeek);
}

double FLFTelegraphSet::InteriorWeight(const FVector& Feet) const
{
	if (!IsBuilt()) return 0.;
	const FVector Here = Feet - LFTelegraphPrivate::Shop;
	if (FMath::Abs(Here.X) >= 400 || Here.Y <= -373 || Here.Y >= 300) return 0.;
	// Ease through the jamb along the only route in. Don't pull the view in on the street.
	return FMath::SmoothStep(-373., -188., Here.Y) * (1 - FMath::SmoothStep(202., 400., FMath::Abs(Here.X))
		* (1 - FMath::SmoothStep(-300., -221., Here.Y)));
}

bool FLFTelegraphSet::Inspecting() const
{
	return IsBuilt() && ShelfLight->IsVisible() && Leaf->GetRelativeRotation().Yaw < -100.;
}

bool FLFTelegraphSet::Matches(const FLFNightRecord& Record) const
{
	return IsBuilt() && Ink->IsVisible() == !Record.IsForgotten(ELFMan::Marrow)
		&& Draft->IsVisible() == Record.IsReturned(ELFMan::Marrow)
		&& Stock->IsVisible() == !Record.DoorsOpen() && Beyond->IsVisible() == Record.DoorsOpen()
		&& (!Record.DoorsOpen() || (!Inspecting() && Leaf->GetComponentRotation().Yaw < -150.));
}

void FLFTelegraphSet::Tick(float Seconds, const FVector& Player, bool bSpeaking, const FLFNightRecord& Record)
{
	using namespace LFTelegraphPrivate;
	if (!IsBuilt()) return;
	// Resume at the paper after an interruption. A held lever must always come back up.
	const bool bDown = Gesture.Press >= LFTuning::TelegraphContact;
	if (!bSpeaking) Work = FMath::Fmod(Work + Seconds, LFTuning::TelegraphPeriod);
	else if (Work < 3.5f) Work = 3.5f;
	Gesture = FLFDeskMotion::Sample(Work, bSpeaking || Record.DoorsOpen());
	Lever->SetRelativeRotation(FRotator(0, 0, Gesture.Press * LFTuning::TelegraphThrow));
	Forms->SetWorldLocationAndRotation(FormsAt + FVector(2.85, -2.3, 0) * Gesture.Square, FRotator(0, -5 * Gesture.Square, 0));

	const bool bNewDown = Gesture.Press >= LFTuning::TelegraphContact;
	if (bNewDown == bDown || !Falloff || FVector::DistSquared2D(Player, KeyAt) > FMath::Square(LFTuning::TelegraphReach)) return;
	if (USoundWave* Sound = bNewDown ? KeyDown.Get() : KeyUp.Get())
	{
		UGameplayStatics::PlaySoundAtLocation(Lever, Sound, KeyAt, FRotator::ZeroRotator,
			LFTuning::TelegraphGain, 1.f, 0.f, Falloff);
		UE_LOG(LogLowFerry, Verbose, TEXT("Telegraph key %s"), bNewDown ? TEXT("down") : TEXT("up"));
	}
}
