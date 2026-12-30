#pragma once

#include "CoreMinimal.h"

/**
 * Every number the design doc calls a starting guess, in one place.
 * Change them here and nowhere else.
 */
namespace LFTuning
{
	// Street lighting and the distance at which interiors leave the view.
	inline constexpr float StreetInteriorRange = 4800.f;
	inline constexpr float LaundryRange = 1900.f;
	inline constexpr float TicketLamp = 920.f;
	inline constexpr float PorchLamp = 1080.f;
	inline constexpr float StreetLanternReach = 335.f;
	inline constexpr float ShopLight = 1900.f;
	inline constexpr float ShopReach = 438.f;
	inline constexpr float SupperLamp = 1590.f;
	inline constexpr float SupperReach = 346.f;
	inline constexpr float WasherLabelSize = 8.45f;
	inline constexpr float BoothKey = 1470.f;

	// --- Going still -------------------------------------------------------

	/** How fast the world runs while the player is still (1 = normal). */
	inline constexpr float StillTimeScale = 0.05f;
	/** One held breath, in real seconds. */
	inline constexpr float BreathSeconds = 6.0f;
	/** Real seconds before the player can go still again. */
	inline constexpr float BreathRecoverySeconds = 2.5f;
	/** Moving faster than this (cm/s) ends the stillness. */
	inline constexpr float StillMaxSpeed = 20.0f;

	// The playable trial. Keep the original numbers above for Classic comparisons.
	inline constexpr float TrialTimeScale = 0.02f;
	inline constexpr float TrialBreath = 10.0f;
	inline constexpr float ExtendedBreath = 12.0f;
	inline constexpr float FireRecovery = 1.5f;
	inline constexpr float CancelRecovery = 0.3f;
	inline constexpr float TrialAimDegrees = 12.0f;
	inline constexpr float LongWarning = 15.0f;
	inline constexpr int32 CallsPerWarning = 3;
	inline constexpr float FirstDrawSeconds = 2.5f;
	inline constexpr float OpeningStagger = 1.0f;
	inline constexpr double ReselectDegrees = 0.65;

	// --- The shot ----------------------------------------------------------

	inline constexpr int32 MaxBounces = 2;
	/** How far a round flies along one straight stretch, in cm. */
	inline constexpr double MaxSegmentLength = 8000.0;
	/** A call or a bend goes to the man within this many degrees of the aim. */
	inline constexpr float AimConeDegrees = 7.0f;
	/** How fast the round is seen to fly once you let go, in cm/s. */
	inline constexpr float BulletSpeed = 9000.0f;

	// While looking at metal, let the hand occupy more of the surface than a lethal shot.
	inline constexpr double AssistHandDegrees = 3.6;
	inline constexpr double AssistWarningDegrees = 1.8;
	inline constexpr double AssistBodyDegrees = 0.85;
	/** Maximum correction when the reticle has just missed the edge of the metal. */
	inline constexpr double AssistEdgeDegrees = 0.95;
	/** Keep a verified line steady through small hand movements. */
	inline constexpr double AssistHoldDegrees = 0.32;
	/** Prefer a bell disarm that also breaks the lit lamp when two draws overlap. */
	inline constexpr double BellLampHandCost = 0.52;

	// --- The men -----------------------------------------------------------

	/** Game seconds a man stays rattled. */
	inline constexpr float RattledSeconds = 9.0f;
	inline constexpr float HideMinSeconds = 2.5f;
	inline constexpr float HideMaxSeconds = 4.5f;
	/** Game seconds a man shows what he is about to do before he does it. */
	inline constexpr float TelegraphSeconds = 1.2f;
	/** Chance a man's shot hits a player standing in the open. */
	inline constexpr float HitChance = 0.5f;
	/** Multiplier on HitChance once the lamp is out. */
	inline constexpr float DarkHitScale = 0.5f;
	/** Game seconds a man is leaned out of cover when he shoots. He fires at LeanFireAt. */
	inline constexpr float LeanSeconds = 0.8f;
	inline constexpr float LeanFireAt = 0.4f;
	/** How fast a man runs between covers, in cm/s. */
	inline constexpr float ManRunSpeed = 420.0f;
	/** After this many shots from one cover, a man runs to the next one. */
	inline constexpr int32 ShotsPerCover = 2;
	/** Covers in each man's lane. From the last one he has the angle on the player. */
	inline constexpr int32 CoversPerLane = 3;

	// --- The player --------------------------------------------------------

	/** Hits the player survives. One more restarts the fight. */
	inline constexpr int32 HitsSurvived = 2;
	/** Real seconds of "empty and stuck" before the fight restarts. */
	inline constexpr float StuckRestartSeconds = 2.0f;

	// --- The town ----------------------------------------------------------

	/** What the population sign reads before anyone is forgotten. */
	inline constexpr int32 StartingPopulation = 9;
	/** How close you must be to talk to someone or read something, in cm. */
	inline constexpr float InteractRange = 280.0f;
	/** Effective extra distance in cm at the edge of a group. Turning in place can pick either speaker. */
	inline constexpr double FocusSideCost = 90.;
	inline constexpr double FocusSideDot = .84;

	// --- The call ----------------------------------------------------------

	/** The Operator offers the trade no later than the player's Nth line. */
	inline constexpr int32 OfferByPlayerLine = 4;
	/** Longest line the Operator may say, in characters. Enforced in code. */
	inline constexpr int32 OperatorLineMaxChars = 200;
	/** After this many missed or rejected answers, the rest of the call is written. */
	inline constexpr int32 OperatorMaxMisses = 2;
	/** Real seconds before a put-down phone rings again. */
	inline constexpr float PhoneRingAgainSeconds = 3.0f;
	/** Real seconds to wait for the AI before a written line is used. */
	inline constexpr float OperatorDeadlineSeconds = 7.0f;
	/** Longest line the player may type. */
	inline constexpr int32 PlayerLineMaxChars = 200;

	// Ferry dressing. None of these change time in the shot solver or the men's clocks.
	inline constexpr float FerryGlassSeconds = 1.08f;
	inline constexpr float FerryBellSeconds = 2.65f;
	inline constexpr float FerryDrumSeconds = 1.35f;
	inline constexpr float FerryBreathBlend = 0.24f;
	inline constexpr int32 FerryShards = 15;

	// Deck and gangway mix. The drop is the fall to the boards after a man lets go.
	inline constexpr float FerryWindLevel = 0.45f;
	inline constexpr float FerryWindReach = 1660.0f;
	inline constexpr float FerryPulseLevel = 0.39f;
	inline constexpr float FerryStepLevel = 0.34f;
	inline constexpr float FerryDropSeconds = 0.36f;
	inline constexpr float FerrySkipSeconds = .16f;
	inline constexpr float FerryRiseSeconds = .68f;
	inline constexpr double SaloonDepth = 1000.0;
	inline constexpr float BarPendantIntensity = 2550.0f;
	inline constexpr float BarPendantSourceRadius = 16.0f;
	inline constexpr float BarPendantInnerAngle = 32.0f;
	inline constexpr float BarPendantOuterAngle = 72.0f;
	inline constexpr float BarPendantShadowScale = 0.5f;
	inline constexpr double FaceDetailReach = 1050.0;
	inline constexpr float FaceDetailSeconds = 4.0f;
	// Close-up acting. The small eye surfaces reuse the streamed face.
	inline constexpr double GazeReach = 418.0;
	inline constexpr double HeroGazeFromBehind = -.48; // cosine, fade out of use behind the ear
	inline constexpr double GazeRelease = 475.0;
	inline constexpr double WickNotice = 382.0;
	inline constexpr float WickHoldSeconds = 1.28f;
	inline constexpr float LidShutSeconds = .072f;
	inline constexpr float LidHoldSeconds = .040f;
	inline constexpr float LidOpenSeconds = .132f;
	inline constexpr float GazeResponseSeconds = .039f;
	inline constexpr float BrowLift = .21f; // cm at full concentration
	inline constexpr float BrowGather = .105f;
	inline constexpr float EyeTravelAcross = .56f;
	inline constexpr float EyeTravelUp = .18f;
	inline constexpr float EyeTravelDown = .40f;
	inline constexpr double LidTravel = 1.32; // cm, matching the Blender eyelid weights
	inline constexpr double PortraitReach = 275.0;
	inline constexpr double PortraitRearMargin = 20.0;
	inline constexpr double CounterPoseReach = 1250.0;
	inline constexpr float DistantPoseInterval = .12f;

	// Framing for the two optional performance rehearsals. The ordinary game
	// keeps its wider lenses, so a speaker's hands stay in the picture.
	inline constexpr float RehearsalWindowFov = 45.f;
	inline constexpr float RehearsalOfficeFov = 48.f;
	inline constexpr float RehearsalClerkFov = 25.f;
	inline constexpr float RehearsalHesterFov = 27.f;
	inline constexpr float RehearsalOdellFov = 29.f;
	inline constexpr float RehearsalWickFov = 15.5f;
	inline constexpr float RehearsalPortraitRise = 12.f;
	inline constexpr float RehearsalHatRoom = 4.85f;

	// Optional first-night view at the landing. Angles in degrees, distances in centimetres.
	inline constexpr double HeroPortraitReach = 110.;
	inline constexpr double HeroPortraitForward = 8.;
	inline constexpr double HeroPortraitHeight = 164.5;
	inline constexpr double HeroPortraitDrop = 5.;
	inline constexpr double HeroPortraitYaw = 79.;
	// Ignore the mouse recentering events when the game first captures the pointer.
	inline constexpr int32 HeroPortraitSettleFrames = 4;
	inline constexpr double HeroPortraitTurn = 2.65;
	inline constexpr double HeroPortraitZoom = .75;
	inline constexpr float HeroPortraitWide = 52.f;
	inline constexpr float HeroPortraitStart = 42.f;
	inline constexpr float HeroPortraitTight = 30.f;

	// Ines works a short phrase, waits, then straightens the paper. Real seconds.
	inline constexpr float TelegraphPeriod = 8.6f;
	inline constexpr float TelegraphThrow = 7.3f;
	inline constexpr float TelegraphContact = .69f;
	inline constexpr float TelegraphGain = .32f;
	inline constexpr double TelegraphReach = 590.0;
	inline constexpr float OfficePendantIntensity = 2400.f;
	inline constexpr float OfficePendantRange = 475.f;
	inline constexpr float OfficeThresholdIntensity = 5000.f;
	inline constexpr float OfficeThresholdRange = 795.f;
	inline constexpr float OfficeWhiteIntensity = 3850.f;
	inline constexpr float OfficeWhiteRange = 481.f;
	inline constexpr float OfficeFillIntensity = 720.f;
	inline constexpr float OfficeBoardIntensity = 620.f;
	inline constexpr float SupplyIntensity = 370.f;
	inline constexpr float OfficeCameraLength = 128.f;
	inline constexpr float OfficeCameraShoulder = 54.f;
	inline constexpr double OfficeCameraHide = 108.;
	inline constexpr double OfficeCameraClear = 133.;

	// One turn lifts the pail through the circumference of the winding barrel.
	inline constexpr double WellBarrelRadius = 12.;
	inline constexpr double WellCrankRadius = 17.;
	inline constexpr double WellLiftTravel = 2. * UE_DOUBLE_PI * WellBarrelRadius;
	inline constexpr float WellDrawSeconds = 9.8f;
	inline constexpr float WellPourStart = 3.35f;
	inline constexpr float WellTiltDegrees = 67.f;
	inline constexpr float WellRippleSpeed = 237.f;
	inline constexpr float WellSecondLook = 1.7f;
	inline constexpr float WellDropSeconds = 6.3f;
	inline constexpr float WellHearing = 1000.f;
	inline constexpr float WellCreakGain = .39f;
	inline constexpr float WellPourGain = .49f;
	inline constexpr float WellDropGain = .37f;
	inline constexpr float WellLampIntensity = 2440.f;
	inline constexpr float WellLampRange = 442.f;
	inline constexpr float WellBounceIntensity = 1020.f;
	inline constexpr float WellBounceRange = 465.f;

	// The Pike house. The beat after the photograph is optional and never holds input.
	inline constexpr double PikeLampFocusDot = .957;
	inline constexpr float PikeAsideDelay = 1.6f;
	inline constexpr float PikeAsideDuration = 4.3f;
	inline constexpr double PikeLingerReach = 69.;
	inline constexpr double PikeApproach = 628.;
	inline constexpr float PikeSewCycle = 8.4f;
	inline constexpr float PikeVisitDuration = 6.2f;
	inline constexpr float PikeFlameIntensity = 323.f;
	inline constexpr float PikeFlameRadius = 302.f;
	inline constexpr float PikeWindowIntensity = 1480.f;
	inline constexpr float PikeWindowRadius = 472.f;
	inline constexpr float PikeInteriorIntensity = 1320.f;
	inline constexpr float PikeInteriorRadius = 484.f;
	inline constexpr float PikeHearing = 895.f;
	inline constexpr float PikeWickGain = .245f;
	inline constexpr float PikeBrimGain = .25f;
	inline constexpr float PikeCapGain = .265f;
	inline constexpr float PikeSeatGain = .285f;

	// Briefly open the lens before the bell shot. Once the player aims it stays put.
	inline constexpr float BellLeadSeconds = 1.1f;
	inline constexpr float BellEaseSeconds = .82f;
	inline constexpr float BellExtraFov = 12.f;
	inline constexpr double BellSightDot = .77;

	// Shot presentation. The simulated result remains fixed on the firing tick.
	inline constexpr float StraightTravelSeconds = 0.14f;
	inline constexpr float TrickTravelSeconds = 0.34f;
	inline constexpr float BellRingExtraSeconds = .11f;
	inline constexpr float ShotAfterglowSeconds = 0.19f;
	inline constexpr float RecoilSeconds = 0.25f;
	// Wick raises the unfired gun, holds the sight line, then eases out of it.
	// Both motions fit inside the existing lean on his own clock.
	inline constexpr float WickRaiseSeconds = .27f;
	inline constexpr float WickLowerSeconds = .19f;
	inline constexpr float LowerToSpeakSeconds = 0.80f;
	inline constexpr float TakeBlendSeconds = 0.12f;
	inline constexpr float CapturedLowerSeconds = 0.43f;
	inline constexpr float DrawSeconds = 0.50f;
	inline constexpr float HolsterSeconds = 1.20f;
	inline constexpr float RaiseSeconds = 0.30f;
	inline constexpr float RecockSeconds = 0.50f;
	inline constexpr float EmptySeconds = 1.0f;
	inline constexpr float AimLoopSeconds = 6.0f;
	// Kinematics in cm and seconds. Sprint is a temporary override of the selected gait.
	inline constexpr float PlayerSpeed = 570.0f;
	inline constexpr float WalkSpeed = 165.0f;
	inline constexpr float JogSpeed = 355.0f;
	inline constexpr float CrouchSpeed = 135.0f;
	inline constexpr float SprintBlendStart = 392.0f;
	inline constexpr float CrouchHalfHeight = 64.0f;
	inline constexpr float CrouchSeconds = 0.38f;
	inline constexpr float RiseSeconds = 0.28f;
	inline constexpr float PeekSeconds = 0.22f;
	inline constexpr float PeekHoldSeconds = 0.45f;
	inline constexpr float CoverDistance = 94.0f;
	inline constexpr float CoverViewDot = 0.55f;
	inline constexpr float StandEyeDrop = 51.0f;
	inline constexpr float AimCantDegrees = 8.0f;
	inline constexpr float JumpImpulse = 355.0f; // 64 cm at 1 g. The perimeter rails stay out of reach.
	inline constexpr float JumpControl = 0.35f;
	inline constexpr float VaultReach = 105.0f;
	inline constexpr float VaultDot = 0.80f;
	inline constexpr float VaultLanding = 103.0f;
	inline constexpr float VaultSeconds = 0.89f;
	inline constexpr float RunningVaultSeconds = 0.72f;
	inline constexpr float LandingSeconds = 0.42f;
	inline constexpr float PivotSeconds = 0.64f;
	inline constexpr float PivotDegrees = 38.0f;
	inline constexpr float JogStartSpeed = 190.0f;
	inline constexpr float JogFullSpeed = 350.0f;
}
