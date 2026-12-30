#include "Game/LFGameMode.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Fight/LFFightDirector.h"
#include "Game/LFSessionSubsystem.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "LowFerry.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Operator/LFOperatorCall.h"
#include "Player/LFPlayerCharacter.h"
#include "Player/LFPlayerController.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFTuning.h"
#include "Story/LFStory.h"
#include "UI/LFHudModel.h"
#include "Engine/Texture2D.h"
#include "UObject/Package.h"
#include "World/LFTown.h"

namespace LFGameModePrivate
{
	// --- How long each line stays on screen, in real seconds ---------------------
	inline constexpr float ArrivalBannerSeconds = 9.0f;
	inline constexpr float SecretBannerSeconds = 5.0f;
	inline constexpr float PhoneRingingBannerSeconds = 10.0f;
	inline constexpr float LaundromatBannerSeconds = 6.0f;
	inline constexpr float GangwayBannerSeconds = 4.0f;

	// --- The fades between places ---------------------------------------------------
	inline constexpr float NightfallFadeSeconds = 1.0f;
	inline constexpr float ClosetFadeSeconds = 0.6f;
	inline constexpr float LastDoorFadeSeconds = 1.2f;
	/** The dusk behind the ticket hut's door. */
	FLinearColor LastDoorDusk()
	{
		return FLinearColor(0.85f, 0.55f, 0.3f);
	}

	/** Below this the player has fallen out of the world, which the town is built never to allow. */
	inline constexpr double FallDepth = -2000.0;

	// --- The edge of the lakebed --------------------------------------------------
	//
	// The ground is one slab, 400 m either way along the street's line (X) and 200 m either way
	// across it (Y), centred on the town. A player who walks this far from the middle is turned
	// round before the edge. The laundromat lies beyond the slab and is not part of this.
	inline constexpr double LakebedHalfX = 40000.0;
	inline constexpr double LakebedHalfY = 20000.0;
	/** How far short of the edge he is turned round, and how far inside that line he is set down, in cm. */
	inline constexpr double LakebedTurnBackMargin = 2500.0;
	inline constexpr double LakebedSetBack = 200.0;
	/** Past the slab by more than this, he is somewhere else (the laundromat), not at the edge. */
	inline constexpr double LakebedBeyond = 600.0;
	inline constexpr float LakebedBannerSeconds = 6.0f;

	/** While the phone rings unanswered after the fight, the line about it comes back this often (real seconds). There is no sound to carry it. */
	inline constexpr float PhoneRemindSeconds = 20.0f;

	/** How near the top of the gangway (cm, along the deck) counts as trying to leave, and how far back counts as having given up. */
	inline constexpr double GangwayNear = 220.0;
	inline constexpr double GangwayFar = 420.0;

	// --- Words for the play log ----------------------------------------------------

	const TCHAR* KindWord(ELFInteractKind Kind)
	{
		switch (Kind)
		{
		case ELFInteractKind::Townsperson:    return TEXT("townsperson");
		case ELFInteractKind::Man:            return TEXT("man");
		case ELFInteractKind::Readable:       return TEXT("readable");
		case ELFInteractKind::Phone:          return TEXT("phone");
		case ELFInteractKind::LaundromatExit: return TEXT("laundromat_exit");
		default:                              return TEXT("unknown");
		}
	}

	const TCHAR* ReadableWord(ELFReadable What)
	{
		switch (What)
		{
		case ELFReadable::PopulationSign:   return TEXT("population_sign");
		case ELFReadable::FamilyPhotograph: return TEXT("family_photograph");
		case ELFReadable::Logbook:          return TEXT("logbook");
		case ELFReadable::PikePhotograph:   return TEXT("pike_photograph");
		case ELFReadable::PikeLamp:         return TEXT("pike_lamp");
		case ELFReadable::WireBoard:        return TEXT("wire_board");
		case ELFReadable::WellBuckets:      return TEXT("well_buckets");
		case ELFReadable::Well:             return TEXT("well");
		case ELFReadable::LaidTable:        return TEXT("laid_table");
		case ELFReadable::ClosetDoor:       return TEXT("closet_door");
		case ELFReadable::TicketHutDoor:    return TEXT("ticket_hut_door");
		case ELFReadable::MachineTeague:    return TEXT("machine_teague");
		case ELFReadable::MachinePike:      return TEXT("machine_pike");
		case ELFReadable::MachineMarrow:    return TEXT("machine_marrow");
		case ELFReadable::MachineReese:     return TEXT("machine_reese");
		default:                            return TEXT("unknown");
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

	bool IsReadable(int32 Id)
	{
		return Id >= 0 && Id <= static_cast<int32>(ELFReadable::MachineReese);
	}

	bool IsTownsperson(int32 Id)
	{
		return Id >= 0 && Id < LFTownspersonCount;
	}
}

ALFGameMode::ALFGameMode()
{
	DefaultPawnClass = ALFPlayerCharacter::StaticClass();
	PlayerControllerClass = ALFPlayerController::StaticClass();

	// Game modes do not tick unless asked. This one counts the call's seconds.
	PrimaryActorTick.bCanEverTick = true;
}

void ALFGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// The engine writes its own notices over the view (shaders being prepared and the like).
	// In the game, the screen is the game's own.
	if (!GIsEditor)
	{
		GAreScreenMessagesEnabled = false;
	}

	ULFSessionSubsystem* Session = GetSession();
	Record.StartNight(Session ? Session->GetNight() : 1);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// The level itself is empty. The town is built here, before any player is spawned into it.
	Town = World->SpawnActor<ALFTown>(ALFTown::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	if (Town)
	{
		Town->Build();
		Town->Refresh(Record);
	}
	else
	{
		UE_LOG(LogLowFerry, Error, TEXT("The town could not be spawned."));
	}

	FightDirector = World->SpawnActor<ALFFightDirector>(ALFFightDirector::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	if (!FightDirector)
	{
		UE_LOG(LogLowFerry, Error, TEXT("The fight director could not be spawned."));
	}

	OperatorCall = NewObject<ULFOperatorCall>(this);
	OperatorCall->Init(this);

	if (Session)
	{
		const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
		Fields->SetNumberField(TEXT("seed"), Session->GetFightSeed());
		Session->LogEvent(TEXT("night_begin"), Fields);
	}
}

APawn* ALFGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	// The engine's empty map has no player start. The town says where the night begins.
	const FTransform Arrival = Town ? Town->GetArrivalTransform() : SpawnTransform;
	return Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, Arrival);
}

void ALFGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	Super::HandleStartingNewPlayer_Implementation(NewPlayer);

	if (NewPlayer && Town)
	{
		NewPlayer->SetControlRotation(Town->GetArrivalTransform().Rotator());
	}
	RefreshWorld();
}

void ALFGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	namespace Local = LFGameModePrivate;

	const UWorld* World = GetWorld();
	const float RealSeconds = World ? World->DeltaRealTimeSeconds : DeltaSeconds;

	if (OperatorCall)
	{
		OperatorCall->Tick(RealSeconds);
	}

	ALFPlayerController* Controller = GetLFController();
	ALFPlayerCharacter* Player = GetLFPlayer();

	if (ByPhotograph >= 0.f && Controller && Player)
	{
		if (Controller->IsScreenTaken() || FVector::DistSquared2D(PhotographFeet, Player->GetFeetLocation()) > FMath::Square(LFTuning::PikeLingerReach))
		{
			ByPhotograph = -1.f;
		}
		else if ((ByPhotograph += RealSeconds) >= LFTuning::PikeAsideDelay)
		{
			ByPhotograph = -1.f;
			const FString Aside = LFStory::PikeAside(Record);
			if (!Aside.IsEmpty())
			{
				Record.bHeardPikeAside = true;
				Controller->Announce(Aside, LFTuning::PikeAsideDuration);
				if (ULFSessionSubsystem* Session = GetSession()) Session->LogEvent(TEXT("pike_aside"));
			}
		}
	}

	// The night's first line, once there is a screen to put it on.
	if (!bSaidArrival && Controller && Controller->HasActorBegunPlay() && (!Player || !Player->IsViewingHero()))
	{
		bSaidArrival = true;
		RefreshWorld();
		// Optional rehearsal uses the ordinary deck, retries and aftermath. Keep it
		// distinguishable in the log from a player who actually learned all four secrets.
		if (FParse::Param(FCommandLine::Get(), TEXT("LFDeck")))
		{
			if (ULFSessionSubsystem* Session = GetSession()) Session->LogEvent(TEXT("deck_rehearsal"));
			Record.TakeJob();
			for (int32 Index = 0; Index < LFManCount; ++Index) Record.LearnSecret(LFManAt(Index));
			StartFight();
		}
		else if (Record.Night == 1 && Player && Town && Town->GetPikeHouse().IsBuilt() && Town->GetOffice().IsBuilt()
			&& FParse::Param(FCommandLine::Get(), TEXT("LFPerformances")))
		{
			bRehearsal = true;
			Rehearse(0);
		}
		else if (Record.Night == 1 && FParse::Param(FCommandLine::Get(), TEXT("LFCast")))
		{
			// Start one rehearsal on the walk home. Everyone is here and the phone is quiet.
			if (ULFSessionSubsystem* Session = GetSession()) Session->LogEvent(TEXT("cast_rehearsal"));
			Record.TakeJob();
			for (int32 Index = 0; Index < LFManCount; ++Index) Record.LearnSecret(LFManAt(Index));
			Record.BeginFight();
			for (int32 Index = 0; Index < LFManCount; ++Index) Record.BackDown(LFManAt(Index));
			Record.EndFightIfOver();
			Record.PickUpPhone();
			Record.bOfferMade = true;
			Record.KeepRounds();
			RefreshWorld();
		}
		else
		{
			Controller->Announce(LFStory::ScreenLine(ELFScreenLine::Arrival), Local::ArrivalBannerSeconds);
		}
	}

	// The gangway is barred for the length of the fight. Say so when the player goes to it.
	if (Record.Phase == ELFPhase::Fight && Player && Controller)
	{
		const double Gap = FVector::Dist2D(Player->GetFeetLocation(), LFDeck::GangwayTop());
		if (Gap < Local::GangwayNear)
		{
			if (!bSaidGangwayBarred && !Controller->IsScreenTaken())
			{
				bSaidGangwayBarred = true;
				Controller->Announce(LFStory::ScreenLine(ELFScreenLine::GangwayBarred), Local::GangwayBannerSeconds);
			}
		}
		else if (Gap > Local::GangwayFar)
		{
			bSaidGangwayBarred = false;
		}
	}
	else
	{
		bSaidGangwayBarred = false;
	}

	// The phone goes on ringing, and the screen is the only place it can be heard. Say it again
	// now and then, so a line lost under a pause or a stray click is not lost for good.
	const bool bPhoneWaiting = Record.Phase == ELFPhase::Aftermath && Record.Phone == ELFPhoneState::Ringing
		&& !bInLaundromat && !bLeaving && !(FightDirector && FightDirector->IsFightOn());
	if (!bPhoneWaiting)
	{
		PhoneUnsaidSeconds = 0.0f;
	}
	else if (Controller && !Controller->IsScreenTaken() && !Controller->IsBannerUp())
	{
		PhoneUnsaidSeconds += RealSeconds;
		if (PhoneUnsaidSeconds >= Local::PhoneRemindSeconds)
		{
			PhoneUnsaidSeconds = 0.0f;
			Controller->Announce(LFStory::ScreenLine(ELFScreenLine::PhoneRinging), Local::PhoneRingingBannerSeconds);
		}
	}

	// The lakebed has an edge a long walk from town. Turn him round before he reaches it.
	if (Player && Controller)
	{
		const FVector Feet = Player->GetFeetLocation();
		const double InsideX = Local::LakebedHalfX - Local::LakebedTurnBackMargin;
		const double InsideY = Local::LakebedHalfY - Local::LakebedTurnBackMargin;
		const bool bOnTheSlab = FMath::Abs(Feet.X) < Local::LakebedHalfX + Local::LakebedBeyond
			&& FMath::Abs(Feet.Y) < Local::LakebedHalfY + Local::LakebedBeyond;
		if (bOnTheSlab && (FMath::Abs(Feet.X) > InsideX || FMath::Abs(Feet.Y) > InsideY))
		{
			const FVector Back(
				FMath::Clamp(Feet.X, -(InsideX - Local::LakebedSetBack), InsideX - Local::LakebedSetBack),
				FMath::Clamp(Feet.Y, -(InsideY - Local::LakebedSetBack), InsideY - Local::LakebedSetBack),
				0.0);
			// Facing the middle of town, where the lights are.
			const double YawToTown = FMath::RadiansToDegrees(FMath::Atan2(-Back.Y, -Back.X));
			Player->PlaceAt(Back, YawToTown);
			Controller->Announce(LFStory::ScreenLine(ELFScreenLine::WalkedOffTheEdge), Local::LakebedBannerSeconds);
			if (ULFSessionSubsystem* Session = GetSession())
			{
				Session->LogEvent(TEXT("turned_back_at_edge"));
			}
		}
	}

	// Nothing in town should let the player fall through it. If something does, say so loudly
	// and put them back somewhere the night can go on from.
	if (Player && Player->GetActorLocation().Z < Local::FallDepth)
	{
		const FVector Fell = Player->GetActorLocation();
		UE_LOG(LogLowFerry, Error, TEXT("The player fell out of the world at X=%.0f Y=%.0f Z=%.0f and was put back."), Fell.X, Fell.Y, Fell.Z);

		if (Record.Phase == ELFPhase::Fight)
		{
			Player->PlaceAt(LFDeck::PlayerStartFeet(), LFDeck::PlayerStartYaw());
		}
		else if (bInLaundromat && Town)
		{
			Player->PlaceAt(Town->GetLaundromatArrivalFeet(), Town->GetLaundromatArrivalYaw());
		}
		else if (Town)
		{
			// The arrival is where the middle of the body goes. PlaceAt wants the feet.
			const FTransform Arrival = Town->GetArrivalTransform();
			const FVector FeetBelowCentre = Player->GetActorLocation() - Player->GetFeetLocation();
			Player->PlaceAt(Arrival.GetLocation() - FeetBelowCentre, Arrival.Rotator().Yaw);
			// Out in the open it can only have been the lakebed's edge. Say where he is and why.
			if (Controller)
			{
				Controller->Announce(LFStory::ScreenLine(ELFScreenLine::WalkedOffTheEdge), Local::LakebedBannerSeconds);
			}
		}

		if (ULFSessionSubsystem* Session = GetSession())
		{
			Session->LogEvent(TEXT("fell_out_of_world"));
		}
	}
}

void ALFGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The last chance to write the night down: a quit, or the level going away.
	// Nothing is written if the summary already in the log still holds.
	if (ULFSessionSubsystem* Session = GetSession())
	{
		Session->LogNightSummary(Record);
	}

	Super::EndPlay(EndPlayReason);
}

ULFSessionSubsystem* ALFGameMode::GetSession() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<ULFSessionSubsystem>() : nullptr;
}

ALFPlayerController* ALFGameMode::GetLFController() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	const UGameInstance* GameInstance = World->GetGameInstance();
	APlayerController* First = GameInstance ? GameInstance->GetFirstLocalPlayerController(World) : nullptr;
	if (!First)
	{
		First = World->GetFirstPlayerController();
	}
	return Cast<ALFPlayerController>(First);
}

ALFPlayerCharacter* ALFGameMode::GetLFPlayer() const
{
	const ALFPlayerController* Controller = GetLFController();
	return Controller ? Cast<ALFPlayerCharacter>(Controller->GetPawn()) : nullptr;
}

void ALFGameMode::Interact(const FLFInteractPoint& Point)
{
	namespace Local = LFGameModePrivate;

	if (bLeaving)
	{
		return;
	}

	// Kept by value: what follows can make the town rewrite its list of points.
	const ELFInteractKind Kind = Point.Kind;
	const int32 Id = Point.Id;

	ALFPlayerController* Controller = GetLFController();
	ULFSessionSubsystem* Session = GetSession();
	TWeakObjectPtr<ALFGameMode> WeakThis(this);

	const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
	Fields->SetStringField(TEXT("kind"), Local::KindWord(Kind));

	switch (Kind)
	{
	case ELFInteractKind::Townsperson:
	{
		if (!Local::IsTownsperson(Id))
		{
			return;
		}
		const ELFTownsperson Who = static_cast<ELFTownsperson>(Id);
		Fields->SetStringField(TEXT("who"), LFStory::TownspersonName(Who));
		if (Session)
		{
			Session->LogEvent(TEXT("interact"), Fields);
		}

		const FLFTalk Talk = LFStory::Talk(Who, Record);
		const bool bGivesJob = Talk.bGivesJob;
		const bool bGivesSecret = Talk.bGivesSecret;
		const bool bOffersReady = Talk.bOffersReady;
		const ELFMan Secret = Talk.Secret;

		// What the talk changes is applied when the last line has been read, not before.
		TFunction<void()> Then = [WeakThis, bGivesJob, bGivesSecret, bOffersReady, Secret]()
		{
			ALFGameMode* Self = WeakThis.Get();
			if (!Self || !(bGivesJob || bGivesSecret || bOffersReady))
			{
				return;
			}

			namespace Inner = LFGameModePrivate;
			ULFSessionSubsystem* PlayLog = Self->GetSession();
			ALFPlayerController* Screen = Self->GetLFController();

			if (bGivesJob && Self->Record.TakeJob() && PlayLog)
			{
				PlayLog->LogEvent(TEXT("job_taken"));
			}

			if (bGivesSecret && Self->Record.LearnSecret(Secret))
			{
				if (Screen)
				{
					Screen->Announce(LFStory::SecretLearnedLine(Secret, Self->Record), Inner::SecretBannerSeconds);
				}
				if (PlayLog)
				{
					const TSharedPtr<FJsonObject> Learned = MakeShared<FJsonObject>();
					Learned->SetStringField(TEXT("man"), LFStory::ManName(Secret));
					PlayLog->LogEvent(TEXT("secret_learned"), Learned);
				}
			}

			Self->RefreshWorld();

			if (bOffersReady && Screen && Self->Record.Phase == ELFPhase::AskAround)
			{
				TArray<FString> Lines;
				Lines.Add(LFStory::ScreenLine(ELFScreenLine::ReadyQuestion));
				TArray<FString> Choices;
				Choices.Add(LFStory::ScreenLine(ELFScreenLine::ReadyYes));
				Choices.Add(LFStory::ScreenLine(ELFScreenLine::ReadyNo));

				TWeakObjectPtr<ALFGameMode> WeakSelf(Self);
				Screen->ShowCard(FString(), Lines, Choices, [WeakSelf](int32 Choice)
				{
					ALFGameMode* Mode = WeakSelf.Get();
					if (!Mode)
					{
						return;
					}
					if (ULFSessionSubsystem* Log = Mode->GetSession())
					{
						const TSharedPtr<FJsonObject> Answer = MakeShared<FJsonObject>();
						Answer->SetBoolField(TEXT("ready"), Choice == 0);
						Log->LogEvent(TEXT("ready_answer"), Answer);
					}
					if (Choice == 0)
					{
						Mode->StartFight();
					}
				});
			}
		};

		if (Controller)
		{
			Controller->ShowSpeech(Talk.Lines, MoveTemp(Then), &Point);
		}
		else
		{
			Then();
		}
		return;
	}

	case ELFInteractKind::Man:
	{
		if (!LFIsManIndex(Id))
		{
			return;
		}
		const ELFMan Man = LFManAt(Id);
		Fields->SetStringField(TEXT("who"), LFStory::ManName(Man));
		if (Session)
		{
			Session->LogEvent(TEXT("interact"), Fields);
		}
		if (Controller)
		{
			Controller->ShowSpeech(LFStory::TalkToMan(Man, Record), nullptr, &Point);
		}
		return;
	}

	case ELFInteractKind::Readable:
	{
		if (!Local::IsReadable(Id))
		{
			return;
		}
		const ELFReadable What = static_cast<ELFReadable>(Id);
		const bool bIsDoor = Record.DoorsOpen() && (What == ELFReadable::ClosetDoor || What == ELFReadable::TicketHutDoor);
		Fields->SetStringField(TEXT("what"), Local::ReadableWord(What));
		Fields->SetBoolField(TEXT("door_open"), bIsDoor);
		if (Session)
		{
			Session->LogEvent(TEXT("interact"), Fields);
		}

		// Once the fight is over, two of the things you could only look at lead somewhere.
		if (bIsDoor && What == ELFReadable::ClosetDoor)
		{
			EnterLaundromat();
		}
		else if (bIsDoor)
		{
			ShowNightCard();
		}
		else if (Controller)
		{
			if (What == ELFReadable::PikePhotograph && Town && Town->GetPikeHouse().IsBuilt())
			{
				Controller->ShowSpeech(LFStory::Read(What, Record), [WeakThis]()
				{
					ALFGameMode* Mode = WeakThis.Get();
					if (!Mode || LFStory::PikeAside(Mode->Record).IsEmpty()) return;
					if (const ALFPlayerCharacter* Guest = Mode->GetLFPlayer())
					{
						Mode->PhotographFeet = Guest->GetFeetLocation();
						Mode->ByPhotograph = 0.f;
					}
				}, &Point);
				Controller->Hud().Photograph = Town->GetPikeHouse().Photograph();
				return;
			}
			Controller->ShowSpeech(LFStory::Read(What, Record), nullptr, &Point);
			if (What == ELFReadable::FamilyPhotograph && Town)
			{
				Controller->Hud().Photograph = Town->GetFerry().Photograph();
			}
		}
		return;
	}

	case ELFInteractKind::Phone:
	{
		const ELFPhoneState Phone = Record.Phone;
		const bool bQuiet = IsPhoneQuiet();
		bool bPickedUp = false;

		if (Phone == ELFPhoneState::Ringing && !bQuiet && OperatorCall)
		{
			// Picking up reports back through OnCallChanged, which does the refreshing.
			bPickedUp = OperatorCall->PickUp();
		}
		else if (Phone == ELFPhoneState::Dead && Controller)
		{
			TArray<FLFSpeech> Lines;
			FLFSpeech& Line = Lines.AddDefaulted_GetRef();
			Line.Text = LFStory::ScreenLine(ELFScreenLine::LineDead);
			Controller->ShowSpeech(Lines);
		}

		Fields->SetStringField(TEXT("phone"), Local::PhoneWord(Phone));
		Fields->SetBoolField(TEXT("picked_up"), bPickedUp);
		if (Session)
		{
			Session->LogEvent(TEXT("interact"), Fields);
		}
		return;
	}

	case ELFInteractKind::LaundromatExit:
	{
		if (Session)
		{
			Session->LogEvent(TEXT("interact"), Fields);
		}
		LeaveLaundromat();
		return;
	}

	default:
		return;
	}
}

void ALFGameMode::StartFight()
{
	namespace Local = LFGameModePrivate;

	if (Record.Phase != ELFPhase::AskAround || bLeaving)
	{
		return;
	}

	ULFSessionSubsystem* Session = GetSession();
	if (Session)
	{
		int32 SecretsKnown = 0;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			SecretsKnown += Record.bSecretKnown[Index] ? 1 : 0;
		}

		const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
		Fields->SetNumberField(TEXT("seed"), Session->GetFightSeed());
		Fields->SetNumberField(TEXT("secrets_known"), SecretsKnown);
		Session->LogEvent(TEXT("fight_ready"), Fields);
	}

	TWeakObjectPtr<ALFGameMode> WeakThis(this);
	TFunction<void()> AtDark = [WeakThis]()
	{
		ALFGameMode* Self = WeakThis.Get();
		// BeginFight says no if the night has already moved on (asked twice during one fade).
		if (!Self || !Self->Record.BeginFight())
		{
			return;
		}

		if (Self->Town)
		{
			Self->Town->SetFightStaging(true);
		}
		if (ALFPlayerController* Screen = Self->GetLFController())
		{
			// Whatever line was still up belongs to the evening, not to the deck.
			Screen->Announce(FString(), 0.0f);
		}
		Self->RefreshWorld();

		if (Self->FightDirector)
		{
			const ULFSessionSubsystem* Seeds = Self->GetSession();
			Self->FightDirector->BeginFight(Self->Record, Seeds ? Seeds->GetFightSeed() : 1);
		}
	};

	if (ALFPlayerController* Controller = GetLFController())
	{
		Controller->FadeThrough(FLinearColor::Black, Local::NightfallFadeSeconds, MoveTemp(AtDark));
	}
	else
	{
		AtDark();
	}
}

void ALFGameMode::OnFightWon()
{
	namespace Local = LFGameModePrivate;

	if (Town)
	{
		Town->SetFightStaging(false);
	}
	RefreshWorld();

	if (ALFPlayerCharacter* Player = GetLFPlayer())
	{
		Player->SetGunDrawn(false);
	}
	if (ALFPlayerController* Controller = GetLFController())
	{
		Controller->SetHint(FString());
		Controller->Announce(LFStory::ScreenLine(ELFScreenLine::PhoneRinging), Local::PhoneRingingBannerSeconds);
	}
	PhoneUnsaidSeconds = 0.0f;

	if (ULFSessionSubsystem* Session = GetSession())
	{
		const TSharedPtr<FJsonObject> Fields = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> Men;
		for (int32 Index = 0; Index < LFManCount; ++Index)
		{
			const TSharedPtr<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("name"), LFStory::ManName(LFManAt(Index)));
			Entry->SetStringField(TEXT("fate"), Local::FateWord(Record.Fate[Index]));
			Men.Add(MakeShared<FJsonValueObject>(Entry));
		}
		Fields->SetArrayField(TEXT("men"), Men);
		Fields->SetNumberField(TEXT("attempts"), Record.FightAttempts);
		Fields->SetNumberField(TEXT("live_rounds"), Record.LiveRounds());
		Fields->SetNumberField(TEXT("population"), Record.Population());
		Session->LogEvent(TEXT("fight_over"), Fields);
	}
}

void ALFGameMode::EnterLaundromat()
{
	namespace Local = LFGameModePrivate;

	if (!Record.DoorsOpen() || bInLaundromat || bLeaving || !Town)
	{
		return;
	}

	if (ULFSessionSubsystem* Session = GetSession())
	{
		Session->LogEvent(TEXT("laundromat_enter"));
	}

	TWeakObjectPtr<ALFGameMode> WeakThis(this);
	TFunction<void()> AtDark = [WeakThis]()
	{
		ALFGameMode* Self = WeakThis.Get();
		if (!Self || !Self->Town || Self->bInLaundromat)
		{
			return;
		}

		Self->bInLaundromat = true;
		Self->Town->SetInLaundromat(true, Self->Record);
		if (ALFPlayerCharacter* Player = Self->GetLFPlayer())
		{
			Player->PlaceAt(Self->Town->GetLaundromatArrivalFeet(), Self->Town->GetLaundromatArrivalYaw());
		}
		if (ALFPlayerController* Screen = Self->GetLFController())
		{
			Screen->Announce(LFStory::ScreenLine(ELFScreenLine::Laundromat), LFGameModePrivate::LaundromatBannerSeconds);
		}
	};

	if (ALFPlayerController* Controller = GetLFController())
	{
		Controller->FadeThrough(FLinearColor::White, Local::ClosetFadeSeconds, MoveTemp(AtDark));
	}
	else
	{
		AtDark();
	}
}

void ALFGameMode::LeaveLaundromat()
{
	namespace Local = LFGameModePrivate;

	if (!bInLaundromat || bLeaving || !Town)
	{
		return;
	}

	if (ULFSessionSubsystem* Session = GetSession())
	{
		Session->LogEvent(TEXT("laundromat_leave"));
	}

	TWeakObjectPtr<ALFGameMode> WeakThis(this);
	TFunction<void()> AtDark = [WeakThis]()
	{
		ALFGameMode* Self = WeakThis.Get();
		if (!Self || !Self->Town || !Self->bInLaundromat)
		{
			return;
		}

		// Walking out with the receiver in your hand puts it down.
		if (Self->OperatorCall && Self->OperatorCall->IsOpen())
		{
			Self->OperatorCall->PutDown();
		}

		Self->bInLaundromat = false;
		Self->Town->SetInLaundromat(false, Self->Record);
		if (ALFPlayerCharacter* Player = Self->GetLFPlayer())
		{
			Player->PlaceAt(Self->Town->GetClosetReturnFeet(), Self->Town->GetClosetReturnYaw());
		}
		Self->RefreshWorld();
	};

	if (ALFPlayerController* Controller = GetLFController())
	{
		Controller->FadeThrough(FLinearColor::White, Local::ClosetFadeSeconds, MoveTemp(AtDark));
	}
	else
	{
		AtDark();
	}
}

void ALFGameMode::OnCallChanged()
{
	// The receiver went down mid-call. It rings again, but not this instant.
	if (LastPhone == ELFPhoneState::InCall && Record.Phone == ELFPhoneState::Ringing)
	{
		PhoneQuietUntil = FPlatformTime::Seconds() + LFTuning::PhoneRingAgainSeconds;
	}
	LastPhone = Record.Phone;

	RefreshWorld();
}

bool ALFGameMode::IsPhoneQuiet() const
{
	return Record.Phone == ELFPhoneState::Ringing && FPlatformTime::Seconds() < PhoneQuietUntil;
}

void ALFGameMode::ShowNightCard()
{
	if (bLeaving)
	{
		return;
	}

	ULFSessionSubsystem* Session = GetSession();
	if (Session)
	{
		Session->LogEvent(TEXT("night_card"));
		Session->LogNightSummary(Record);
	}

	ALFPlayerController* Controller = GetLFController();
	if (!Controller)
	{
		return;
	}

	// The card's first line is its heading.
	TArray<FString> Lines = LFStory::NightCard(Record);
	FString Title;
	if (Lines.Num() > 0)
	{
		Title = Lines[0];
		Lines.RemoveAt(0);
	}

	TArray<FString> Choices;
	Choices.Add(LFStory::ScreenLine(ELFScreenLine::CardStepThrough));
	Choices.Add(LFStory::ScreenLine(ELFScreenLine::CardNotYet));

	TWeakObjectPtr<ALFGameMode> WeakThis(this);
	Controller->ShowCard(Title, Lines, Choices, [WeakThis](int32 Choice)
	{
		ALFGameMode* Self = WeakThis.Get();
		if (Self && Choice == 0)
		{
			Self->StepThroughLastDoor();
		}
	});
}

void ALFGameMode::StepThroughLastDoor()
{
	namespace Local = LFGameModePrivate;

	if (bLeaving)
	{
		return;
	}
	bLeaving = true;

	if (ULFSessionSubsystem* Session = GetSession())
	{
		Session->LogNightSummary(Record);
		Session->LogEvent(TEXT("last_door"));
	}

	TWeakObjectPtr<ALFGameMode> WeakThis(this);
	TFunction<void()> Then = [WeakThis]()
	{
		ALFGameMode* Self = WeakThis.Get();
		const UWorld* World = Self ? Self->GetWorld() : nullptr;
		if (!World)
		{
			return;
		}

		// Only the count of nights and the play log go through the door.
		if (ULFSessionSubsystem* Nights = Self->GetSession())
		{
			Nights->AdvanceNight();
		}

		// The same map again. Reloading it is what makes the next night start clean.
		const FString MapName = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
		UGameplayStatics::OpenLevel(Self, FName(*MapName));
	};

	if (ALFPlayerController* Controller = GetLFController())
	{
		Controller->FadeOut(Local::LastDoorDusk(), Local::LastDoorFadeSeconds, MoveTemp(Then));
	}
	else
	{
		Then();
	}
}

void ALFGameMode::Rehearse(int32 Choice)
{
	if (!bRehearsal || Record.Night != 1 || bInLaundromat || Choice < 0 || Choice > 3) return;
	ALFPlayerCharacter* Player = GetLFPlayer();
	const ALFPlayerController* Controller = GetLFController();
	if (!Player || !Controller || Controller->IsScreenTaken()) return;
	if (Record.Phase != ELFPhase::Arrive && Record.Phase != ELFPhase::WalkHome) return;
	if (Choice == 3)
	{
		const ELFMan Before = bWindow ? ELFMan::Pike : ELFMan::Marrow;
		Choice = Record.IsForgotten(Before) ? 2 : Record.IsReturned(Before) ? 1 : 0;
		bWindow = !bWindow;
	}
	const ELFMan Focus = bWindow ? ELFMan::Pike : ELFMan::Marrow;
	// Reset the visit even when repeating a take. Only the record decides
	// who is standing there, which print is in the frame and what they say.
	Record.StartNight(1);
	RefreshWorld();
	Record.TakeJob();
	for (int32 I = 0; I < LFManCount; ++I) Record.LearnSecret(LFManAt(I));
	Record.BeginFight();
	for (int32 I = 0; I < LFManCount; ++I)
	{
		if (LFManAt(I) == Focus && Choice > 0)
		{
			FLFShotRecord Shot;
			Shot.Chamber = Record.FireRound();
			Shot.End = ELFShotEnd::Killed;
			Shot.Man = I;
			Record.RecordShot(Shot);
		}
		else Record.BackDown(LFManAt(I));
	}
	Record.EndFightIfOver();
	Record.PickUpPhone();
	Record.bOfferMade = true;
	if (Choice == 1) Record.Trade(LFReturnedFor(Focus));
	else Record.KeepRounds();
	RefreshWorld();
	Player->FrameRehearsal(bWindow);
	if (ULFSessionSubsystem* Session = GetSession()) Session->LogEvent(TEXT("performance_rehearsal"));
}

bool ALFGameMode::SpeakAtRehearsal()
{
	ALFPlayerCharacter* Player = GetLFPlayer();
	if (!bRehearsal || !Town || !Player || !Player->IsViewingRehearsal() || Record.Phase != ELFPhase::WalkHome) return false;

	// Step to the same place as an ordinary visitor. When the visitor is
	// missing, the woman still at work has her own line about the evening.
	const ELFMan Visitor = bWindow ? ELFMan::Pike : ELFMan::Marrow;
	const ELFTownsperson Local = bWindow ? ELFTownsperson::Hester : ELFTownsperson::Ines;
	const FLFInteractPoint* Point = Record.IsHere(Visitor)
		? Town->FindPoint(ELFInteractKind::Man, LFIndex(Visitor))
		: Town->FindPoint(ELFInteractKind::Townsperson, int32(Local));
	if (!Point || !Point->bEnabled) return false;
	Player->PlaceAt(Point->StandFeet, (Point->Location - Point->StandFeet).Rotation().Yaw);
	Interact(*Point);
	return true;
}

void ALFGameMode::RefreshWorld()
{
	if (Town)
	{
		Town->Refresh(Record);
		// Refresh sets the look the record implies. Inside the laundromat, that is the wrong one.
		if (bInLaundromat)
		{
			Town->SetInLaundromat(true, Record);
		}
	}

	if (ALFPlayerController* Controller = GetLFController())
	{
		FLFHudModel& Hud = Controller->Hud();
		for (int32 Index = 0; Index < LFChamberCount; ++Index)
		{
			Hud.Chambers[Index] = Record.Chambers[Index];
			Hud.CasingNames[Index] = LFStory::CasingName(Index, Record);
		}
		Hud.Night = Record.Night;
		Hud.bGunDrawn = Record.Phase == ELFPhase::Fight;
	}
}
