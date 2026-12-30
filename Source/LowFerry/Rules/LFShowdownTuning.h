#pragma once

#include "CoreMinimal.h"

/**
 * Every number of the showdown prototype (-LFShowdown): the scrap gun, its reload, Ka-Focus,
 * the men and the camera. Kept apart from LFTuning.h so the old fight and this one can change
 * without touching each other. "Real" seconds ignore the slowed world; "world" seconds do not.
 */
namespace LFShowdownTuning
{
	// --- The scrap gun ---------------------------------------------------------
	inline constexpr int32 ScrapChambers = 6;
	inline constexpr int32 ScrapReserve = 48;
	/** Real seconds between shots. */
	inline constexpr float ScrapInterval = 0.17f;
	/** Half-angle of the shot's scatter, in degrees. Bloom is added by each shot and fades. */
	inline constexpr float ScrapSpreadAimed = 0.25f;
	inline constexpr float ScrapSpreadHip = 1.3f;
	inline constexpr float ScrapBloomPerShot = 0.55f;
	inline constexpr float ScrapBloomMax = 2.4f;
	inline constexpr float ScrapBloomFade = 4.5f;
	inline constexpr float ScrapKickDegrees = 0.45f;
	/** Real seconds the gun stays up after a shot from the hip. */
	inline constexpr float GunUpSeconds = 1.1f;

	// --- The reload ---------------------------------------------------------------
	/** Real seconds of a reload with no trick, or a missed one. */
	inline constexpr float ReloadSeconds = 2.1f;
	/** The second press must land between these, in real seconds after the first. */
	inline constexpr float ReloadWindowOpens = 0.70f;
	inline constexpr float ReloadWindowCloses = 0.98f;
	/** What is left of the reload once the trick lands. */
	inline constexpr float ReloadQuickSeconds = 0.14f;

	// --- Ka-Focus ---------------------------------------------------------------------
	inline constexpr int32 KaRounds = 5;
	inline constexpr float FocusDilation = 0.12f;
	/** Haldane's own clock on top of that: 0.12 x 3.5 = 0.42 of full speed. */
	inline constexpr float FocusPlayerDilation = 3.5f;
	/** Real seconds the look takes to come in and go. */
	inline constexpr float FocusBlend = 0.18f;
	/** Real seconds one full breath of focus lasts, and how fast it comes back per real second. */
	inline constexpr float FocusSeconds = 7.0f;
	inline constexpr float FocusRecovery = 1.4f;
	inline constexpr float FocusLeastToEnter = 0.6f;
	/** 0 is grey, 1 is the ordinary colours. */
	inline constexpr float FocusSaturation = 0.32f;
	inline constexpr float FocusVignette = 0.58f;
	inline constexpr float FocusFringe = 0.65f;

	/** Lock-on cones, in degrees either side of the aim. */
	inline constexpr double TrickCone = 3.5;
	inline constexpr double DisarmCone = 2.0;
	inline constexpr double LethalCone = 4.0;
	/** With the aim on a man's body, his gun is only meant this close to it. */
	inline constexpr double DisarmOnHimCone = 0.7;
	/** What a shot at the edge of its cone loses against one dead centre. */
	inline constexpr double LockAnglePenalty = 1.5;
	/** A lock already held is kept against one that is only a little better. */
	inline constexpr double LockHold = 0.25;

	// --- The Ka round in flight (real seconds) ----------------------------------------
	inline constexpr float TrickFlight = 0.95f;
	inline constexpr float DisarmFlight = 0.20f;
	inline constexpr float LethalFlight = 0.14f;
	/** A short hop is given the time of one at least this long, so a bounce can be seen. */
	inline constexpr double ShortestHop = 520.0;
	/** The camera stays on the result this long. */
	inline constexpr float BulletCamHold = 0.45f;
	inline constexpr float BulletCamBlend = 0.12f;
	inline constexpr float BulletCamDilation = 0.06f;
	/** The camera does not turn to follow a hop shorter than this, in cm. */
	inline constexpr double BulletCamTurnLeast = 200.0;
	/** Everything goes quiet for this long after an erasure. */
	inline constexpr float ErasureSilence = 0.4f;

	// --- Nerve (world seconds) ---------------------------------------------------------------
	inline constexpr float NerveMax = 1.0f;
	/** Nerve comes back this fast per second while he is steady. */
	inline constexpr float NerveRecovery = 0.10f;
	inline constexpr float RattledSeconds = 7.0f;
	inline constexpr float VertigoSeconds = 4.0f;
	inline constexpr double VertigoReach = 1500.0;
	inline constexpr float ShakeNearMiss = 0.34f;
	inline constexpr float ShakeMetalStrike = 0.5f;
	inline constexpr float ShakeAllyLost = 0.4f;
	inline constexpr float ShakeTrickShot = 0.6f;
	inline constexpr double NearMissReach = 95.0;
	inline constexpr double MetalStrikeReach = 450.0;
	inline constexpr double SpeakCone = 8.0;
	inline constexpr float SpeakDilation = 0.25f;
	/** Real seconds. */
	inline constexpr float SpeakSeconds = 1.5f;

	// --- The men (world seconds) ----------------------------------------------------------------
	inline constexpr int32 ManHealth = 3;
	inline constexpr double HeadHeight = 32.0;
	inline constexpr float HideLeast = 0.7f;
	inline constexpr float HideMost = 1.9f;
	/** He stands in the open this long before the first shot, and this long between shots. */
	inline constexpr float AimSeconds = 0.75f;
	inline constexpr float ShotGap = 0.45f;
	inline constexpr int32 MostShots = 3;
	inline constexpr int32 MostMenOut = 2;
	inline constexpr float AdvanceChance = 0.28f;
	/** Half-angle of his scatter in degrees, and what is added when the player runs or sidesteps. */
	inline constexpr float ManSpread = 2.1f;
	inline constexpr float ManSpreadMoving = 2.0f;
	inline constexpr float ManSpreadSidestep = 4.0f;
	inline constexpr double PlayerRadius = 32.0;

	// --- The player (real seconds) -------------------------------------------------------------
	inline constexpr int32 PlayerHits = 5;
	inline constexpr float HealAfter = 5.0f;
	inline constexpr float HealEvery = 3.0f;
	inline constexpr float SidestepSeconds = 0.24f;
	inline constexpr float SidestepSpeed = 780.0f;
	inline constexpr float SidestepRest = 0.45f;

	// --- Camera ------------------------------------------------------------------------------------
	inline constexpr float CameraBlend = 0.18f;
	inline constexpr float AimFov = 65.0f;
	inline constexpr float FocusFov = 52.0f;
	inline constexpr float StandoffFov = 75.0f;
	inline constexpr float SpeakFov = 46.0f;
	/** Boom length, how far right, how far up. */
	inline const FVector AimBoom(210.0, 78.0, 66.0);
	inline const FVector FocusBoom(150.0, 58.0, 62.0);
	/** From the middle of Haldane's body: back, right, up. */
	inline const FVector StandoffEye(-78.0, 60.0, -25.0);
	/** Each black bar, as a part of the screen's height. */
	inline constexpr float StandoffBar = 0.16f;
	inline constexpr float BulletCamBar = 0.105f;
	inline constexpr float DrawHitstop = 0.3f;
}
