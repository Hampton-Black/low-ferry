#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LFAutoPlaySubsystem.generated.h"

class ULFAutoPlaySubsystem;
class APlayerController;
class ALFPlayerCharacter;
class ACameraActor;

/**
 * One step of a scripted play-through. Run is called every frame with real
 * (undilated) seconds since the step began, and returns true when the step is done.
 */
struct FLFAutoStep
{
	FString Name;
	TFunction<bool(ULFAutoPlaySubsystem& Auto, double StepSeconds)> Run;
	double TimeoutSeconds = 30.0;
};

/**
 * Plays the game by itself for verification. Exists only when the game is
 * started with -AutoPlay=<script>. It calls game code directly, saves
 * screenshots and a verdict under Saved/AutoPlay/<script>/, then quits.
 *
 * One script, "keys", presses real keys instead: it hands key and mouse events to the
 * player controller as the engine does for a person. That needs the game's key bindings,
 * which a scripted run only makes when started with -AutoPlayRealInput, so this subsystem
 * adds that switch to the command line itself when the script is "keys".
 */
UCLASS()
class ULFAutoPlaySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** True when the game was started with -AutoPlay=<script>. Real mouse and keyboard are ignored then, unless -AutoPlayRealInput is also given. */
	static bool IsRequested();

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Saves a screenshot with the on-screen text and panels. The current step does not advance until it is on disk. */
	void Shot(const FString& Name);

	/**
	 * Saves a screenshot from a camera placed at From and looking at LookAt, then
	 * gives the view back to the player. For overviews the player's own eyes can't show.
	 */
	void ShotFrom(const FString& Name, const FVector& From, const FVector& LookAt, float Fov = 90.0f, int32 SettleFrames = 8);

	/** Records a failure. The run carries on so later screenshots still exist. */
	void Fail(const FString& Message);

	/** Fails with Message when bCondition is false. Returns bCondition. */
	bool Check(bool bCondition, const FString& Message);

	/** A number worth keeping with the verdict, written to result.json under "notes". A second note with the same key replaces the first. Key must be plain letters, digits and underscores. */
	void Note(const FString& Key, int32 Value);

	UWorld* GetGameWorld() const;
	APlayerController* GetPlayerController() const;
	ALFPlayerCharacter* GetPlayer() const;

	const FString& GetScriptName() const { return ScriptName; }

private:
	bool Tick(float DeltaSeconds);
	void Finish();
	void WriteMix();
	bool bRecordingMix = false;
	FString GetOutputDir() const;

	FTSTicker::FDelegateHandle TickHandle;
	TArray<FLFAutoStep> Steps;
	TArray<FString> Failures;
	/** The notes for result.json: keys and their values, side by side. */
	TArray<FString> NoteKeys;
	TArray<int32> NoteValues;
	/** -LFProfile measures real time between playable frames after startup. */
	bool bProfile = false;
	int32 WarmupFramesLeft = 30;
	double LastProfileTick = 0.0;
	TArray<double> FrameTimesMs;
	FString ScriptName;
	FString PendingShot;
	FString DeferredShot;
	TWeakObjectPtr<ACameraActor> OverviewCamera;
	int32 DeferredFrames = 0;
	int32 StepIndex = 0;
	int32 ShotCount = 0;
	int32 ShotWaitFrames = 0;
	double StepStart = 0.0;
	bool bStarted = false;
	bool bFinished = false;
};

/** Fills Out with the steps of the named script. Returns false when the name is unknown. */
bool LFBuildAutoPlayScript(const FString& ScriptName, TArray<FLFAutoStep>& Out);
