#include "Misc/AutomationTest.h"
#include "Rules/LFShowdownRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFShowdownTestPrivate
{
	constexpr float Frame = 1.0f / 60.0f;

	FLFScrapGun Spent()
	{
		FLFScrapGun Gun;
		while (Gun.Loaded > 0)
		{
			Gun.Pull();
			Gun.Tick(1.0f);
		}
		return Gun;
	}

	/** Real seconds until the rounds go in. */
	float Finish(FLFScrapGun& Gun)
	{
		float Seconds = 0.0f;
		while (Gun.IsReloading() && Seconds < 10.0f)
		{
			Gun.Tick(Frame);
			Seconds += Frame;
		}
		return Seconds;
	}

	FLFKaCandidate See(ELFKaShot Shot, int32 Id, double Angle, bool bOpen = true)
	{
		FLFKaCandidate Out;
		Out.Shot = Shot;
		Out.Id = Id;
		Out.Angle = Angle;
		Out.bOpen = bOpen;
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShowdownReloadTest, "LowFerry.Showdown.Reload", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFShowdownReloadTest::RunTest(const FString& Parameters)
{
	using namespace LFShowdownTestPrivate;
	namespace T = LFShowdownTuning;

	FLFScrapGun Full;
	TestTrue(TEXT("a full gun is not reloaded"), Full.PressReload() == ELFReloadPress::Refused);

	FLFScrapGun Plain = Spent();
	TestTrue(TEXT("an empty gun says so"), Plain.Pull() == ELFTrigger::Empty);
	TestTrue(TEXT("R starts it"), Plain.PressReload() == ELFReloadPress::Started);
	TestTrue(TEXT("no firing meanwhile"), Plain.Pull() == ELFTrigger::Reloading);
	const float Ordinary = Finish(Plain);
	TestEqual(TEXT("ordinary reload"), Ordinary, T::ReloadSeconds, 2.0f * Frame);
	TestEqual(TEXT("six in"), Plain.Loaded, T::ScrapChambers);
	TestEqual(TEXT("six from the reserve"), Plain.Reserve, T::ScrapReserve - T::ScrapChambers);

	FLFScrapGun Trick = Spent();
	Trick.PressReload();
	Trick.Tick((T::ReloadWindowOpens + T::ReloadWindowCloses) * 0.5f);
	TestTrue(TEXT("inside the window"), Trick.PressReload() == ELFReloadPress::Quick);
	TestTrue(TEXT("almost at once"), Finish(Trick) <= T::ReloadQuickSeconds + 2.0f * Frame);
	TestEqual(TEXT("still six"), Trick.Loaded, T::ScrapChambers);

	for (const float When : { T::ReloadWindowOpens * 0.5f, T::ReloadWindowCloses + 0.1f })
	{
		FLFScrapGun Missed = Spent();
		Missed.PressReload();
		Missed.Tick(When);
		TestTrue(TEXT("outside the window"), Missed.PressReload() == ELFReloadPress::Missed);
		TestTrue(TEXT("one try only"), Missed.PressReload() == ELFReloadPress::Ignored);
		TestEqual(TEXT("a miss costs nothing"), When + Finish(Missed), T::ReloadSeconds, 2.0f * Frame);
	}

	FLFScrapGun Last = Spent();
	Last.Reserve = 2;
	Last.PressReload();
	Finish(Last);
	TestEqual(TEXT("only what is left"), Last.Loaded, 2);
	TestEqual(TEXT("reserve gone"), Last.Reserve, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShowdownKaLockTest, "LowFerry.Showdown.KaLock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFShowdownKaLockTest::RunTest(const FString& Parameters)
{
	using namespace LFShowdownTestPrivate;
	namespace T = LFShowdownTuning;
	const FLFKaCandidate Nothing;

	FLFKaGun Gun;
	TestFalse(TEXT("nothing locked, nothing spent"), Gun.Fire(Nothing));
	TestFalse(TEXT("a closed lock spends nothing"), Gun.Fire(See(ELFKaShot::Trick, 0, 0.0, false)));
	TestEqual(TEXT("all five left"), Gun.Rounds, T::KaRounds);
	for (int32 I = 0; I < T::KaRounds; ++I) TestTrue(TEXT("a lock fires"), Gun.Fire(See(ELFKaShot::Lethal, 0, 0.0)));
	TestFalse(TEXT("the sixth chamber is empty"), Gun.Fire(See(ELFKaShot::Lethal, 0, 0.0)));

	const FLFKaCandidate All[] = { See(ELFKaShot::Lethal, 1, 0.1), See(ELFKaShot::Disarm, 1, 0.1), See(ELFKaShot::Trick, 2, 0.1) };
	TestTrue(TEXT("a prepared shot comes first"), LFKa::Choose(All, Nothing).Shot == ELFKaShot::Trick);
	TestTrue(TEXT("then the gun hand"), LFKa::Choose(MakeArrayView(All, 2), Nothing).Shot == ELFKaShot::Disarm);

	// A man squarely under the aim is what gets shot.
	FLFKaCandidate On[] = { See(ELFKaShot::Lethal, 1, 0.0), See(ELFKaShot::Disarm, 1, T::DisarmOnHimCone + 0.2), See(ELFKaShot::Trick, 2, 0.1) };
	On[0].bOnHim = true;
	TestTrue(TEXT("a man under the aim beats a glint"), LFKa::Choose(On, On[2]).Shot == ELFKaShot::Lethal);
	On[1].Angle = 0.1;
	TestTrue(TEXT("aiming right at his gun still spares him"), LFKa::Choose(On, Nothing).Shot == ELFKaShot::Disarm);

	const FLFKaCandidate Wide[] = { See(ELFKaShot::Trick, 2, T::TrickCone + 0.1) };
	TestTrue(TEXT("outside the cone"), LFKa::Choose(Wide, Nothing).Shot == ELFKaShot::None);
	const FLFKaCandidate Shut[] = { See(ELFKaShot::Trick, 2, 0.0, false), See(ELFKaShot::Lethal, 1, 0.5) };
	TestTrue(TEXT("an unknown clue never locks"), LFKa::Choose(Shut, Nothing).Shot == ELFKaShot::Lethal);

	const FLFKaCandidate Pair[] = { See(ELFKaShot::Trick, 1, 1.0), See(ELFKaShot::Trick, 2, 0.9) };
	TestEqual(TEXT("a held lock does not flicker"), LFKa::Choose(Pair, Pair[0]).Id, 1);
	TestEqual(TEXT("the nearer one otherwise"), LFKa::Choose(Pair, Nothing).Id, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShowdownRouteTest, "LowFerry.Showdown.Route", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFShowdownRouteTest::RunTest(const FString& Parameters)
{
	using namespace LFShowdownTestPrivate;
	const TArray<FVector> Points = { FVector(0, 0, 0), FVector(1000, 0, 0), FVector(1000, 50, 0), FVector(0, 900, 0) };
	FLFKaRoute Hitch(Points, 1.0f);
	TArray<int32> Passed;
	Hitch.Advance(5.0f, [&Passed](int32 I) { Passed.Add(I); });
	TestTrue(TEXT("one long frame still meets every point in order"), Passed == TArray<int32>({ 1, 2, 3 }));
	TestTrue(TEXT("and ends where it was meant to"), Hitch.HasArrived() && Hitch.Position().Equals(Points[3]));

	FLFKaRoute Smooth(Points, 1.0f);
	float Seconds = 0.0f;
	float ShortHop = 0.0f;
	Passed.Reset();
	while (!Smooth.HasArrived() && Seconds < 3.0f)
	{
		Smooth.Advance(Frame, [&Passed](int32 I) { Passed.Add(I); });
		Seconds += Frame;
		if (Passed.Num() == 1) ShortHop += Frame;
	}
	TestEqual(TEXT("takes the time it was given"), Seconds, 1.0f, 2.0f * Frame);
	TestTrue(TEXT("a short hop can be seen"), ShortHop > 0.1f);
	TestEqual(TEXT("three points"), Passed.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFShowdownBreathTest, "LowFerry.Showdown.BreathAndNerve", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FLFShowdownBreathTest::RunTest(const FString& Parameters)
{
	using namespace LFShowdownTestPrivate;
	namespace T = LFShowdownTuning;

	FLFFocusBreath Breath;
	TestTrue(TEXT("the key goes in"), Breath.Tick(Frame, true, false));
	const float Before = Breath.Left;
	Breath.Tick(1.0f, true, true);
	TestEqual(TEXT("a round in the air costs no breath"), Breath.Left, Before);
	TestTrue(TEXT("nor does letting go cut it short"), Breath.Tick(Frame, false, true));
	TestFalse(TEXT("letting go ends it"), Breath.Tick(Frame, false, false));
	Breath.Tick(Frame, true, false);
	TestFalse(TEXT("it runs out"), Breath.Tick(T::FocusSeconds, true, false));
	TestFalse(TEXT("and stays out while the key is down"), Breath.Tick(3.0f, true, false));
	Breath.Tick(Frame, false, false);
	TestTrue(TEXT("a fresh press works"), Breath.Tick(Frame, true, false));

	FLFNerve Man;
	TestFalse(TEXT("a steady man does not listen"), Man.SpeakTrue(true));
	TestFalse(TEXT("one near miss is not enough"), Man.Shake(T::ShakeNearMiss));
	Man.Shake(T::ShakeNearMiss);
	TestTrue(TEXT("three are"), Man.Shake(T::ShakeNearMiss));
	TestFalse(TEXT("not without his secret"), Man.SpeakTrue(false));
	TestTrue(TEXT("he steadies in time"), Man.Tick(T::RattledSeconds + 0.1f) && Man.State == ELFNerve::Steady);
	Man.Rattle(T::VertigoSeconds);
	TestTrue(TEXT("the truth ends it"), Man.SpeakTrue(true) && Man.State == ELFNerve::Surrendered);
	TestFalse(TEXT("for good"), Man.Rattle(1.0f));
	return true;
}

#endif
