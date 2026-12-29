#pragma once

#include "CoreMinimal.h"
#include "LFFerryAudio.generated.h"

class AActor;
class ALFPlayerCharacter;
class UAudioComponent;
class USoundWave;
struct FLFFightEvent;
struct FLFFightTracer;
enum class ELFProp : uint8;

/** A listener mix for the gangway and deck. The sounds follow the recorded shot and
 * its tracer. No cue is allowed to spend a round, hold an input or set a fact. */
USTRUCT()
struct FLFFerryAudio
{
	GENERATED_BODY()

	void Build(AActor* Owner);
	void Draw();
	void Strike(ELFProp Prop, bool bChanged) const;
	void Respond(const FLFFightEvent& Event, const FLFFightTracer* Tracer);
	void Tick(float Seconds, const ALFPlayerCharacter* Player, bool bStill);
	void Silence();
	/** One sound from the kit, if it is loaded. Nothing plays during a hush. */
	void Play(FName Key, float Gain, float Pitch = 1.0f) const;
	/** Real seconds of nothing at all: the wind too. */
	void Hush(float Seconds);

private:
	struct FCue
	{
		FName Key;
		float Remaining;
		float Gain;
		float Pitch;
	};
	float HushLeft = 0.0f;

	UPROPERTY() TMap<FName, TObjectPtr<USoundWave>> Library;
	UPROPERTY() TObjectPtr<UAudioComponent> Air;
	UPROPERTY() TObjectPtr<UAudioComponent> Pulse;
	TArray<FCue> Pending;
	int32 Contact = INDEX_NONE;
	float Airborne = 0.0f;
	bool bPalmLanded = false;
	FVector LastFeet = FVector::ZeroVector;
	float AirLevel = 0.0f;
	float PulseLevel = 0.0f;
};
