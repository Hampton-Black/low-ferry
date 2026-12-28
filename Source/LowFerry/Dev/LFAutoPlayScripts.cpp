#include "Dev/LFAutoPlaySubsystem.h"

#include "GameFramework/PlayerController.h"
#include "LowFerry.h"
#include "Player/LFPlayerCharacter.h"

namespace
{
	FLFAutoStep Wait(const TCHAR* Name, double Seconds)
	{
		FLFAutoStep Step;
		Step.Name = Name;
		Step.TimeoutSeconds = Seconds + 30.0;
		Step.Run = [Seconds](ULFAutoPlaySubsystem&, double StepSeconds) { return StepSeconds >= Seconds; };
		return Step;
	}

	FLFAutoStep Do(const TCHAR* Name, TFunction<void(ULFAutoPlaySubsystem&)> Action)
	{
		FLFAutoStep Step;
		Step.Name = Name;
		Step.Run = [Action = MoveTemp(Action)](ULFAutoPlaySubsystem& Auto, double) { Action(Auto); return true; };
		return Step;
	}

	/** Proves the toolchain: the town builds, the player stands on it, and both cameras render. */
	void BuildSmoke(TArray<FLFAutoStep>& Out)
	{
		// The first run compiles shaders; give the picture time to settle.
		Out.Add(Wait(TEXT("settle"), 6.0));
		Out.Add(Do(TEXT("third-person"), [](ULFAutoPlaySubsystem& Auto)
		{
			ALFPlayerCharacter* Player = Auto.GetPlayer();
			Auto.Check(Player->GetActorLocation().Z > 0.0 && Player->GetActorLocation().Z < 400.0, TEXT("player is not standing on the ground"));
			Auto.Check(!Player->IsFirstPerson(), TEXT("should start in third person"));
			FVector AimOrigin, AimDirection;
			Player->GetAim(AimOrigin, AimDirection);
			UE_LOG(LogLowFerry, Display, TEXT("SMOKE player=%s camera=%s aim=%s scale=%s"),
				*Player->GetActorLocation().ToString(), *AimOrigin.ToString(), *AimDirection.ToString(), *Player->GetActorScale3D().ToString());
			Auto.Shot(TEXT("third_person"));
		}));
		Out.Add(Do(TEXT("overview"), [](ULFAutoPlaySubsystem& Auto)
		{
			const FVector At = Auto.GetPlayer()->GetActorLocation();
			Auto.ShotFrom(TEXT("overview"), At + FVector(-900.0, 600.0, 700.0), At + FVector(400.0, 0.0, 0.0));
		}));
		Out.Add(Do(TEXT("switch-camera"), [](ULFAutoPlaySubsystem& Auto) { Auto.GetPlayer()->SetFirstPerson(true); }));
		Out.Add(Wait(TEXT("settle-first-person"), 1.0));
		Out.Add(Do(TEXT("first-person"), [](ULFAutoPlaySubsystem& Auto)
		{
			Auto.Check(Auto.GetPlayer()->IsFirstPerson(), TEXT("camera did not switch"));
			Auto.Shot(TEXT("first_person"));
		}));
	}
}

bool LFBuildAutoPlayScript(const FString& ScriptName, TArray<FLFAutoStep>& Out)
{
	if (ScriptName == TEXT("smoke"))
	{
		BuildSmoke(Out);
		return true;
	}
	return false;
}
