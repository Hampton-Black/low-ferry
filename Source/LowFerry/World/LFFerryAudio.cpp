#include "World/LFFerryAudio.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Fight/LFFightDirector.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "LowFerry.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Player/LFPlayerCharacter.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFTuning.h"
#include "Sound/SoundWave.h"

namespace LFFerryAudioPrivate
{
	UAudioComponent* Loop(AActor* Owner, USoundWave* Wave)
	{
		UAudioComponent* Voice = NewObject<UAudioComponent>(Owner);
		Voice->SetAutoActivate(false);
		Voice->bStopWhenOwnerDestroyed = true;
		Voice->bAutoDestroy = false;
		Voice->bAllowSpatialization = false;
		Voice->SetSound(Wave);
		Voice->SetupAttachment(Owner->GetRootComponent());
		Owner->AddInstanceComponent(Voice);
		Voice->RegisterComponent();
		return Voice;
	}

	void Mix(UAudioComponent* Voice, float& Level, float Target, float Seconds)
	{
		const float Next = FMath::FInterpConstantTo(Level, Target, Seconds,
			LFTuning::FerryWindLevel / LFTuning::FerryBreathBlend);
		if (Next == Level) return;
		Level = Next;
		if (Level <= 0.0f)
		{
			Voice->Stop();
			return;
		}
		Voice->SetVolumeMultiplier(Level);
		if (!Voice->IsPlaying()) Voice->Play();
	}
}

void FLFFerryAudio::Build(AActor* Owner)
{
	if (!Owner->GetWorld()->AllowAudioPlayback() || FParse::Param(FCommandLine::Get(), TEXT("nosound"))) return;
	const TCHAR* Names[] = {
		TEXT("Air"), TEXT("Pulse"), TEXT("Breath"), TEXT("Draw"), TEXT("Hammer"),
		TEXT("Boot0"), TEXT("Boot1"), TEXT("Boot2"), TEXT("Boot3"), TEXT("Shot"),
		TEXT("Reply"), TEXT("Bend"), TEXT("Bell"), TEXT("Winch"), TEXT("Release"),
		TEXT("Chain"), TEXT("Glass"), TEXT("Wood"), TEXT("Drop")
	};
	for (const TCHAR* Key : Names)
	{
		const FString Path = FString::Printf(TEXT("/Game/Ferry/S_%s.S_%s"), Key, Key);
		if (USoundWave* Sound = LoadObject<USoundWave>(nullptr, *Path, nullptr, LOAD_NoWarn))
		{
			Library.Add(FName(Key), Sound);
		}
		else
		{
			UE_LOG(LogLowFerry, Warning, TEXT("Missing ferry sound %s"), *Path);
		}
	}
	if (Library.Contains(TEXT("Air")) && Library.Contains(TEXT("Pulse")))
	{
		Air = LFFerryAudioPrivate::Loop(Owner, Library[TEXT("Air")]);
		Pulse = LFFerryAudioPrivate::Loop(Owner, Library[TEXT("Pulse")]);
		UE_LOG(LogLowFerry, Display, TEXT("Ferry audio ready. %d sounds."), Library.Num());
	}
}

void FLFFerryAudio::Play(FName Key, float Gain, float Pitch) const
{
	if (!Air || HushLeft > 0.0f) return;
	if (USoundWave* Sound = Library.FindRef(Key))
	{
		UGameplayStatics::PlaySound2D(Air, Sound, Gain, Pitch);
		UE_LOG(LogLowFerry, Verbose, TEXT("Ferry cue %s"), *Key.ToString());
	}
}

void FLFFerryAudio::Draw()
{
	if (Air) Play(TEXT("Draw"), 0.41f);
}

void FLFFerryAudio::Strike(ELFProp Prop, bool bChanged) const
{
	if (!Air) return;
	switch (Prop)
	{
	case ELFProp::Bell: Play(TEXT("Bell"), 0.62f); break;
	case ELFProp::Lamp: Play(TEXT("Glass"), 0.64f); break;
	case ELFProp::Winch: Play(bChanged ? TEXT("Release") : TEXT("Winch"), 0.56f); break;
	case ELFProp::AnchorChain: Play(TEXT("Chain"), 0.59f); break;
	case ELFProp::Cover:
	case ELFProp::Deck:
	case ELFProp::Wheelhouse:
	case ELFProp::Other: Play(TEXT("Wood"), 0.35f); break;
	default: break;
	}
}

void FLFFerryAudio::Respond(const FLFFightEvent& Event, const FLFFightTracer* Tracer)
{
	if (!Air) return;
	switch (Event.Type)
	{
	case ELFFightEventType::WentStill: Play(TEXT("Breath"), 0.47f); break;
	case ELFFightEventType::DryFire: Play(TEXT("Hammer"), 0.58f); break;
	case ELFFightEventType::Fired:
		Play(TEXT("Shot"), 0.71f, 1.0f + (Event.Shot.Chamber - 2) * 0.012f);
		if (Event.Shot.bBent) Play(TEXT("Bend"), 0.41f);
		if (Event.Shot.End == ELFShotEnd::Disarmed)
		{
			const float Travel = Tracer ? Tracer->Travel : 0.0f;
			Pending.Add({TEXT("Drop"), Travel + LFTuning::FerryDropSeconds, 0.39f, 1.05f});
		}
		break;
	case ELFFightEventType::ManFired:
		Play(TEXT("Reply"), 0.32f, 0.91f + 0.05f * Event.Man);
		break;
	case ELFFightEventType::ManBackedDown:
		Pending.Add({TEXT("Drop"), LFTuning::FerryDropSeconds, 0.30f, 0.92f + 0.047f * Event.Man});
		break;
	case ELFFightEventType::Restarted:
		Pending.Reset();
		Draw();
		break;
	default: break;
	}
}

void FLFFerryAudio::Tick(float Seconds, const ALFPlayerCharacter* Player, bool bStill)
{
	if (!Air) return;
	if (!Player)
	{
		Silence();
		return;
	}
	if (HushLeft > 0.0f)
	{
		HushLeft -= Seconds;
		return;
	}
	for (int32 I = 0; I < Pending.Num();)
	{
		FCue& Cue = Pending[I];
		Cue.Remaining -= Seconds;
		if (Cue.Remaining <= 0.0f)
		{
			Play(Cue.Key, Cue.Gain, Cue.Pitch);
			Pending.RemoveAt(I, 1, EAllowShrinking::No);
		}
		else ++I;
	}

	const FVector Feet = Player->GetFeetLocation();
	const FBox2D Floor = LFDeck::FloorBounds();
	const FVector Bottom = LFDeck::GangwayBottom();
	const bool bOnGangway = Feet.X >= Bottom.X && Feet.X < Floor.Min.X && FMath::Abs(Feet.Y - Bottom.Y) <= LFDeck::GangwayWidth * 0.5;
	const bool bAboard = Feet.X >= Floor.Min.X && Feet.X <= Floor.Max.X + LFTuning::SaloonDepth + 40.0
		&& Feet.Y >= Floor.Min.Y && Feet.Y <= Floor.Max.Y && Feet.Z > LFDeck::FloorZ - 10.0;
	// Only the immediate approach and boat get this bed. Walk well away and the
	// looping voices stop. No wind or pulse can follow him into the laundromat.
	FBox2D Reach = Floor;
	Reach.Min.X = Bottom.X;
	Reach.Max.X += LFTuning::SaloonDepth;
	const float Distance = FMath::Sqrt(Reach.ComputeSquaredDistanceToPoint(FVector2D(Feet)));
	const float Approach = 1.0f - FMath::SmoothStep(0.0f, LFTuning::FerryWindReach, Distance);
	const float Inside = bAboard ? 1.0f - 0.64f * FMath::SmoothStep(0.f, 260.f, float(Feet.X - Floor.Max.X)) : 1.0f;
	const float Wind = LFTuning::FerryWindLevel * Approach * Inside * (bStill ? 0.14f : 1.0f);
	LFFerryAudioPrivate::Mix(Air, AirLevel, Wind, Seconds);
	LFFerryAudioPrivate::Mix(Pulse, PulseLevel, bStill ? LFTuning::FerryPulseLevel : 0.0f, Seconds);

	// The same gait phase advances for both camera choices, including strafes,
	// and stops when the capsule is blocked. A teleport cannot produce a footfall.
	const int32 Plant = Player->FootContact();
	const float Speed = Player->GetVelocity().Size2D();
	const bool bWood = bOnGangway || bAboard;
	const bool bOver = Player->IsVaulting();
	const bool bAir = bOver || Player->GetCharacterMovement()->IsFalling();
	const bool bLanded = !bAir && Airborne > .19f && FVector::DistSquared(Feet, LastFeet) < FMath::Square(100.);
	if (!bOver) bPalmLanded = false;
	if (bWood && bOver && !bPalmLanded && Player->VaultPhase() >= (Player->IsRunningVault() ? .28f : .39f))
	{
		Play(TEXT("Boot2"), LFTuning::FerryStepLevel * .54f, 1.26f);
		bPalmLanded = true;
	}
	Airborne = bAir ? Airborne + Seconds : 0.f;
	LastFeet = Feet;
	if (bWood && bLanded)
	{
		Play(TEXT("Boot0"), LFTuning::FerryStepLevel * 1.21f, .81f);
		Pending.Add({TEXT("Boot3"), .07f, LFTuning::FerryStepLevel * .69f, .94f});
	}
	else if (Plant != INDEX_NONE && Contact != INDEX_NONE && Plant != Contact && bWood
		&& Speed > LFTuning::StillMaxSpeed && Player->GetCharacterMovement()->IsMovingOnGround())
	{
		const FName Boots[] = {TEXT("Boot0"), TEXT("Boot1"), TEXT("Boot2"), TEXT("Boot3")};
		const float Run = FMath::SmoothStep(LFTuning::JogStartSpeed, LFTuning::JogFullSpeed, Speed);
		const float Level = (1.0f + Run * 0.29f) * (1.0f - .49f * Player->LowPose());
		Play(Boots[Plant % 4], LFTuning::FerryStepLevel * Level, (bOnGangway ? 0.86f : 0.96f) + Run * 0.12f);
	}
	Contact = Plant;
}

void FLFFerryAudio::Hush(float Seconds)
{
	Silence();
	HushLeft = Seconds;
}

void FLFFerryAudio::Silence()
{
	if (!Air) return;
	if (AirLevel > 0.0f) Air->Stop();
	if (PulseLevel > 0.0f) Pulse->Stop();
	AirLevel = PulseLevel = 0.0f;
	Contact = INDEX_NONE;
	Airborne = 0.f;
	bPalmLanded = false;
	Pending.Reset();
}
