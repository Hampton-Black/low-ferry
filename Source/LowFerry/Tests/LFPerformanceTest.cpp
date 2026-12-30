#include "Misc/AutomationTest.h"
#include "Rules/LFPerformance.h"
#include "Rules/LFTuning.h"
#include "World/LFPikeHouse.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFEyesTest, "LowFerry.Performance.Fixation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFEyesTest::RunTest(const FString& Parameters)
{
	for (int32 Rate : {12, 24, 30, 60, 120})
	{
		for (int32 Role = int32(ELFFamilyRole::Bray); Role <= int32(ELFFamilyRole::Haldane); ++Role)
		{
			FLFAttention A;
			int32 Closures = 0;
			float Last = 0;
			for (int32 Frame = 0; Frame < Rate*24; ++Frame)
			{
				A.Advance(1.f/Rate, ELFFamilyRole(Role), true, false);
				const auto Pair = A.Look({}, 86, -71);
				const auto& Eye = Pair.Right;
				if (Eye.Closed > .7f && Last <= .7f) ++Closures;
				Last = Eye.Closed;
				if (Eye.Closed < 0 || Eye.Closed > 1 || Pair.Left.Closed < 0 || Pair.Left.Closed > 1
					|| FMath::Abs(Eye.Closed - Pair.Left.Closed) > .18f || !FMath::IsFinite(Eye.Side)
					|| Eye.Side >= 0 || Eye.Down <= 0 || Eye.Side <= -.6f || Pair.Left.Side > Eye.Side)
				{
					AddError(TEXT("eyes split or ran outside the fitted gaze"));
					return false;
				}
			}
			TestTrue(TEXT("irregular resting blinks"), Closures >= 4 && Closures < 12);
		}
		FLFAttention Aim;
		for (int32 I = 0; I < Rate * 8; ++I)
		{
			Aim.Advance(1.f/Rate, ELFFamilyRole::Haldane, true, false);
			const FLFGaze Pair = Aim.Look({0,0,.16f,0,1});
			if (Pair.Right.Closed > .22f) { AddError(TEXT("an idle blink interrupted his aim")); return false; }
		}
		const float Age = Aim.Approach();
		Aim.Advance(0, ELFFamilyRole::Haldane, true, false);
		TestEqual(TEXT("paused clock"), Aim.Approach(), Age);
		TestEqual(TEXT("authored blink can close the lid"), Aim.Look({0,0,0,1,1}).Right.Closed, 1.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFWireActingTest, "LowFerry.Performance.Wick",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFWireActingTest::RunTest(const FString& Parameters)
{
	for (int32 Rate : {12, 24, 30, 60, 120})
	{
		FLFAttention A;
		A.Advance(.13f, ELFFamilyRole::Wick, true, false);
		TestEqual(TEXT("eyes have a lead"), FLFWireBeat::Sample(A, true).Turn, 0.f);
		A.Advance(.47f, ELFFamilyRole::Wick, true, false);
		TestEqual(TEXT("he tracks you"), FLFWireBeat::Sample(A, true).Turn, 1.f);
		TestEqual(TEXT("he studies the form"), FLFWireBeat::Sample(A, false).Study, 1.f);
		A.Advance(.2f, ELFFamilyRole::Wick, true, false);
		TestEqual(TEXT("blink at the form"), FLFWireBeat::Sample(A, false).Eyes.Blink, 1.f);
		int32 Dips = 0;
		float Last = 0, Lift = 0;
		for (int32 Frame = 0; Frame < Rate*12; ++Frame)
		{
			A.Advance(1.f/Rate, ELFFamilyRole::Wick, true, true);
			auto Beat = FLFWireBeat::Sample(A, true);
			const auto Gaze = A.Look(Beat.Eyes);
			if (A.Speaking() < 2.53f && FMath::Abs(Gaze.Right.Brow - Gaze.Left.Brow) > .01f)
				AddError(TEXT("Wick questioned you before he looked back up"));
			if (Gaze.Left.Brow < -LFTuning::BrowGather || Gaze.Right.Brow > LFTuning::BrowLift)
				AddError(TEXT("the expression exceeded the fit"));
			if (A.Speaking() >= 3 && A.Speaking() < 4)
				Lift = FMath::Max(Lift, Gaze.Right.Brow - Gaze.Left.Brow);
			if (Beat.Hand > .8f && Last <= .8f) ++Dips;
			Last = Beat.Hand;
			if (Beat.Hand > .85f && (Beat.Eyes.Down < .29f || Beat.Eyes.Side < .28f || Beat.Eyes.Still < .99f))
			{
				AddError(TEXT("the glance lost the hand"));
				return false;
			}
			if (FLFWireBeat::Sample(A, false).Hand > 0) { AddError(TEXT("spared Wick checked the gun")); return false; }
		}
		TestEqual(TEXT("one glance per conversation"), Dips, 1);
		TestTrue(TEXT("he questions the caller after looking back up"), Lift > .16f);
		A.Advance(1.f, ELFFamilyRole::Wick, false, false);
		TestEqual(TEXT("he holds while you leave"), FLFWireBeat::Sample(A, true).Turn, 1.f);
		A.Advance(1.f, ELFFamilyRole::Wick, false, false);
		TestEqual(TEXT("he lets you go"), FLFWireBeat::Sample(A, true).Turn, 0.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFWindowActingTest, "LowFerry.Performance.EmptyHand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFWindowActingTest::RunTest(const FString& Parameters)
{
	for (const bool bReturned : {false,true})
	{
		const auto First = FLFPikeMotion::Sample(0, .24f, true, bReturned);
		TestTrue(TEXT("eyes before hand or head"), First.Seek == 1 && First.Touch == 0 && First.Meet == 0);
	}
	const auto Brim = FLFPikeMotion::Sample(0, 1.14f, true, false);
	const auto Weight = FLFPikeMotion::Sample(0, 3.3f, true, false);
	const auto Refusal = FLFPikeMotion::Sample(0, 2.3f, true, true);
	const auto Wait = FLFPikeMotion::Sample(0, 3.85f, true, true);
	TestTrue(TEXT("sees the waiting hand before lifting"), Brim.Reach > 0 && Brim.CheckHand == 1 && Brim.Lift == 0);
	TestTrue(TEXT("she meets his eyes at the handover"), Weight.Pass == 1 && Weight.LookUp == 1 && Weight.Wait == 0);
	TestTrue(TEXT("sees the road before letting go"), Refusal.Touch == 1 && Refusal.Road == 1 && Refusal.Lift == 0);
	TestTrue(TEXT("empty palm waits through the release"), Wait.Touch == 0 && Wait.Reach == 1 && Wait.Wait == 1);
	for (int32 Frame = 0; Frame <= 480; ++Frame)
	{
		const float T = Frame/60.f;
		const auto Alone = FLFPikeMotion::Sample(T, T, false, false);
		if (Alone.Reach || Alone.Meet || Alone.Seek || Alone.LookUp || Alone.Wait || Alone.CheckHand || Alone.Road)
		{
			AddError(TEXT("the lamp cued a missing customer"));
			return false;
		}
	}
	return true;
}

#endif
