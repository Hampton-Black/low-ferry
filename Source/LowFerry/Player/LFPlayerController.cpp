#include "Player/LFPlayerController.h"

#include "CollisionQueryParams.h"
#include "Dev/LFAutoPlaySubsystem.h"
#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/HitResult.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/LFGameMode.h"
#include "Game/LFSessionSubsystem.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "InputMappingContext.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Player/LFPlayerCharacter.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFTuning.h"
#include "UI/LFHudModel.h"
#include "UI/SLFHud.h"
#include "World/LFTown.h"

namespace LFPlayerControllerPrivate
{
	/**
	 * A scripted run plays the game by itself: the real keyboard and mouse are left alone.
	 * Not so when it was started with -AutoPlayRealInput: that run presses real keys, so
	 * everything is bound and live as it is for a person.
	 */
	bool IsScripted()
	{
		static const bool bScripted = ULFAutoPlaySubsystem::IsRequested()
			&& !FParse::Param(FCommandLine::Get(), TEXT("AutoPlayRealInput"));
		return bScripted;
	}

	/** A thing counts as hidden when the sight line to it stops this much (cm) shorter than it does from the thing's own stand spot. Less than the thinnest wall. */
	inline constexpr double SightSlack = 15.0;

	/** How far short of To (cm) a sight line from From stops. 0 when nothing solid is in the way. */
	double SightShortfall(const UWorld& World, const FVector& From, const FVector& To, const AActor* Ignored)
	{
		const FCollisionQueryParams Params(FName(TEXT("LFFocusSight")), false, Ignored);
		FHitResult Hit;
		if (!World.LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params))
		{
			return 0.0;
		}
		return Hit.bStartPenetrating ? FVector::Dist(From, To) : FVector::Dist(FVector(Hit.ImpactPoint), To);
	}

	/** The E key reaches things within about 70 degrees either side of where the camera looks. */
	inline constexpr double FocusMinDot = 0.342;
	/** Things more than this far above or below the chest are on another floor. */
	inline constexpr double FocusMaxHeightGap = 150.0;
	/** Standing this close (cm, along the ground) counts as facing it whichever way the camera points. */
	inline constexpr double FocusAlwaysWithin = 40.0;

	inline constexpr double HurtFlashSeconds = 0.5;
	/** After the call panel closes, the pause key is deaf for this long (real seconds), so the Escape that hung up does not also pause. */
	inline constexpr double PauseQuietSeconds = 1.0;
	/** The longest step a fade takes in one frame, so a hitch cannot swallow it whole. */
	inline constexpr float FadeMaxStep = 0.1f;
	/** The shortest fade, to keep the arithmetic away from zero. */
	inline constexpr float FadeMinSeconds = 0.01f;

	/** The character's own mapping context sits at 0; the screen's keys go above it. */
	inline constexpr int32 ScreenKeysPriority = 1;

	/** Puts the screen's keys in front of the local player. Safe to repeat. */
	void AddScreenKeys(const APlayerController& Controller, const UInputMappingContext* Context)
	{
		const ULocalPlayer* LocalPlayer = Controller.GetLocalPlayer();
		if (!Context || !LocalPlayer)
		{
			return;
		}
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
		{
			Subsystem->AddMappingContext(Context, ScreenKeysPriority);
		}
	}

	/** A later night opens on the colour the last door closed on, and clears from it over this long. */
	inline constexpr float NightFadeInSeconds = 1.2f;
	FLinearColor LastDoorDusk()
	{
		return FLinearColor(0.85f, 0.55f, 0.3f);
	}
}

bool ALFPlayerController::IsRealInputLive()
{
	return !LFPlayerControllerPrivate::IsScripted();
}

ALFPlayerController::ALFPlayerController()
{
	// Config/DefaultInput.ini says the same; this makes a missing ini line harmless.
	OverridePlayerInputClass = UEnhancedPlayerInput::StaticClass();

	// The screen's data exists from the first moment, so the game mode can write the cylinder
	// into it before play begins. Only the widget waits for BeginPlay.
	HudModel = MakeShared<FLFHudModel>();
}

void ALFPlayerController::BeginPlay()
{
	Super::BeginPlay();

	namespace Local = LFPlayerControllerPrivate;

	if (!HudModel.IsValid())
	{
		HudModel = MakeShared<FLFHudModel>();
	}

	TWeakObjectPtr<ALFPlayerController> WeakThis(this);
	HudModel->OnCardChoice = [WeakThis](int32 Index)
	{
		if (ALFPlayerController* Self = WeakThis.Get())
		{
			Self->PickCardChoice(Index);
		}
	};

	HudModel->OnCombatSetting = [WeakThis](int32 FunctionKey)
	{
		if (ALFPlayerController* Self = WeakThis.Get()) Self->OnCombatSetting(FunctionKey);
	};
	ShowCombatSettings();

	// There is no viewport to draw on in a headless run.
	if (IsLocalController() && FSlateApplication::IsInitialized() && !HudWidget.IsValid())
	{
		UWorld* World = GetWorld();
		if (UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr)
		{
			SAssignNew(HudWidget, SLFHud).Model(HudModel);
			Viewport->AddViewportWidgetContent(HudWidget.ToSharedRef(), 10);
		}
	}

	// Stepping through the last door left the screen covered in dusk. The next night clears from it.
	const UGameInstance* GameInstance = GetGameInstance();
	const ULFSessionSubsystem* Session = GameInstance ? GameInstance->GetSubsystem<ULFSessionSubsystem>() : nullptr;
	if (Session && Session->GetNight() > 1)
	{
		HudModel->FadeColor = Local::LastDoorDusk();
		HudModel->FadeAlpha = 1.0f;
		FadeSeconds = Local::NightFadeInSeconds;
		bFadeBack = true;
		FadeAction = nullptr;
		FadePhase = 3;
	}

	if (Local::IsScripted())
	{
		// A scripted run drives the game itself. Leave the real mouse and keyboard alone,
		// and do not capture the cursor of whoever is using the computer.
		SetIgnoreLookInput(true);
		SetIgnoreMoveInput(true);
		SetInputMode(FInputModeUIOnly());
		SetShowMouseCursor(true);
		return;
	}

	Local::AddScreenKeys(*this, UiContext);

	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
}

void ALFPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Slate added to the viewport outlives the level. Left behind, it would sit under the next night's screen.
	if (HudWidget.IsValid())
	{
		UWorld* World = GetWorld();
		UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
		if (!Viewport && GEngine)
		{
			Viewport = GEngine->GameViewport;
		}
		if (Viewport)
		{
			Viewport->RemoveViewportWidgetContent(HudWidget.ToSharedRef());
		}
		HudWidget.Reset();
	}

	// The model stays (other actors may still write to it while the level comes down), but nothing calls back through it any more.
	if (HudModel.IsValid())
	{
		HudModel->OnCallerLine = nullptr;
		HudModel->OnOfferChoice = nullptr;
		HudModel->OnCallEscape = nullptr;
		HudModel->OnCardChoice = nullptr;
		HudModel->OnCombatSetting = nullptr;
	}
	SpeechDone = nullptr;
	CardChoice = nullptr;
	FadeAction = nullptr;
	Focus = nullptr;
	CallFocusTicks = 0;

	Super::EndPlay(EndPlayReason);
}

void ALFPlayerController::SetupInputComponent()
{
	// The engine would make this component from an ini setting. Making it here keeps a missing ini line harmless.
	if (!InputComponent)
	{
		InputComponent = NewObject<UEnhancedInputComponent>(this, TEXT("PC_InputComponent0"));
		InputComponent->RegisterComponent();
	}

	Super::SetupInputComponent();

	// Made once; a scripted run has no keys at all, unless it presses real ones.
	if (UiContext || LFPlayerControllerPrivate::IsScripted())
	{
		return;
	}

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!ensureMsgf(Input, TEXT("Enhanced Input is not active on the player controller: check Config/DefaultInput.ini")))
	{
		return;
	}

	UiContext = NewObject<UInputMappingContext>(this, TEXT("IMC_LowFerryScreen"));
	UiActions.Reset();

	auto MakeKeyAction = [this](const FString& Name) -> UInputAction*
	{
		UInputAction* Action = NewObject<UInputAction>(this, *Name);
		Action->ValueType = EInputActionValueType::Boolean;
		UiActions.Add(Action);
		return Action;
	};

	// Enter moves speech on.
	UInputAction* Advance = MakeKeyAction(TEXT("IA_Advance"));
	UiContext->MapKey(Advance, EKeys::Enter);
	Input->BindAction(Advance, ETriggerEvent::Started, this, &ALFPlayerController::AdvanceSpeech);

	// Space moves speech on too, and in the fight it fires: a trackpad cannot hold one button and click the other.
	UInputAction* Space = MakeKeyAction(TEXT("IA_Space"));
	UiContext->MapKey(Space, EKeys::SpaceBar);
	Input->BindAction(Space, ETriggerEvent::Started, this, &ALFPlayerController::OnSpaceKey);

	// 1 to 4 answer a card.
	const FKey ChoiceKeys[4] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		UInputAction* Choice = MakeKeyAction(FString::Printf(TEXT("IA_Choice%d"), Index + 1));
		UiContext->MapKey(Choice, ChoiceKeys[Index]);
		Input->BindAction(Choice, ETriggerEvent::Started, this, &ALFPlayerController::OnChoiceKey, Index);
	}

	const FKey SettingKeys[] = { EKeys::F6, EKeys::F7, EKeys::F8, EKeys::F9, EKeys::F10 };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(SettingKeys); ++Index)
	{
		UInputAction* Setting = MakeKeyAction(FString::Printf(TEXT("IA_CombatSetting%d"), Index));
		UiContext->MapKey(Setting, SettingKeys[Index]);
		Input->BindAction(Setting, ETriggerEvent::Started, this, &ALFPlayerController::OnCombatSetting, 6 + Index);
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("LFCompare")) && FParse::Param(FCommandLine::Get(), TEXT("LFDeck")))
	{
		UInputAction* SwitchTake = MakeKeyAction(TEXT("IA_SwitchAnimation"));
		UiContext->MapKey(SwitchTake, EKeys::T);
		Input->BindAction(SwitchTake, ETriggerEvent::Started, this, &ALFPlayerController::OnSwitchAnimation);

		UInputAction* Replay = MakeKeyAction(TEXT("IA_ReplayDeck"));
		UiContext->MapKey(Replay, EKeys::R);
		Input->BindAction(Replay, ETriggerEvent::Started, this, &ALFPlayerController::OnReplayDeck);
	}

	// Escape and P: the pause card, open and shut.
	UInputAction* Pause = MakeKeyAction(TEXT("IA_Pause"));
	UiContext->MapKey(Pause, EKeys::Escape);
	UiContext->MapKey(Pause, EKeys::P);
	Input->BindAction(Pause, ETriggerEvent::Started, this, &ALFPlayerController::OnPauseKey);

	// BeginPlay does this too. Whichever comes second changes nothing.
	LFPlayerControllerPrivate::AddScreenKeys(*this, UiContext);
}

void ALFPlayerController::UpdateAnimationLabel()
{
	const ALFPlayerCharacter* Player = Cast<ALFPlayerCharacter>(GetPawn());
	if (!Player) return;
	HudModel->bAnimationCompare = Player->CanCompareAnimations();
	if (!HudModel->bAnimationCompare) HudModel->AnimationLabel = TEXT("A    /    Take B unavailable");
	else if (!Player->IsAnimationB()) HudModel->AnimationLabel = TEXT("A    /    Original");
	else HudModel->AnimationLabel = Player->UsesQuickDrawClip() ? TEXT("B    /    Cosindra + Rokoko") : TEXT("B    /    Rokoko");
}

void ALFPlayerController::OnSwitchAnimation()
{
	ALFPlayerCharacter* Player = Cast<ALFPlayerCharacter>(GetPawn());
	ULFSessionSubsystem* Session = GetGameInstance()->GetSubsystem<ULFSessionSubsystem>();
	if (IsScreenTaken() || !Session || !Session->bCompareAnimations || !Player || !Player->CanCompareAnimations()) return;
	Session->bAnimationB = !Player->IsAnimationB();
	Player->SelectAnimation(Session->bAnimationB);
	UpdateAnimationLabel();
	Session->LogEvent(Session->bAnimationB ? TEXT("animation_b") : TEXT("animation_a"));
}

void ALFPlayerController::OnReplayDeck()
{
	ULFSessionSubsystem* Session = GetGameInstance()->GetSubsystem<ULFSessionSubsystem>();
	if (IsScreenTaken() || !Session || !Session->bCompareAnimations || !GetWorld()) return;
	Session->LogEvent(TEXT("animation_replay"));
	const FString Map = UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName());
	UGameplayStatics::OpenLevel(this, FName(*Map));
}

void ALFPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	namespace Local = LFPlayerControllerPrivate;

	if (!HudModel.IsValid())
	{
		return;
	}

	if (HudModel->AnimationLabel.IsEmpty() && GetGameInstance())
	{
		const ULFSessionSubsystem* Session = GetGameInstance()->GetSubsystem<ULFSessionSubsystem>();
		if (Session && Session->bCompareAnimations) UpdateAnimationLabel();
	}

	// --- The fade ---
	const float Step = FMath::Clamp(DeltaSeconds, 0.0f, Local::FadeMaxStep) / FMath::Max(FadeSeconds, Local::FadeMinSeconds);
	switch (FadePhase)
	{
	case 1:
		HudModel->FadeAlpha = FMath::Min(HudModel->FadeAlpha + Step, 1.0f);
		if (HudModel->FadeAlpha >= 1.0f)
		{
			FadePhase = 2;
		}
		break;

	case 2:
	{
		// One covered frame has been drawn. Do the work now, where nobody can see it.
		HudModel->FadeAlpha = 1.0f;
		TFunction<void()> Action = MoveTemp(FadeAction);
		FadeAction = nullptr;
		FadePhase = bFadeBack ? 3 : 4;
		if (Action)
		{
			// May start another fade; the state above is already settled for that.
			Action();
		}
		break;
	}

	case 3:
		HudModel->FadeAlpha = FMath::Max(HudModel->FadeAlpha - Step, 0.0f);
		if (HudModel->FadeAlpha <= 0.0f)
		{
			FadePhase = 0;
		}
		break;

	case 4:
		HudModel->FadeAlpha = 1.0f;
		break;

	default:
		break;
	}

	// --- The red flash ---
	const double SinceHurt = FPlatformTime::Seconds() - HurtAt;
	HudModel->HurtAlpha = static_cast<float>(FMath::Clamp(1.0 - SinceHurt / Local::HurtFlashSeconds, 0.0, 1.0));

	UpdatePrompt();
	UpdateMoveLock();

	// --- The call's text box ---
	// Opening the panel hands the keyboard to the whole screen layer at the end of that frame.
	// Hand it on to the text box once that has happened.
	if (CallFocusTicks > 0)
	{
		--CallFocusTicks;
		if (CallFocusTicks == 0 && HudModel->bCallOpen && HudWidget.IsValid())
		{
			HudWidget->FocusCall();
		}
	}
}

// --- Speech -----------------------------------------------------------------

void ALFPlayerController::ShowSpeech(const TArray<FLFSpeech>& Lines, TFunction<void()> OnDone, const FLFInteractPoint* Subject)
{
	if (Lines.Num() == 0)
	{
		if (OnDone)
		{
			OnDone();
		}
		return;
	}

	// New speech replaces whatever was up. What the old speech would have done on closing is dropped with it.
	SpeechLines = Lines;
	SpeechIndex = 0;
	SpeechDone = MoveTemp(OnDone);

	HudModel->bSpeechOpen = true;
	HudModel->Photograph.Reset();
	if (ALFPlayerCharacter* Player = Cast<ALFPlayerCharacter>(GetPawn())) Player->FrameSubject(Subject);
	HudModel->Speaker = SpeechLines[0].Speaker;
	HudModel->SpeechText = SpeechLines[0].Text;
}

void ALFPlayerController::AdvanceSpeech()
{
	if (!IsSpeechOpen())
	{
		return;
	}

	++SpeechIndex;
	if (SpeechLines.IsValidIndex(SpeechIndex))
	{
		HudModel->Speaker = SpeechLines[SpeechIndex].Speaker;
		HudModel->SpeechText = SpeechLines[SpeechIndex].Text;
		return;
	}

	// Close first, then run what follows: it may open more speech or a card.
	TFunction<void()> Done = MoveTemp(SpeechDone);
	SpeechDone = nullptr;
	SpeechLines.Reset();
	SpeechIndex = 0;
	HudModel->bSpeechOpen = false;
	HudModel->Photograph.Reset();
	if (ALFPlayerCharacter* Player = Cast<ALFPlayerCharacter>(GetPawn())) Player->FrameSubject(nullptr);
	HudModel->Speaker.Reset();
	HudModel->SpeechText.Reset();

	if (Done)
	{
		Done();
	}
}

bool ALFPlayerController::IsSpeechOpen() const
{
	return HudModel.IsValid() && HudModel->bSpeechOpen;
}

// --- Cards --------------------------------------------------------------------

void ALFPlayerController::ShowCard(const FString& Title, const TArray<FString>& Lines, const TArray<FString>& Choices, TFunction<void(int32)> OnChoice)
{
	CardChoice = MoveTemp(OnChoice);
	// Whoever shows the pause card says so after this call.
	bPauseCardUp = false;
	HudModel->bPauseHelp = false;

	HudModel->CardTitle = Title;
	HudModel->CardLines = Lines;
	HudModel->CardChoices = Choices;
	HudModel->bCardOpen = true;
}

void ALFPlayerController::PickCardChoice(int32 Index)
{
	if (!IsCardOpen() || !HudModel->CardChoices.IsValidIndex(Index))
	{
		return;
	}

	// Close first, then run the choice: it may open another card.
	TFunction<void(int32)> Chosen = MoveTemp(CardChoice);
	CardChoice = nullptr;
	if (bPauseCardUp && !LFPlayerControllerPrivate::IsScripted())
	{
		SetShowMouseCursor(false);
		SetInputMode(FInputModeGameOnly());
	}
	bPauseCardUp = false;
	HudModel->bPauseHelp = false;
	HudModel->bCardOpen = false;
	HudModel->CardTitle.Reset();
	HudModel->CardLines.Reset();
	HudModel->CardChoices.Reset();

	if (Chosen)
	{
		Chosen(Index);
	}
}

bool ALFPlayerController::IsCardOpen() const
{
	return HudModel.IsValid() && HudModel->bCardOpen;
}

void ALFPlayerController::OnChoiceKey(int32 Index)
{
	if (IsCardOpen()) PickCardChoice(Index);
	else if (!IsScreenTaken() && GetWorld())
	{
		if (auto* Mode = GetWorld()->GetAuthGameMode<ALFGameMode>()) Mode->Rehearse(Index);
	}
}

void ALFPlayerController::OnSpaceKey()
{
	if (IsSpeechOpen())
	{
		AdvanceSpeech();
		return;
	}
	if (IsScreenTaken())
	{
		return;
	}

	// Keep the one-button trackpad trigger in combat. In town Space and X both traverse.
	const UWorld* World = GetWorld();
	const ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
	ALFPlayerCharacter* Haldane = Cast<ALFPlayerCharacter>(GetPawn());
	if (GameMode && Haldane && GameMode->GetRecord().Phase == ELFPhase::Fight)
	{
		Haldane->PressFire();
	}
	else if (Haldane)
	{
		Haldane->Traverse();
	}
}

void ALFPlayerController::OnPauseKey()
{
	// Speech is only ever moved on, so what a talk gives (a job, a secret) cannot be lost by leaving it.
	if (IsSpeechOpen())
	{
		return;
	}
	// The key that opened the pause card also closes it: the first choice is Resume.
	if (IsCardOpen() && bPauseCardUp)
	{
		PickCardChoice(0);
		return;
	}
	if (IsCardOpen() || IsFading() || FPlatformTime::Seconds() < PauseQuietUntil)
	{
		return;
	}

	TArray<FString> Choices;
	Choices.Add(TEXT("Resume"));
	Choices.Add(TEXT("Quit"));

	TWeakObjectPtr<ALFPlayerController> WeakThis(this);
	ShowCard(TEXT("Paused"), TArray<FString>(), Choices, [WeakThis](int32 Choice)
	{
		if (Choice != 1)
		{
			return;
		}

		// The night so far goes into the play log before the game closes.
		if (const ALFPlayerController* Self = WeakThis.Get())
		{
			const UWorld* World = Self->GetWorld();
			if (const ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr)
			{
				if (ULFSessionSubsystem* Session = GameMode->GetSession())
				{
					Session->LogNightSummary(GameMode->GetRecord());
				}
			}
		}
		FPlatformMisc::RequestExit(false, TEXT("LowFerry.Quit"));
	});
	bPauseCardUp = true;
	HudModel->bPauseHelp = true;
	if (!LFPlayerControllerPrivate::IsScripted())
	{
		SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
		SetShowMouseCursor(true);
	}
}

void ALFPlayerController::ShowCombatSettings()
{
	const UGameInstance* Instance = GetGameInstance();
	const ULFSessionSubsystem* Session = Instance ? Instance->GetSubsystem<ULFSessionSubsystem>() : nullptr;
	if (!Session) return;
	const FLFCombatSettings& Options = Session->Combat;
	HudModel->bClassic = Options.bClassic;
	HudModel->bAssist = Options.bAssist;
	HudModel->bLongWarning = Options.bLongWarning;
	HudModel->bToggle = Options.bToggle;
	HudModel->bExtended = Options.bExtended;
}

void ALFPlayerController::OnCombatSetting(int32 FunctionKey)
{
	ALFGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ALFGameMode>() : nullptr;
	ULFSessionSubsystem* Session = Mode ? Mode->GetSession() : nullptr;
	if (!Session || (IsScreenTaken() && !bPauseCardUp)) return;
	FLFCombatSettings& Options = Session->Combat;
	const bool bOnDeck = Mode->GetRecord().Phase == ELFPhase::Fight || HudModel->bInFight;
	if (FunctionKey == 7) Options.bToggle = !Options.bToggle;
	else if (FunctionKey == 8) Options.bExtended = !Options.bExtended;
	else if (bOnDeck) return;
	else if (FunctionKey == 6)
	{
		FLFCombatSettings Next = Options.bClassic ? FLFCombatSettings() : FLFCombatSettings::Classic();
		Next.bExtended = Options.bExtended;
		Next.bToggle = Options.bToggle;
		Options = Next;
	}
	else if (Options.bClassic) return;
	else if (FunctionKey == 9) Options.bAssist = !Options.bAssist;
	else if (FunctionKey == 10) Options.bLongWarning = !Options.bLongWarning;
	else return;

	ShowCombatSettings();
	if (!bPauseCardUp && !bOnDeck)
	{
		Announce(FString::Printf(TEXT("%s   /   %s   /   %.0f s breath   /   %s   /   %.0f s warning"),
			Options.bClassic ? TEXT("Classic") : TEXT("Trial"),
			Options.bToggle ? TEXT("Toggle") : TEXT("Hold"), Options.Breath(),
			Options.bAssist ? TEXT("Assisted aim") : TEXT("Free aim"), Options.Rattled()), 3.0f);
	}
}

// --- Banner, hint, fades ----------------------------------------------------------

void ALFPlayerController::Announce(const FString& Text, float Seconds)
{
	const double Now = FPlatformTime::Seconds();
	HudModel->Banner = Text;
	HudModel->BannerShownAt = Now;
	HudModel->BannerUntil = Now + FMath::Max(Seconds, 0.0f);
}

bool ALFPlayerController::IsBannerUp() const
{
	return HudModel.IsValid() && !HudModel->Banner.IsEmpty() && FPlatformTime::Seconds() < HudModel->BannerUntil;
}

void ALFPlayerController::SetHint(const FString& Text)
{
	HudModel->Hint = Text;
}

void ALFPlayerController::FadeThrough(const FLinearColor& Color, float Seconds, TFunction<void()> AtDark)
{
	// A fade already on its way out keeps its own work: both run at dark, the older first.
	if ((FadePhase == 1 || FadePhase == 2) && FadeAction)
	{
		TFunction<void()> Earlier = MoveTemp(FadeAction);
		TFunction<void()> Later = MoveTemp(AtDark);
		FadeAction = [Earlier, Later]()
		{
			Earlier();
			if (Later)
			{
				Later();
			}
		};
	}
	else
	{
		FadeAction = MoveTemp(AtDark);
	}

	HudModel->FadeColor = Color;
	FadeSeconds = FMath::Max(Seconds, LFPlayerControllerPrivate::FadeMinSeconds);
	bFadeBack = true;

	if (FadePhase == 0 || FadePhase == 3)
	{
		// From clear, or turning round part-way through clearing: head for dark from wherever it is.
		FadePhase = 1;
	}
	else if (FadePhase == 4)
	{
		// Already covered: do the work on the next frame, then clear.
		FadePhase = 2;
	}
}

void ALFPlayerController::FadeOut(const FLinearColor& Color, float Seconds, TFunction<void()> Then)
{
	FadeThrough(Color, Seconds, MoveTemp(Then));
	bFadeBack = false;
}

void ALFPlayerController::FlashHurt()
{
	HurtAt = FPlatformTime::Seconds();
	HudModel->HurtAlpha = 1.0f;
}

// --- The call panel -----------------------------------------------------------------

void ALFPlayerController::OpenCallPanel()
{
	HudModel->bCallOpen = true;

	// A scripted run has nobody to type; with no widget there is nothing to type into.
	if (LFPlayerControllerPrivate::IsScripted() || !HudWidget.IsValid())
	{
		return;
	}

	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(HudWidget);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
	SetShowMouseCursor(true);
	FlushPressedKeys();

	// Now, and again in two ticks: the input mode's own focus change lands in between.
	HudWidget->FocusCall();
	CallFocusTicks = 2;
}

void ALFPlayerController::CloseCallPanel()
{
	HudModel->bCallOpen = false;
	CallFocusTicks = 0;
	PauseQuietUntil = FPlatformTime::Seconds() + LFPlayerControllerPrivate::PauseQuietSeconds;

	if (LFPlayerControllerPrivate::IsScripted())
	{
		return;
	}

	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

// --- The E key ------------------------------------------------------------------------

const FLFInteractPoint* ALFPlayerController::GetFocus() const
{
	namespace Local = LFPlayerControllerPrivate;

	if (IsScreenTaken())
	{
		return nullptr;
	}

	const UWorld* World = GetWorld();
	const ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr;
	const ALFPlayerCharacter* Player = Cast<ALFPlayerCharacter>(GetPawn());
	const ALFTown* Town = GameMode ? GameMode->GetTown() : nullptr;
	if (!GameMode || !Player || !Town || GameMode->GetRecord().Phase == ELFPhase::Fight)
	{
		return nullptr;
	}

	const FVector Chest = Player->GetChestLocation();
	const FVector Eye = Player->GetFeetLocation() + FVector(0.0, 0.0, LFDeck::PlayerEye);
	const FVector Forward = FRotator(0.0, GetControlRotation().Yaw, 0.0).Vector();
	// A phone just put down does not offer itself until it rings again.
	const bool bPhoneQuiet = GameMode->IsPhoneQuiet();

	const FLFInteractPoint* Best = nullptr;
	double BestCost = TNumericLimits<double>::Max();
	for (const FLFInteractPoint& Point : Town->GetInteractPoints())
	{
		if (!Point.bEnabled || (bPhoneQuiet && Point.Kind == ELFInteractKind::Phone))
		{
			continue;
		}

		const FVector To = Point.Location - Chest;
		if (FMath::Abs(To.Z) > Local::FocusMaxHeightGap)
		{
			continue;
		}

		const double Distance = To.Size();
		if (Distance > LFTuning::InteractRange || Distance > BestCost)
		{
			continue;
		}

		double Cost = Distance;
		const double FlatDistance = To.Size2D();
		if (FlatDistance > Local::FocusAlwaysWithin)
		{
			const FVector FlatTo(To.X / FlatDistance, To.Y / FlatDistance, 0.0);
			const double Facing = FVector::DotProduct(Forward, FlatTo);
			if (Facing < Local::FocusMinDot) continue;
			// A nearer bystander should not take the prompt from the person we face.
			// The lamp is on the near side of Hester's workbench. Look at it directly to inspect it.
			const bool bLamp = Point.Kind == ELFInteractKind::Readable && Point.Id == int32(ELFReadable::PikeLamp) && Town->GetPikeHouse().IsBuilt();
			const double SideDot = bLamp ? LFTuning::PikeLampFocusDot : LFTuning::FocusSideDot;
			Cost += LFTuning::FocusSideCost * (1. - FMath::SmoothStep(SideDot, 1., Facing));
			if (Cost > BestCost) continue;
		}

		// Nothing is offered through a wall. Some things sit inside their own shape (a person, a
		// door in its frame), so the sight line is judged against the one from the thing's stand
		// spot, where it is certainly meant to be used: only a line that stops well short of that
		// one is blocked.
		const FVector StandEye = Point.StandFeet + FVector(0.0, 0.0, LFDeck::PlayerEye);
		const double Allowed = Local::SightShortfall(*World, StandEye, Point.Location, Player) + Local::SightSlack;
		if (Local::SightShortfall(*World, Eye, Point.Location, Player) > Allowed)
		{
			continue;
		}

		Best = &Point;
		BestCost = Cost;
	}
	return Best;
}

void ALFPlayerController::PressInteract()
{
	if (IsSpeechOpen())
	{
		AdvanceSpeech();
		return;
	}
	if (IsCardOpen())
	{
		return;
	}

	// Looked up afresh: the player may have been moved since the last tick.
	Focus = GetFocus();
	if (!Focus)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (ALFGameMode* GameMode = World ? World->GetAuthGameMode<ALFGameMode>() : nullptr)
	{
		GameMode->Interact(*Focus);
	}
}

bool ALFPlayerController::IsScreenTaken() const
{
	return IsSpeechOpen() || IsCardOpen() || (HudModel.IsValid() && HudModel->bCallOpen) || IsFading();
}

void ALFPlayerController::UpdatePrompt()
{
	const auto* Player = Cast<ALFPlayerCharacter>(GetPawn());
	HudModel->bRehearsalView = Player && Player->IsInRehearsalShot();
	if (Player && Player->IsViewingRehearsal())
	{
		Focus = nullptr;
		if (const auto* Mode = GetWorld()->GetAuthGameMode<ALFGameMode>())
			HudModel->Prompt = LFStory::RehearsalPrompt(Mode->GetRecord(), Mode->AtRehearsalWindow());
		return;
	}
	if (Player && Player->IsViewingHero())
	{
		Focus = nullptr;
		HudModel->Prompt = LFStory::PortraitPrompt();
		return;
	}
	Focus = GetFocus();
	if (Focus)
	{
		HudModel->Prompt = FString::Printf(TEXT("E   %s"), *Focus->Label);
	}
	else
	{
		HudModel->Prompt.Reset();
	}
}

void ALFPlayerController::UpdateMoveLock()
{
	// A scripted run keeps its own lock on the real keys from BeginPlay. Leave it alone.
	if (LFPlayerControllerPrivate::IsScripted())
	{
		return;
	}

	// These are counters in the engine, so each change is told to it exactly once.
	const bool bWantLocked = IsScreenTaken();
	if (bWantLocked != bMoveLocked)
	{
		bMoveLocked = bWantLocked;
		SetIgnoreMoveInput(bWantLocked);
		SetIgnoreLookInput(bWantLocked);
	}
}
