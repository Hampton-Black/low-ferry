#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "LFSessionSubsystem.generated.h"

struct FLFNightRecord;
class FJsonObject;

/**
 * What outlives a night: the count of nights, the fight's seed, the play log and the
 * settings for reaching the Operator. Lives on the game instance, so it survives the
 * level reload that the last door causes. It holds plain data only: never a pointer to
 * an actor, a component, a widget or the world.
 */
UCLASS()
class ULFSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 1 on the first night. */
	int32 GetNight() const { return Night; }
	/** Called when the player steps through the last door, just before the level reloads. */
	void AdvanceNight() { ++Night; }

	/** The seed for this night's fight: the -Seed=N switch if given (default 1), plus the night number. */
	int32 GetFightSeed() const { return BaseSeed + Night; }

	// --- The play log ---------------------------------------------------------
	//
	// One JSON object per line, appended and flushed at once, in
	// Saved/PlayLog/<session start, yyyyMMdd-HHmmss>.jsonl. Every line carries
	// "night", "t" (real seconds since the session began) and "event".
	// The night's summary is one line with event "night_summary".

	/** Appends one line. Fields may be null. */
	void LogEvent(const FString& Event, const TSharedPtr<FJsonObject>& Fields = nullptr);

	/**
	 * Appends the summary of a night: every round fired and what it did, each man's fate,
	 * breaths held (and how many had a kill line), fight attempts, the whole call line by
	 * line with who said it, the move and whether it came from the AI, how the call ended,
	 * who was returned, and the population. Written when the night card is shown and again
	 * (if anything changed since) when the player steps through or the game shuts down.
	 */
	void LogNightSummary(const FLFNightRecord& Record);

	const FString& GetLogPath() const { return LogPath; }

	// --- Reaching the Operator ---------------------------------------------------
	//
	// Read once at start-up from the process environment, else from a ".env" file in the
	// project folder (lines of KEY=VALUE; only the three names below are read).
	// The key is never logged, never put in the play log and never shown on screen.

	bool HasVeniceKey() const { return !VeniceKey.IsEmpty(); }
	const FString& GetVeniceKey() const { return VeniceKey; }
	/** VENICE_BASE_URL, default "https://api.venice.ai/api/v1". No trailing slash. */
	const FString& GetVeniceBaseUrl() const { return VeniceBaseUrl; }
	/** VENICE_MODEL, default "claude-haiku-5-5". */
	const FString& GetVeniceModel() const { return VeniceModel; }

private:
	void LoadVeniceSettings();

	int32 Night = 1;
	int32 BaseSeed = 1;
	double SessionStart = 0.0;
	FString LogPath;
	FString LastSummary;
	FString VeniceKey;
	FString VeniceBaseUrl;
	FString VeniceModel;
};
