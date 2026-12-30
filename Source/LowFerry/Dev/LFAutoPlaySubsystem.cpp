#include "Dev/LFAutoPlaySubsystem.h"

#include "Audio.h"
#include "AudioDevice.h"
#include "AudioDeviceHandle.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LowFerry.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Player/LFPlayerCharacter.h"
#include "UnrealClient.h"

bool ULFAutoPlaySubsystem::IsRequested()
{
	FString Script;
	return FParse::Value(FCommandLine::Get(), TEXT("AutoPlay="), Script) && !Script.IsEmpty();
}

bool ULFAutoPlaySubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return IsRequested();
}

void ULFAutoPlaySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FParse::Value(FCommandLine::Get(), TEXT("AutoPlay="), ScriptName);
	bProfile = FParse::Param(FCommandLine::Get(), TEXT("LFProfile"));

	// The keys script presses real keys, so the game must bind them as it does for a person.
	// The controller and the pawn read this switch when they are made, which is after this.
	if ((ScriptName == TEXT("keys") || ScriptName == TEXT("traversal")) && !FParse::Param(FCommandLine::Get(), TEXT("AutoPlayRealInput")))
	{
		FCommandLine::Append(TEXT(" -AutoPlayRealInput"));
	}

	if (!LFBuildAutoPlayScript(ScriptName, Steps))
	{
		Failures.Add(FString::Printf(TEXT("unknown script '%s'"), *ScriptName));
	}

	IFileManager::Get().DeleteDirectory(*GetOutputDir(), false, true);
	IFileManager::Get().MakeDirectory(*GetOutputDir(), true);

	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ULFAutoPlaySubsystem::Tick), 0.0f);
	UE_LOG(LogLowFerry, Display, TEXT("AUTOPLAY start script=%s steps=%d"), *ScriptName, Steps.Num());
}

void ULFAutoPlaySubsystem::Deinitialize()
{
	FTSTicker::RemoveTicker(TickHandle);
	Super::Deinitialize();
}

FString ULFAutoPlaySubsystem::GetOutputDir() const
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("AutoPlay") / ScriptName);
}

UWorld* ULFAutoPlaySubsystem::GetGameWorld() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetWorld() : nullptr;
}

APlayerController* ULFAutoPlaySubsystem::GetPlayerController() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetFirstLocalPlayerController(GetGameWorld()) : nullptr;
}

ALFPlayerCharacter* ULFAutoPlaySubsystem::GetPlayer() const
{
	const APlayerController* PlayerController = GetPlayerController();
	return PlayerController ? Cast<ALFPlayerCharacter>(PlayerController->GetPawn()) : nullptr;
}

void ULFAutoPlaySubsystem::Shot(const FString& Name)
{
	++ShotCount;
	PendingShot = GetOutputDir() / FString::Printf(TEXT("%02d_%s.png"), ShotCount, *Name);
	ShotWaitFrames = 0;
	// Inspection cameras frame the artwork alone. Player views keep the HUD.
	const bool bArtView = ScriptName == TEXT("haldane") || ScriptName == TEXT("ferry") || ScriptName == TEXT("bell")
		|| ScriptName == TEXT("traversal") || ScriptName == TEXT("family") || ScriptName == TEXT("wire") || ScriptName == TEXT("well") || ScriptName == TEXT("pike")
		|| ScriptName == TEXT("street");
	const bool bShowUI = ScriptName != TEXT("animation") && (!bArtView || !OverviewCamera.IsValid());
	FScreenshotRequest::RequestScreenshot(PendingShot, bShowUI, /*bAddFilenameSuffix*/ false);
	UE_LOG(LogLowFerry, Display, TEXT("AUTOPLAY shot %s"), *PendingShot);
}

void ULFAutoPlaySubsystem::ShotFrom(const FString& Name, const FVector& From, const FVector& LookAt, float Fov, int32 SettleFrames)
{
	UWorld* World = GetGameWorld();
	APlayerController* PlayerController = GetPlayerController();
	if (!World || !PlayerController)
	{
		Fail(TEXT("no world for overview shot ") + Name);
		return;
	}

	const FRotator Rotation = (LookAt - From).Rotation();
	ACameraActor* Camera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), From, Rotation);
	if (!Camera)
	{
		Fail(TEXT("could not spawn overview camera for ") + Name);
		return;
	}
	Camera->GetCameraComponent()->SetFieldOfView(Fov);
	OverviewCamera = Camera;
	PlayerController->SetViewTarget(Camera);

	// Let the new view render for a few frames before capturing it.
	DeferredShot = Name;
	DeferredFrames = FMath::Max(1, SettleFrames);
}

void ULFAutoPlaySubsystem::Fail(const FString& Message)
{
	const FString StepName = Steps.IsValidIndex(StepIndex) ? Steps[StepIndex].Name : TEXT("-");
	Failures.Add(FString::Printf(TEXT("[%s] %s"), *StepName, *Message));
	UE_LOG(LogLowFerry, Error, TEXT("AUTOPLAY fail [%s] %s"), *StepName, *Message);
}

bool ULFAutoPlaySubsystem::Check(bool bCondition, const FString& Message)
{
	if (!bCondition)
	{
		Fail(Message);
	}
	return bCondition;
}

void ULFAutoPlaySubsystem::Note(const FString& Key, int32 Value)
{
	const int32 Existing = NoteKeys.IndexOfByKey(Key);
	if (Existing != INDEX_NONE)
	{
		NoteValues[Existing] = Value;
		return;
	}
	NoteKeys.Add(Key);
	NoteValues.Add(Value);
}

bool ULFAutoPlaySubsystem::Tick(float DeltaSeconds)
{
	if (bFinished)
	{
		return false;
	}

	// Wait for the map and the player's pawn.
	if (!GetGameWorld() || !GetPlayer())
	{
		LastProfileTick = 0.0;
		return true;
	}
	if (bProfile)
	{
		const double Now = FPlatformTime::Seconds();
		if (LastProfileTick > 0.0)
		{
			// The frame that requested a PNG can stall on readback and compression.
			if (WarmupFramesLeft > 0) --WarmupFramesLeft;
			else if (PendingShot.IsEmpty()) FrameTimesMs.Add((Now - LastProfileTick) * 1000.0);
		}
		LastProfileTick = Now;
	}
	if (!bStarted)
	{
		bStarted = true;
		if (FParse::Param(FCommandLine::Get(), TEXT("LFRecordMix")))
		{
			if (FAudioDeviceHandle Device = GetGameWorld()->GetAudioDevice())
			{
				Device->StartRecording(nullptr, 30.0f);
				bRecordingMix = true;
			}
			else Fail(TEXT("no game audio device for the requested mix"));
		}
		StepStart = FPlatformTime::Seconds();
	}

	// An overview shot waits a few frames for its camera to take over.
	if (!DeferredShot.IsEmpty())
	{
		if (--DeferredFrames > 0)
		{
			return true;
		}
		const FString Name = DeferredShot;
		DeferredShot.Reset();
		Shot(Name);
		return true;
	}

	// One screenshot can be pending at a time. Hold the script until it is written.
	if (!PendingShot.IsEmpty())
	{
		const bool bWritten = !FScreenshotRequest::IsScreenshotRequested() && IFileManager::Get().FileSize(*PendingShot) > 0;
		if (!bWritten && ++ShotWaitFrames < 600)
		{
			return true;
		}
		if (!bWritten)
		{
			Fail(TEXT("screenshot was not written: ") + PendingShot);
		}
		PendingShot.Reset();
		if (ACameraActor* Camera = OverviewCamera.Get())
		{
			if (APlayerController* PlayerController = GetPlayerController())
			{
				PlayerController->SetViewTarget(PlayerController->GetPawn());
			}
			Camera->Destroy();
			OverviewCamera.Reset();
		}
		StepStart = FPlatformTime::Seconds();
		return true;
	}

	if (!Steps.IsValidIndex(StepIndex))
	{
		Finish();
		return false;
	}

	FLFAutoStep& Step = Steps[StepIndex];
	const double StepSeconds = FPlatformTime::Seconds() - StepStart;
	const bool bDone = Step.Run ? Step.Run(*this, StepSeconds) : true;
	if (bDone)
	{
		UE_LOG(LogLowFerry, Display, TEXT("AUTOPLAY step done %d %s"), StepIndex, *Step.Name);
		++StepIndex;
		if (PendingShot.IsEmpty())
		{
			StepStart = FPlatformTime::Seconds();
		}
	}
	else if (StepSeconds > Step.TimeoutSeconds)
	{
		Fail(FString::Printf(TEXT("timed out after %.0f s"), Step.TimeoutSeconds));
		++StepIndex;
		StepStart = FPlatformTime::Seconds();
	}
	return true;
}

// The game's master submix only. Export synchronously since the next step exits Unreal.
void ULFAutoPlaySubsystem::WriteMix()
{
	FAudioDeviceHandle Device = GetGameWorld()->GetAudioDevice();
	if (!Check(Device.IsValid(), TEXT("lost the game audio device"))) return;
	float Channels = 0, Rate = 0;
	const auto& Samples = Device->StopRecording(nullptr, Channels, Rate);
	if (!Check(!Samples.IsEmpty() && Channels > 0 && Rate > 0, TEXT("no mixer samples"))) return;
	TArray<int16> Pcm;
	Pcm.Reserve(Samples.Num());
	float Peak = 0.0f;
	for (const float Value : Samples)
	{
		Peak = FMath::Max(Peak, FMath::Abs(Value));
		Pcm.Add(int16(FMath::RoundToInt(32767 * FMath::Clamp(Value, -1.0f, 1.0f))));
	}
	Note(TEXT("mix_peak_permille"), FMath::RoundToInt(Peak * 1000));
	if (ScriptName == TEXT("ferry") && !FParse::Param(FCommandLine::Get(), TEXT("LFBlockout")))
	{
		Check(Peak > 0.01f && Peak <= 1.0f, TEXT("the ferry mix is silent or clipping"));
	}
	TArray<uint8> Wav;
	SerializeWaveFile(Wav, reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * sizeof(int16), int32(Channels), int32(Rate));
	Check(FFileHelper::SaveArrayToFile(Wav, *(GetOutputDir() / TEXT("mix.wav"))), TEXT("could not write the mix"));
}

void ULFAutoPlaySubsystem::Finish()
{
	bFinished = true;
	if (bRecordingMix) WriteMix();

	if (bProfile)
	{
		const int32 Count = FrameTimesMs.Num();
		Note(TEXT("frame_count"), Count);
		if (Count > 0)
		{
			double SumMs = 0.0;
			for (const double Ms : FrameTimesMs) SumMs += Ms;
			FrameTimesMs.Sort();
			const double MeanMs = SumMs / Count;
			const double P95Ms = FrameTimesMs[FMath::CeilToInt(Count * 0.95) - 1];
			Note(TEXT("frame_us_mean"), FMath::RoundToInt(MeanMs * 1000.0));
			Note(TEXT("frame_us_p95"), FMath::RoundToInt(P95Ms * 1000.0));
			UE_LOG(LogLowFerry, Display, TEXT("AUTOPLAY frame time over %d frames: mean %.3f ms, p95 %.3f ms"), Count, MeanMs, P95Ms);
		}
	}

	const bool bOk = Failures.Num() == 0;
	FString Json = FString::Printf(TEXT("{\"script\":\"%s\",\"ok\":%s,\"steps\":%d,\"shots\":%d,\"failures\":["),
		*ScriptName, bOk ? TEXT("true") : TEXT("false"), Steps.Num(), ShotCount);
	for (int32 Index = 0; Index < Failures.Num(); ++Index)
	{
		Json += (Index > 0 ? TEXT(",\"") : TEXT("\"")) + Failures[Index].ReplaceCharWithEscapedChar() + TEXT("\"");
	}
	Json += TEXT("],\"notes\":{");
	for (int32 Index = 0; Index < NoteKeys.Num(); ++Index)
	{
		Json += FString::Printf(TEXT("%s\"%s\":%d"), Index > 0 ? TEXT(",") : TEXT(""), *NoteKeys[Index].ReplaceCharWithEscapedChar(), NoteValues[Index]);
	}
	Json += TEXT("}}\n");
	FFileHelper::SaveStringToFile(Json, *(GetOutputDir() / TEXT("result.json")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	UE_LOG(LogLowFerry, Display, TEXT("AUTOPLAY done ok=%d failures=%d"), bOk ? 1 : 0, Failures.Num());
	FPlatformMisc::RequestExit(false, TEXT("LowFerry AutoPlay"));
}
