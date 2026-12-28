#include "Game/LFSessionSubsystem.h"

#include "Dev/LFAutoPlaySubsystem.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "LowFerry.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFOperatorRules.h"
#include "Rules/LFTypes.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Story/LFStory.h"

namespace LFSessionPrivate
{
	const TCHAR* const KeyName = TEXT("VENICE_API_KEY");
	const TCHAR* const BaseUrlName = TEXT("VENICE_BASE_URL");
	const TCHAR* const ModelName = TEXT("VENICE_MODEL");
	const TCHAR* const DefaultBaseUrl = TEXT("https://api.venice.ai/api/v1");
	const TCHAR* const DefaultModel = TEXT("claude-haiku-5-5");
	/** Set to anything in the environment, this keeps the game from reading the .env file. */
	const TCHAR* const NoDotEnvName = TEXT("LF_NO_DOTENV");
	/** The seed of every night's fight when no -Seed=N is given. */
	inline constexpr int32 DefaultSeed = 2;
	/** Where scripted runs and test runs keep their play logs, under Saved/PlayLog. */
	const TCHAR* const AutoLogFolder = TEXT("auto");

	/** True when Url begins with Prefix and the host name ends there (a port, a path or nothing follows). */
	bool HasHost(const FString& Url, const TCHAR* Prefix)
	{
		if (!Url.StartsWith(Prefix, ESearchCase::IgnoreCase))
		{
			return false;
		}
		const int32 After = FCString::Strlen(Prefix);
		return After >= Url.Len() || Url[After] == TEXT(':') || Url[After] == TEXT('/');
	}

	/** The key may go to an https address, or over plain http to this computer only. */
	bool IsSafeForKey(const FString& BaseUrl)
	{
		return BaseUrl.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase)
			|| HasHost(BaseUrl, TEXT("http://127.0.0.1"))
			|| HasHost(BaseUrl, TEXT("http://localhost"))
			|| HasHost(BaseUrl, TEXT("http://[::1]"));
	}

	// --- Words for the play log ------------------------------------------------

	const TCHAR* PhaseWord(ELFPhase Phase)
	{
		switch (Phase)
		{
		case ELFPhase::Arrive:    return TEXT("arrive");
		case ELFPhase::AskAround: return TEXT("ask_around");
		case ELFPhase::Fight:     return TEXT("fight");
		case ELFPhase::Aftermath: return TEXT("aftermath");
		case ELFPhase::Call:      return TEXT("call");
		case ELFPhase::WalkHome:  return TEXT("walk_home");
		default:                  return TEXT("unknown");
		}
	}

	const TCHAR* FateWord(ELFManFate Fate)
	{
		switch (Fate)
		{
		case ELFManFate::Standing:   return TEXT("standing");
		case ELFManFate::BackedDown: return TEXT("backed_down");
		case ELFManFate::Disarmed:   return TEXT("disarmed");
		case ELFManFate::Dead:       return TEXT("dead");
		default:                     return TEXT("unknown");
		}
	}

	const TCHAR* PropWord(ELFProp Prop)
	{
		switch (Prop)
		{
		case ELFProp::Bell:        return TEXT("bell");
		case ELFProp::Winch:       return TEXT("winch");
		case ELFProp::AnchorChain: return TEXT("anchor chain");
		case ELFProp::Lamp:        return TEXT("lamp");
		case ELFProp::Wheelhouse:  return TEXT("wheelhouse");
		case ELFProp::Cover:       return TEXT("cover");
		case ELFProp::Deck:        return TEXT("deck");
		case ELFProp::None:        return TEXT("nothing");
		case ELFProp::Other:
		default:                   return TEXT("other");
		}
	}

	const TCHAR* ShotEndWord(ELFShotEnd End)
	{
		switch (End)
		{
		case ELFShotEnd::Killed:   return TEXT("killed");
		case ELFShotEnd::Disarmed: return TEXT("disarmed");
		case ELFShotEnd::Nothing:
		default:                   return TEXT("nothing");
		}
	}

	const TCHAR* ChamberWord(ELFChamber Chamber)
	{
		switch (Chamber)
		{
		case ELFChamber::Live:  return TEXT("live");
		case ELFChamber::Spent: return TEXT("spent");
		case ELFChamber::Empty:
		default:                return TEXT("empty");
		}
	}

	const TCHAR* PhoneWord(ELFPhoneState Phone)
	{
		switch (Phone)
		{
		case ELFPhoneState::Silent:  return TEXT("silent");
		case ELFPhoneState::Ringing: return TEXT("ringing");
		case ELFPhoneState::InCall:  return TEXT("in_call");
		case ELFPhoneState::Dead:    return TEXT("dead");
		default:                     return TEXT("unknown");
		}
	}

	const TCHAR* CallEndingWord(ELFCallEnding Ending)
	{
		switch (Ending)
		{
		case ELFCallEnding::NeverAnswered:  return TEXT("never_answered");
		case ELFCallEnding::Traded:         return TEXT("traded");
		case ELFCallEnding::KeptRounds:     return TEXT("kept_rounds");
		case ELFCallEnding::NoRounds:       return TEXT("no_rounds");
		case ELFCallEnding::OperatorHungUp: return TEXT("operator_hung_up");
		default:                            return TEXT("unknown");
		}
	}

	const TCHAR* SpeakerWord(ELFCallSpeaker Speaker)
	{
		switch (Speaker)
		{
		case ELFCallSpeaker::Operator:  return TEXT("operator");
		case ELFCallSpeaker::Haldane:   return TEXT("haldane");
		case ELFCallSpeaker::Narration:
		default:                        return TEXT("narration");
		}
	}

	FString ReturnedWord(ELFReturned Returned)
	{
		if (LFReturnedIsMan(Returned))
		{
			return FString(LFStory::ManName(LFReturnedMan(Returned)));
		}
		return Returned == ELFReturned::OtherLine ? FString(TEXT("the other line")) : FString(TEXT("nobody"));
	}

	FString ManNameOrNone(int32 ManIndex)
	{
		return LFIsManIndex(ManIndex) ? FString(LFStory::ManName(LFManAt(ManIndex))) : FString();
	}

	// --- Writing ---------------------------------------------------------------

	/** One JSON object on one line, with no spaces to spare. */
	FString ToCondensed(const TSharedPtr<FJsonObject>& Object)
	{
		FString Out;
		if (Object.IsValid())
		{
			const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
				TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
			FJsonSerializer::Serialize(Object, Writer);
		}
		return Out;
	}

	/** Appends one line to the play log: night, time and event first, then whatever the caller added. */
	void AppendLine(const FString& Path, int32 Night, double Seconds, const FString& Event, const TSharedPtr<FJsonObject>& Fields)
	{
		if (Path.IsEmpty())
		{
			return;
		}

		const TSharedPtr<FJsonObject> Line = MakeShared<FJsonObject>();
		Line->SetNumberField(TEXT("night"), Night);
		// Kept as written, so the log reads 12.345 and not 12.345000000000001.
		const TSharedPtr<FJsonValue> When = MakeShared<FJsonValueNumberString>(FString::Printf(TEXT("%.3f"), FMath::Max(Seconds, 0.0)));
		Line->SetField(TEXT("t"), When);
		Line->SetStringField(TEXT("event"), Event);

		if (Fields.IsValid())
		{
			for (const auto& Pair : Fields->Values)
			{
				const TCHAR* Name = *Pair.Key;
				const bool bReserved = FCString::Strcmp(Name, TEXT("night")) == 0
					|| FCString::Strcmp(Name, TEXT("t")) == 0
					|| FCString::Strcmp(Name, TEXT("event")) == 0;
				if (!bReserved)
				{
					Line->SetField(FStringView(Name), Pair.Value);
				}
			}
		}

		const FString Text = ToCondensed(Line) + TEXT("\n");
		// Opened, written and closed in one go, so a crash loses nothing already logged.
		const bool bSaved = FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
		if (!bSaved)
		{
			UE_LOG(LogLowFerry, Warning, TEXT("Could not write to the play log at %s"), *Path);
		}
	}

	// --- The .env file -----------------------------------------------------------

	/**
	 * Reads KEY=VALUE lines from a .env file, keeping only the three names the game uses.
	 * Nothing read here is ever logged.
	 */
	void ReadDotEnv(const FString& Path, TMap<FString, FString>& Out)
	{
		FString Text;
		if (!FPaths::FileExists(Path) || !FFileHelper::LoadFileToString(Text, *Path))
		{
			return;
		}

		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines, true);
		for (FString Line : Lines)
		{
			Line.TrimStartAndEndInline();
			if (Line.IsEmpty() || Line[0] == TEXT('#'))
			{
				continue;
			}

			// "export NAME=value" is how a shell would write it.
			if (Line.Len() > 6 && Line.StartsWith(TEXT("export"), ESearchCase::CaseSensitive) && FChar::IsWhitespace(Line[6]))
			{
				Line = Line.RightChop(7);
				Line.TrimStartInline();
			}

			int32 EqualsAt = INDEX_NONE;
			if (!Line.FindChar(TEXT('='), EqualsAt) || EqualsAt <= 0)
			{
				continue;
			}

			const FString Name = Line.Left(EqualsAt).TrimStartAndEnd();
			const bool bWanted = Name.Equals(KeyName, ESearchCase::CaseSensitive)
				|| Name.Equals(BaseUrlName, ESearchCase::CaseSensitive)
				|| Name.Equals(ModelName, ESearchCase::CaseSensitive);
			if (!bWanted)
			{
				continue;
			}

			FString Value = Line.Mid(EqualsAt + 1).TrimStartAndEnd();
			if (Value.Len() >= 2)
			{
				const TCHAR First = Value[0];
				const TCHAR Last = Value[Value.Len() - 1];
				if (First == Last && (First == TEXT('"') || First == TEXT('\'')))
				{
					Value = Value.Mid(1, Value.Len() - 2);
				}
			}
			Out.Add(Name, Value);
		}
	}

	/** The process environment first, then the .env file. OutFrom says which one answered, or stays empty. */
	FString ReadSetting(const TCHAR* Name, const TMap<FString, FString>& DotEnv, FString& OutFrom)
	{
		FString Value = FPlatformMisc::GetEnvironmentVariable(Name).TrimStartAndEnd();
		if (!Value.IsEmpty())
		{
			OutFrom = TEXT("the environment");
			return Value;
		}
		if (const FString* Found = DotEnv.Find(Name))
		{
			if (!Found->IsEmpty())
			{
				OutFrom = TEXT(".env");
				return *Found;
			}
		}
		OutFrom.Reset();
		return FString();
	}
}

void ULFSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Night = 1;
	BaseSeed = LFSessionPrivate::DefaultSeed;
	FParse::Value(FCommandLine::Get(), TEXT("Seed="), BaseSeed);
	const TCHAR* Args = FCommandLine::Get();
	FString Take;
	FParse::Value(Args, TEXT("LFAnim="), Take);
	bAnimationB = !Take.Equals(TEXT("A"), ESearchCase::IgnoreCase);
	bCompareAnimations = FParse::Param(Args, TEXT("LFCompare")) && FParse::Param(Args, TEXT("LFDeck"));
	if (FParse::Param(Args, TEXT("LFClassic"))) Combat = FLFCombatSettings::Classic();
	if (FParse::Param(Args, TEXT("LFNoAssist"))) Combat.bAssist = false;
	if (FParse::Param(Args, TEXT("LFShortWarning"))) Combat.bLongWarning = false;
	if (FParse::Param(Args, TEXT("LFOriginalOpening"))) Combat.bEarlyDraw = false;
	Combat.bExtended = FParse::Param(Args, TEXT("LFExtended"));
	Combat.bToggle = FParse::Param(Args, TEXT("LFToggle"));
	bPrefersFirstPerson = false;

	SessionStart = FPlatformTime::Seconds();
	LastSummary.Reset();

	const FString Stamp = FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S"));
	FString LogDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("PlayLog"));
	// A scripted night or a test run is not a night somebody played. Its log goes in a folder of its own.
	if (ULFAutoPlaySubsystem::IsRequested() || FParse::Param(FCommandLine::Get(), TEXT("unattended")))
	{
		LogDir = LogDir / LFSessionPrivate::AutoLogFolder;
	}
	IFileManager::Get().MakeDirectory(*LogDir, true);
	LogPath = LogDir / (Stamp + TEXT(".jsonl"));
	UE_LOG(LogLowFerry, Log, TEXT("Play log: %s"), *LogPath);

	LoadVeniceSettings();

	const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
	Fields->SetNumberField(TEXT("base_seed"), BaseSeed);
	Fields->SetBoolField(TEXT("operator_key"), HasVeniceKey());
	Fields->SetStringField(TEXT("operator_model"), VeniceModel);
	LogEvent(TEXT("session_begin"), Fields);
}

void ULFSessionSubsystem::Deinitialize()
{
	// The night's summary is the game mode's to write: the record lives there, not here.
	const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
	Fields->SetNumberField(TEXT("nights"), Night);
	LogEvent(TEXT("session_end"), Fields);

	Super::Deinitialize();
}

void ULFSessionSubsystem::LogEvent(const FString& Event, const TSharedPtr<FJsonObject>& Fields)
{
	UE_LOG(LogLowFerry, Log, TEXT("PLAY night=%d event=%s"), Night, *Event);
	LFSessionPrivate::AppendLine(LogPath, Night, FPlatformTime::Seconds() - SessionStart, Event, Fields);
}

void ULFSessionSubsystem::LogNightSummary(const FLFNightRecord& Record)
{
	namespace Local = LFSessionPrivate;

	const TSharedPtr<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("phase"), Local::PhaseWord(Record.Phase));

	// --- The fight ---
	Body->SetNumberField(TEXT("fight_attempts"), Record.FightAttempts);
	Body->SetNumberField(TEXT("hits_taken"), Record.HitsTaken);
	Body->SetNumberField(TEXT("breaths_held"), Record.BreathsHeld);
	Body->SetNumberField(TEXT("breaths_held_with_kill_line"), Record.BreathsHeldWithKillLine);
	Body->SetBoolField(TEXT("lamp_out"), Record.bLampOut);
	Body->SetBoolField(TEXT("winch_tripped"), Record.bWinchTripped);

	TArray<TSharedPtr<FJsonValue>> Rounds;
	for (const FLFShotRecord& Shot : Record.Shots)
	{
		const TSharedPtr<FJsonObject> Round = MakeShared<FJsonObject>();
		Round->SetNumberField(TEXT("chamber"), Shot.Chamber);
		Round->SetBoolField(TEXT("bent"), Shot.bBent);
		Round->SetNumberField(TEXT("bounces"), Shot.Bounces);

		TArray<TSharedPtr<FJsonValue>> Touched;
		for (const ELFProp Prop : Shot.Touched)
		{
			Touched.Add(MakeShared<FJsonValueString>(FString(Local::PropWord(Prop))));
		}
		Round->SetArrayField(TEXT("touched"), Touched);

		Round->SetBoolField(TEXT("put_out_lamp"), Shot.bPutOutLamp);
		Round->SetBoolField(TEXT("tripped_winch"), Shot.bTrippedWinch);
		Round->SetStringField(TEXT("end"), Local::ShotEndWord(Shot.End));
		Round->SetStringField(TEXT("man"), Local::ManNameOrNone(Shot.Man));
		Rounds.Add(MakeShared<FJsonValueObject>(Round));
	}
	Body->SetArrayField(TEXT("rounds"), Rounds);

	TArray<TSharedPtr<FJsonValue>> Chambers;
	for (int32 Index = 0; Index < LFChamberCount; ++Index)
	{
		Chambers.Add(MakeShared<FJsonValueString>(FString(Local::ChamberWord(Record.Chambers[Index]))));
	}
	Body->SetArrayField(TEXT("chambers"), Chambers);
	Body->SetNumberField(TEXT("live_rounds"), Record.LiveRounds());

	// --- The men ---
	TArray<TSharedPtr<FJsonValue>> Men;
	for (int32 Index = 0; Index < LFManCount; ++Index)
	{
		const ELFMan Man = LFManAt(Index);
		const TSharedPtr<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("name"), LFStory::ManName(Man));
		Entry->SetStringField(TEXT("fate"), Local::FateWord(Record.Fate[Index]));
		Entry->SetBoolField(TEXT("secret_known"), Record.bSecretKnown[Index]);
		Entry->SetBoolField(TEXT("returned"), Record.IsReturned(Man));
		Entry->SetBoolField(TEXT("forgotten"), Record.IsForgotten(Man));
		Men.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Body->SetArrayField(TEXT("men"), Men);

	// --- The call ---
	TArray<TSharedPtr<FJsonValue>> Call;
	for (const FLFCallLine& Said : Record.Call)
	{
		const TSharedPtr<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("who"), Local::SpeakerWord(Said.Speaker));
		Entry->SetStringField(TEXT("text"), Said.Text);
		if (Said.Speaker == ELFCallSpeaker::Operator)
		{
			Entry->SetStringField(TEXT("move"), LFOperator::MoveWord(Said.Move));
			Entry->SetBoolField(TEXT("ai"), Said.bFromAI);
		}
		Call.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Body->SetArrayField(TEXT("call"), Call);
	Body->SetStringField(TEXT("phone"), Local::PhoneWord(Record.Phone));
	Body->SetBoolField(TEXT("offer_made"), Record.bOfferMade);
	Body->SetStringField(TEXT("call_ending"), Local::CallEndingWord(Record.CallEnding));
	Body->SetStringField(TEXT("returned"), Local::ReturnedWord(Record.Returned));

	// --- The town ---
	Body->SetNumberField(TEXT("population"), Record.Population());

	// Written again only if the night has changed since. The night's number is part of the
	// comparison, so two nights played the same way are still two entries.
	const FString Fingerprint = FString::Printf(TEXT("%d|"), Record.Night) + Local::ToCondensed(Body);
	if (Fingerprint.Equals(LastSummary, ESearchCase::CaseSensitive))
	{
		return;
	}
	LastSummary = Fingerprint;

	UE_LOG(LogLowFerry, Log, TEXT("PLAY night=%d event=night_summary"), Record.Night);
	// The record's own night, not the session's: the last write can come after the count has moved on.
	Local::AppendLine(LogPath, Record.Night, FPlatformTime::Seconds() - SessionStart, TEXT("night_summary"), Body);
}

void ULFSessionSubsystem::LoadVeniceSettings()
{
	namespace Local = LFSessionPrivate;

	// A run that asked for no key at all must not find one in the file either.
	TMap<FString, FString> DotEnv;
	if (FPlatformMisc::GetEnvironmentVariable(Local::NoDotEnvName).TrimStartAndEnd().IsEmpty())
	{
		Local::ReadDotEnv(FPaths::ProjectDir() / TEXT(".env"), DotEnv);
	}

	FString KeyFrom;
	FString Unused;
	VeniceKey = Local::ReadSetting(Local::KeyName, DotEnv, KeyFrom);
	VeniceBaseUrl = Local::ReadSetting(Local::BaseUrlName, DotEnv, Unused);
	VeniceModel = Local::ReadSetting(Local::ModelName, DotEnv, Unused);

	if (VeniceBaseUrl.IsEmpty())
	{
		VeniceBaseUrl = Local::DefaultBaseUrl;
	}
	while (VeniceBaseUrl.EndsWith(TEXT("/")))
	{
		VeniceBaseUrl.LeftChopInline(1);
	}
	if (VeniceModel.IsEmpty())
	{
		VeniceModel = Local::DefaultModel;
	}

	// Plain http to another computer would carry the key in the clear. Go without it instead.
	if (!VeniceKey.IsEmpty() && !Local::IsSafeForKey(VeniceBaseUrl))
	{
		VeniceKey.Reset();
		UE_LOG(LogLowFerry, Warning, TEXT("Operator: the base URL %s was refused: it must be https, or http on 127.0.0.1, localhost or [::1]. The key is not used and the call will use written lines."), *VeniceBaseUrl);
	}

	// Said once. Whether there is a key and where it came from, never the key or anything about it.
	if (VeniceKey.IsEmpty())
	{
		UE_LOG(LogLowFerry, Log, TEXT("Operator: no key found in the environment or .env, so the call will use written lines. Base URL %s, model %s."), *VeniceBaseUrl, *VeniceModel);
	}
	else
	{
		UE_LOG(LogLowFerry, Log, TEXT("Operator: key found in %s. Base URL %s, model %s."), *KeyFrom, *VeniceBaseUrl, *VeniceModel);
	}
}
