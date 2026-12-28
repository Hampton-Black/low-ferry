#include "Operator/LFOperatorCall.h"

#include "LowFerry.h"
#include "Dev/LFAutoPlaySubsystem.h"
#include "Game/LFGameMode.h"
#include "Game/LFSessionSubsystem.h"
#include "Operator/LFVeniceClient.h"
#include "Player/LFPlayerController.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"
#include "Rules/LFTypes.h"
#include "Story/LFStory.h"
#include "UI/LFHudModel.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

namespace LFOperatorCallPrivate
{
	/** The shortest an exchange may be: an answer that is ready sooner is held back until this much real time has passed. */
	constexpr float ExchangeBeatSeconds = 0.6f;
	/** In a scripted run, with nobody at the keys: how long her last line stays up before the panel closes by itself. */
	constexpr float LastLineSeconds = 3.0f;
	/** Shown under her last line, on the screen only (never in the record): the one key that is left. */
	const TCHAR* const LastLineHint = TEXT("Esc to put the phone down.");
	/** Her last line cannot be dismissed sooner than this, so a key already on its way down does not take it off unread. */
	constexpr float LastLineMinSeconds = 0.5f;
	/** How long past the client's own deadline this object waits before giving up on it. */
	constexpr float DeadlineGraceSeconds = 1.0f;

	const TCHAR* ReturnedWord(ELFReturned Who)
	{
		switch (Who)
		{
		case ELFReturned::Teague:
			return TEXT("teague");
		case ELFReturned::Pike:
			return TEXT("pike");
		case ELFReturned::Marrow:
			return TEXT("marrow");
		case ELFReturned::Reese:
			return TEXT("reese");
		case ELFReturned::OtherLine:
			return TEXT("other_line");
		case ELFReturned::Nobody:
		default:
			return TEXT("nobody");
		}
	}

	const TCHAR* EndingWord(ELFCallEnding Ending)
	{
		switch (Ending)
		{
		case ELFCallEnding::Traded:
			return TEXT("traded");
		case ELFCallEnding::KeptRounds:
			return TEXT("kept_rounds");
		case ELFCallEnding::NoRounds:
			return TEXT("no_rounds");
		case ELFCallEnding::OperatorHungUp:
			return TEXT("operator_hung_up");
		case ELFCallEnding::NeverAnswered:
		default:
			return TEXT("never_answered");
		}
	}

	const TCHAR* StateWord(FLFCallSession::EState State)
	{
		switch (State)
		{
		case FLFCallSession::EState::WaitingForCaller:
			return TEXT("waiting_for_caller");
		case FLFCallSession::EState::WaitingForOperator:
			return TEXT("waiting_for_operator");
		case FLFCallSession::EState::OfferUp:
			return TEXT("offer_up");
		case FLFCallSession::EState::Over:
			return TEXT("over");
		case FLFCallSession::EState::Idle:
		default:
			return TEXT("idle");
		}
	}

	int32 CountAI(const FLFNightRecord& Record)
	{
		int32 Count = 0;
		for (const FLFCallLine& Line : Record.Call)
		{
			if (Line.Speaker == ELFCallSpeaker::Operator && Line.bFromAI)
			{
				++Count;
			}
		}
		return Count;
	}

	/** One line in the play log. Nothing passed here ever holds the key. */
	void WriteEvent(const ALFGameMode* GameMode, const TCHAR* Event, const TSharedPtr<FJsonObject>& Fields)
	{
		ULFSessionSubsystem* PlayLog = GameMode != nullptr ? GameMode->GetSession() : nullptr;
		if (PlayLog != nullptr)
		{
			PlayLog->LogEvent(FString(Event), Fields);
		}
	}

	/**
	 * Logs one turn: the caller's line and what she answered. FirstNewLine is the index in the
	 * record's call of the first line filed in answer; the caller's line is the last of theirs
	 * before it. TurnedDown is empty unless the AI was asked and its answer was not used.
	 */
	void LogTurn(const ALFGameMode* GameMode, const FLFCallSession& Session, int32 FirstNewLine, bool bAskedAI, const FString& TurnedDown, float WaitedSeconds)
	{
		if (GameMode == nullptr)
		{
			return;
		}
		const TArray<FLFCallLine>& Call = GameMode->GetRecord().Call;
		const int32 First = FMath::Clamp(FirstNewLine, 0, Call.Num());

		FString CallerText;
		for (int32 Index = First - 1; Index >= 0; --Index)
		{
			if (Call[Index].Speaker == ELFCallSpeaker::Haldane)
			{
				CallerText = Call[Index].Text;
				break;
			}
		}

		const FLFCallLine* Hers = nullptr;
		for (int32 Index = Call.Num() - 1; Index >= First; --Index)
		{
			if (Call[Index].Speaker == ELFCallSpeaker::Operator)
			{
				Hers = &Call[Index];
				break;
			}
		}

		const TCHAR* MoveText = Hers != nullptr ? LFOperator::MoveWord(Hers->Move) : TEXT("");
		const bool bFromAI = Hers != nullptr && Hers->bFromAI;

		const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
		Fields->SetNumberField(TEXT("turn"), Session.CallerLines());
		Fields->SetStringField(TEXT("caller"), CallerText);
		Fields->SetStringField(TEXT("move"), MoveText);
		Fields->SetBoolField(TEXT("from_ai"), bFromAI);
		Fields->SetStringField(TEXT("line"), Hers != nullptr ? Hers->Text : FString());
		Fields->SetBoolField(TEXT("asked_ai"), bAskedAI);
		if (bAskedAI)
		{
			Fields->SetNumberField(TEXT("wait_ms"), FMath::RoundToInt(WaitedSeconds * 1000.0f));
		}
		if (!TurnedDown.IsEmpty())
		{
			Fields->SetStringField(TEXT("turned_down"), TurnedDown);
		}
		Fields->SetNumberField(TEXT("misses"), Session.MissCount());
		WriteEvent(GameMode, TEXT("call_turn"), Fields);

		UE_LOG(LogLowFerry, Log, TEXT("Call turn %d: %s, %s%s%s"),
			Session.CallerLines(),
			MoveText,
			bFromAI ? TEXT("her own words") : (bAskedAI && TurnedDown.IsEmpty() ? TEXT("her move, written words") : TEXT("written")),
			TurnedDown.IsEmpty() ? TEXT("") : TEXT(", answer turned down: "),
			*TurnedDown);
	}

	/**
	 * Logs the offer going up, or the call ending, if the session has just got there.
	 * Asked and Used count the AI's answers since the phone was picked up, and LastTurnedDown is
	 * why the latest unused one was not used: a call that ends with every answer unused says so.
	 */
	void LogIfOfferOrEnd(const ALFGameMode* GameMode, const FLFCallSession& Session, FLFCallSession::EState Before, int32 Asked, int32 Used, const FString& LastTurnedDown)
	{
		if (GameMode == nullptr)
		{
			return;
		}
		const FLFNightRecord& Record = GameMode->GetRecord();
		const FLFCallSession::EState Now = Session.State();

		if (Now == FLFCallSession::EState::OfferUp && Before != FLFCallSession::EState::OfferUp)
		{
			TArray<TSharedPtr<FJsonValue>> Options;
			for (const ELFReturned Who : Record.TradeOptions())
			{
				Options.Add(MakeShared<FJsonValueString>(FString(ReturnedWord(Who))));
			}

			const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
			Fields->SetArrayField(TEXT("options"), Options);
			Fields->SetNumberField(TEXT("live_rounds"), Record.LiveRounds());
			Fields->SetNumberField(TEXT("caller_lines"), Session.CallerLines());
			WriteEvent(GameMode, TEXT("call_offer"), Fields);
		}

		if (Now == FLFCallSession::EState::Over && Before != FLFCallSession::EState::Over)
		{
			const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
			Fields->SetStringField(TEXT("ending"), EndingWord(Record.CallEnding));
			Fields->SetStringField(TEXT("returned"), ReturnedWord(Record.Returned));
			Fields->SetNumberField(TEXT("live_rounds_left"), Record.LiveRounds());
			Fields->SetNumberField(TEXT("caller_lines"), Session.CallerLines());
			Fields->SetNumberField(TEXT("ai_lines"), CountAI(Record));
			Fields->SetNumberField(TEXT("misses"), Session.MissCount());
			WriteEvent(GameMode, TEXT("call_end"), Fields);

			UE_LOG(LogLowFerry, Log, TEXT("Call over: %s, returned %s"), EndingWord(Record.CallEnding), ReturnedWord(Record.Returned));

			// A key was set and she was asked, but nothing she answered could be used: the caller
			// heard written lines only. Said plainly, so a refused key is not mistaken for her.
			if (Asked > 0 && Used == 0)
			{
				UE_LOG(LogLowFerry, Warning, TEXT("Operator: a key is set, but none of the %d answers asked for in this call was used, so every line was a written one. Last reason: %s. Scripts/check_operator.sh tests the key and the endpoint."),
					Asked, LastTurnedDown.IsEmpty() ? TEXT("none given") : *LastTurnedDown);
			}
		}
	}
}

void ULFOperatorCall::Init(ALFGameMode* InGameMode)
{
	GameMode = InGameMode;
	Client = MakeShared<FLFVeniceClient>();

	// The key goes from the session's settings straight into the client and nowhere else.
	const ULFSessionSubsystem* Settings = InGameMode != nullptr ? InGameMode->GetSession() : nullptr;
	if (Settings != nullptr && Settings->HasVeniceKey())
	{
		Client->Configure(Settings->GetVeniceBaseUrl(), Settings->GetVeniceKey(), Settings->GetVeniceModel());
	}

	// The client may have refused the base URL, and then it holds no key.
	if (Settings != nullptr && Client->IsConfigured())
	{
		UE_LOG(LogLowFerry, Log, TEXT("Operator: a key is set, she will be asked (model %s)"), *Settings->GetVeniceModel());
	}
	else
	{
		UE_LOG(LogLowFerry, Log, TEXT("Operator: no key, the call runs on written lines"));
	}
}

bool ULFOperatorCall::PickUp()
{
	ALFGameMode* GM = GameMode.Get();
	if (GM == nullptr || bOpen)
	{
		return false;
	}

	FLFNightRecord& Record = GM->GetRecord();
	const bool bResumed = Record.Call.Num() > 0;
	const bool bWrittenOnly = !Client.IsValid() || !Client->IsConfigured();

	// A new conversation every pick-up: what carries over lives in the record, not here.
	Session = FLFCallSession();
	if (bWrittenOnly)
	{
		Session.SetWrittenOnly();
	}
	if (!Session.Begin(Record))
	{
		return false;
	}

	bOpen = true;
	WrittenBeat = -1.0f;
	LastLineUp = -1.0f;
	WaitedSeconds = 0.0f;
	ShownLines = Record.Call.Num();
	ChoicesOnScreen.Reset();
	AnswersAsked = 0;
	AnswersUsed = 0;
	LastTurnedDown.Reset();

	if (ALFPlayerController* Controller = GM->GetLFController())
	{
		Controller->OpenCallPanel();

		FLFHudModel& Hud = Controller->Hud();
		const TWeakObjectPtr<ULFOperatorCall> WeakThis(this);
		Hud.OnCallerLine = [WeakThis](const FString& Text)
		{
			if (ULFOperatorCall* Self = WeakThis.Get())
			{
				Self->SubmitCallerLine(Text);
			}
		};
		Hud.OnOfferChoice = [WeakThis](int32 Index)
		{
			if (ULFOperatorCall* Self = WeakThis.Get())
			{
				Self->ChooseOffer(Index);
			}
		};
		Hud.OnCallEscape = [WeakThis]()
		{
			// Putting the phone down clears this very callback, so it works from a copy.
			const TWeakObjectPtr<ULFOperatorCall> Target = WeakThis;
			if (ULFOperatorCall* Self = Target.Get())
			{
				// Her last line is still on its way up, or has only just come: this key was not meant for it.
				if (Self->Session.State() == FLFCallSession::EState::Over && Self->LastLineUp < LFOperatorCallPrivate::LastLineMinSeconds)
				{
					return;
				}
				Self->PutDown();
			}
		};
	}

	const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
	Fields->SetBoolField(TEXT("resumed"), bResumed);
	Fields->SetBoolField(TEXT("written_only"), bWrittenOnly);
	LFOperatorCallPrivate::WriteEvent(GM, TEXT("call_pick_up"), Fields);
	LFOperatorCallPrivate::LogIfOfferOrEnd(GM, Session, FLFCallSession::EState::Idle, AnswersAsked, AnswersUsed, LastTurnedDown);

	// A call picked up again with nothing left to trade is over at once: her line stays up until the caller puts the phone down.
	if (Session.State() == FLFCallSession::EState::Over)
	{
		LastLineUp = 0.0f;
	}

	SyncScreen();
	return true;
}

void ULFOperatorCall::SubmitCallerLine(const FString& Text)
{
	ALFGameMode* GM = GameMode.Get();
	if (GM == nullptr || !bOpen)
	{
		return;
	}

	// The beat is only for show. A line that arrives during it (a scripted run) is not lost.
	if (WrittenBeat >= 0.0f)
	{
		RevealNow();
	}
	if (Session.State() != FLFCallSession::EState::WaitingForCaller)
	{
		SyncScreen();
		return;
	}

	FLFNightRecord& Record = GM->GetRecord();
	const int32 LinesBefore = Record.Call.Num();
	const FLFCallSession::EState Before = Session.State();

	const bool bFiled = Session.SubmitCallerLine(Text);
	if (!bFiled)
	{
		// Nothing was sent. She may have said to take your time; show whatever is there.
		ShownLines = Record.Call.Num();
		SyncScreen();
		return;
	}

	WaitedSeconds = 0.0f;

	if (Session.State() == FLFCallSession::EState::WaitingForOperator)
	{
		// The caller's line shows at once, with the waiting line under it.
		ShownLines = Record.Call.Num();
		SyncScreen();
		AskClient();
		return;
	}

	// The session answered at once with a written line. It is already in the record;
	// only its showing waits for the beat.
	int32 CallerIndex = INDEX_NONE;
	for (int32 Index = LinesBefore; Index < Record.Call.Num(); ++Index)
	{
		if (Record.Call[Index].Speaker == ELFCallSpeaker::Haldane)
		{
			CallerIndex = Index;
			break;
		}
	}
	const int32 FirstNewLine = CallerIndex != INDEX_NONE ? CallerIndex + 1 : LinesBefore;

	LFOperatorCallPrivate::LogTurn(GM, Session, FirstNewLine, false, FString(), 0.0f);
	LFOperatorCallPrivate::LogIfOfferOrEnd(GM, Session, Before, AnswersAsked, AnswersUsed, LastTurnedDown);

	ShownLines = FirstNewLine;
	WrittenBeat = LFOperatorCallPrivate::ExchangeBeatSeconds;
	SyncScreen();
}

void ULFOperatorCall::AskClient()
{
	ALFGameMode* GM = GameMode.Get();
	if (GM == nullptr || Session.State() != FLFCallSession::EState::WaitingForOperator)
	{
		return;
	}

	if (!Client.IsValid() || !Client->IsConfigured())
	{
		ResolveTurn(false, ELFOperatorMove::Ask, FString(), TEXT("no key is set"));
		return;
	}

	// A copy: the answer may come back before Ask returns, and the session moves on when it does.
	const FLFOperatorTurn Turn = Session.Turn();
	const TArray<FLFChatMessage> Messages = LFOperator::BuildMessages(GM->GetRecord(), Turn);

	const TWeakObjectPtr<ULFOperatorCall> WeakThis(this);
	Client->Ask(Messages, Turn.Allowed, LFTuning::OperatorDeadlineSeconds,
		[WeakThis](bool bOk, ELFOperatorMove Move, const FString& Line, const FString& WhyNot)
		{
			if (ULFOperatorCall* Self = WeakThis.Get())
			{
				Self->ResolveTurn(bOk, Move, Line, WhyNot);
			}
		});
}

void ULFOperatorCall::ResolveTurn(bool bGotAnswer, ELFOperatorMove Move, const FString& Line, const FString& WhyNot)
{
	// The record belongs to the game mode: with the game mode gone there is nothing to resolve.
	ALFGameMode* GM = GameMode.Get();
	if (GM == nullptr || !bOpen || Session.State() != FLFCallSession::EState::WaitingForOperator)
	{
		return;
	}
	FLFNightRecord& Record = GM->GetRecord();

	// Why the session would turn this answer down, worked out before it moves the record on.
	const FLFOperatorTurn Turn = Session.Turn();
	FString TurnedDown;
	if (!bGotAnswer)
	{
		TurnedDown = WhyNot.IsEmpty() ? FString(TEXT("no answer")) : WhyNot;
	}
	else if (!Turn.Allowed.Contains(Move))
	{
		TurnedDown = FString::Printf(TEXT("the move \"%s\" is not allowed this turn"), LFOperator::MoveWord(Move));
	}
	else if (Move == ELFOperatorMove::Ask || Move == ELFOperatorMove::Challenge)
	{
		FString CheckWhy;
		if (!LFOperator::CheckLine(Record, LFOperator::CleanLine(Line), CheckWhy))
		{
			TurnedDown = CheckWhy.IsEmpty() ? FString(TEXT("the line did not pass the check")) : CheckWhy;
		}
	}

	const int32 LinesBefore = Record.Call.Num();
	const int32 MissesBefore = Session.MissCount();
	const FLFCallSession::EState Before = Session.State();

	Session.ResolveOperator(bGotAnswer, Move, Line);

	// The session is the judge of whether the answer was used; a miss is its word for "no".
	const bool bMissed = Session.MissCount() > MissesBefore;
	++AnswersAsked;
	if (bMissed)
	{
		LastTurnedDown = TurnedDown;
	}
	else
	{
		++AnswersUsed;
	}
	LFOperatorCallPrivate::LogTurn(GM, Session, LinesBefore, true, bMissed ? TurnedDown : FString(), WaitedSeconds);
	LFOperatorCallPrivate::LogIfOfferOrEnd(GM, Session, Before, AnswersAsked, AnswersUsed, LastTurnedDown);

	// An answer that was ready almost at once still waits out the rest of the beat.
	const float BeatLeft = LFOperatorCallPrivate::ExchangeBeatSeconds - WaitedSeconds;
	if (BeatLeft > 0.0f)
	{
		ShownLines = LinesBefore;
		WrittenBeat = BeatLeft;
	}
	else
	{
		RevealNow();
	}
	SyncScreen();
}

void ULFOperatorCall::ChooseOffer(int32 Index)
{
	ALFGameMode* GM = GameMode.Get();
	if (GM == nullptr || !bOpen)
	{
		return;
	}

	// A choice made while the offer is still on its way to the screen (a scripted run) is not lost.
	if (WrittenBeat >= 0.0f)
	{
		RevealNow();
		SyncScreen();
	}
	if (Session.State() != FLFCallSession::EState::OfferUp || !ChoicesOnScreen.IsValidIndex(Index))
	{
		return;
	}

	const ELFReturned Who = ChoicesOnScreen[Index];
	const FLFCallSession::EState Before = Session.State();
	if (!Session.Choose(Who))
	{
		UE_LOG(LogLowFerry, Warning, TEXT("Call: the choice \"%s\" was not allowed"), LFOperatorCallPrivate::ReturnedWord(Who));
		return;
	}

	const FLFNightRecord& Record = GM->GetRecord();
	const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
	Fields->SetStringField(TEXT("who"), LFOperatorCallPrivate::ReturnedWord(Who));
	Fields->SetNumberField(TEXT("live_rounds_left"), Record.LiveRounds());
	LFOperatorCallPrivate::WriteEvent(GM, TEXT("call_choice"), Fields);
	LFOperatorCallPrivate::LogIfOfferOrEnd(GM, Session, Before, AnswersAsked, AnswersUsed, LastTurnedDown);

	// Her last line answers a button, so it shows at once, and stays up until the caller puts the phone down.
	WrittenBeat = -1.0f;
	ShownLines = Record.Call.Num();
	LastLineUp = 0.0f;
	SyncScreen();
}

void ULFOperatorCall::PutDown()
{
	if (!bOpen)
	{
		return;
	}

	if (Client.IsValid())
	{
		Client->Cancel();
	}

	// Only touch the session while the record it points at is still there.
	if (ALFGameMode* GM = GameMode.Get())
	{
		const FLFCallSession::EState Before = Session.State();
		if (Before != FLFCallSession::EState::Idle && Before != FLFCallSession::EState::Over)
		{
			Session.PutDown();

			const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
			Fields->SetStringField(TEXT("state"), LFOperatorCallPrivate::StateWord(Before));
			Fields->SetNumberField(TEXT("caller_lines"), Session.CallerLines());
			LFOperatorCallPrivate::WriteEvent(GM, TEXT("call_put_down"), Fields);
		}
	}

	Close();
}

void ULFOperatorCall::Tick(float RealDeltaSeconds)
{
	if (!bOpen || !GameMode.IsValid())
	{
		return;
	}
	const float Delta = FMath::Max(RealDeltaSeconds, 0.0f);

	if (Session.State() == FLFCallSession::EState::WaitingForOperator)
	{
		// The client has its own deadline. This is the guard for a client that never reports back.
		WaitedSeconds += Delta;
		if (WaitedSeconds > LFTuning::OperatorDeadlineSeconds + LFOperatorCallPrivate::DeadlineGraceSeconds)
		{
			if (Client.IsValid())
			{
				Client->Cancel();
			}
			ResolveTurn(false, ELFOperatorMove::Ask, FString(), TEXT("no answer in time"));
		}
		return;
	}

	if (WrittenBeat >= 0.0f)
	{
		WrittenBeat -= Delta;
		if (WrittenBeat <= 0.0f)
		{
			RevealNow();
			SyncScreen();
		}
		return;
	}

	if (LastLineUp >= 0.0f)
	{
		// The call is decided. Her last line stays until the caller puts the phone down (Escape).
		// A scripted run has nobody to do that, so there the panel still closes by itself.
		LastLineUp += Delta;
		if (LastLineUp >= LFOperatorCallPrivate::LastLineSeconds && ULFAutoPlaySubsystem::IsRequested())
		{
			Close();
		}
	}
}

bool ULFOperatorCall::IsBusy() const
{
	return bOpen && (Session.State() == FLFCallSession::EState::WaitingForOperator || WrittenBeat >= 0.0f);
}

int32 ULFOperatorCall::CountAILines() const
{
	const ALFGameMode* GM = GameMode.Get();
	return GM != nullptr ? LFOperatorCallPrivate::CountAI(GM->GetRecord()) : 0;
}

void ULFOperatorCall::RevealNow()
{
	WrittenBeat = -1.0f;
	if (const ALFGameMode* GM = GameMode.Get())
	{
		ShownLines = GM->GetRecord().Call.Num();
	}
	if (Session.State() == FLFCallSession::EState::Over && LastLineUp < 0.0f)
	{
		LastLineUp = 0.0f;
	}
}

void ULFOperatorCall::SyncScreen()
{
	ALFGameMode* GM = GameMode.Get();
	if (GM == nullptr)
	{
		return;
	}

	const FLFNightRecord& Record = GM->GetRecord();
	const FLFCallSession::EState State = Session.State();
	const bool bBeat = WrittenBeat >= 0.0f;
	const bool bOfferShown = bOpen && !bBeat && State == FLFCallSession::EState::OfferUp;

	// What can be bought, in the record's order, and keeping the rounds last.
	ChoicesOnScreen.Reset();
	if (bOfferShown)
	{
		ChoicesOnScreen = Record.TradeOptions();
		ChoicesOnScreen.Add(ELFReturned::Nobody);
	}

	if (ALFPlayerController* Controller = GM->GetLFController())
	{
		FLFHudModel& Hud = Controller->Hud();

		const int32 Total = Record.Call.Num();
		const int32 Show = bBeat ? FMath::Clamp(ShownLines, 0, Total) : Total;
		Hud.CallLines.Reset(Show);
		for (int32 Index = 0; Index < Show; ++Index)
		{
			Hud.CallLines.Add(Record.Call[Index]);
		}

		// The call is decided and her last line is up. Nothing closes the panel but the caller,
		// so the screen says how, as a line of stage direction that the record never holds.
		if (bOpen && !bBeat && State == FLFCallSession::EState::Over && !ULFAutoPlaySubsystem::IsRequested())
		{
			FLFCallLine HowToLeave;
			HowToLeave.Speaker = ELFCallSpeaker::Narration;
			HowToLeave.Text = LFOperatorCallPrivate::LastLineHint;
			Hud.CallLines.Add(HowToLeave);
		}

		Hud.bCallWaiting = bOpen && (bBeat || State == FLFCallSession::EState::WaitingForOperator);
		Hud.bCallCanType = bOpen && !bBeat && State == FLFCallSession::EState::WaitingForCaller;
		// True while her lines in this call may still be the AI's own: a key is set and she has not been given up on.
		Hud.bOperatorLive = bOpen && Client.IsValid() && Client->IsConfigured() && Session.UseAI();
		Hud.bOfferUp = bOfferShown;
		Hud.OfferChoices.Reset();
		for (const ELFReturned Who : ChoicesOnScreen)
		{
			Hud.OfferChoices.Add(LFStory::TradeOptionLabel(Who));
		}
	}

	GM->OnCallChanged();
}

void ULFOperatorCall::Close()
{
	if (!bOpen)
	{
		return;
	}

	bOpen = false;
	WrittenBeat = -1.0f;
	LastLineUp = -1.0f;
	WaitedSeconds = 0.0f;
	ChoicesOnScreen.Reset();

	if (Client.IsValid())
	{
		Client->Cancel();
	}

	ALFGameMode* GM = GameMode.Get();
	if (GM == nullptr)
	{
		return;
	}

	if (ALFPlayerController* Controller = GM->GetLFController())
	{
		Controller->CloseCallPanel();

		FLFHudModel& Hud = Controller->Hud();
		Hud.bCallWaiting = false;
		Hud.bCallCanType = false;
		Hud.bOperatorLive = false;
		Hud.bOfferUp = false;
		Hud.OfferChoices.Reset();
		Hud.OnCallerLine = nullptr;
		Hud.OnOfferChoice = nullptr;
		Hud.OnCallEscape = nullptr;
	}

	GM->OnCallChanged();
}
