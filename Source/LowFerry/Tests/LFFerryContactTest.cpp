#include "Fight/LFFightDirector.h"
#include "Misc/AutomationTest.h"
#include "Rules/LFDeckLayout.h"
#include "Rules/LFTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFerryContactTest, "LowFerry.Ferry.ContactOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFFerryContactTest::RunTest(const FString& Parameters)
{
	// This path clips the glass, banks and passes closer to its centre on the way back.
	// The break belongs to the outbound leg and the wood impact to the very end.
	const FVector Lamp = LFDeck::PropCentre(ELFProp::Lamp);
	FLFFightEvent Shot;
	Shot.Type = ELFFightEventType::Fired;
	Shot.Plan.Points = {Lamp + FVector(-100, 8, 0), Lamp + FVector(100, 8, 0), Lamp + FVector(-100, -8, 0)};
	Shot.Shot.Touched = {ELFProp::Lamp, ELFProp::Bell, ELFProp::Lamp, ELFProp::Cover};
	Shot.Shot.bPutOutLamp = true;

	FLFFightTracer Line;
	Line.Travel = LFTuning::TrickTravelSeconds;
	Line.Points = Shot.Plan.Points;
	Line.Points[0].X -= 20.0;
	Line.MarkContacts(Shot);
	TestTrue(TEXT("the muzzle offset follows the first crossing"), FMath::IsNearlyEqual(Line.LampDistance, 110.0));
	if (!TestEqual(TEXT("only one glass strike"), Line.Contacts.Num(), 3)) return false;
	TestTrue(TEXT("first the glass"), Line.Contacts[0].Prop == ELFProp::Lamp);
	TestTrue(TEXT("then the bell"), Line.Contacts[1].Prop == ELFProp::Bell);
	TestTrue(TEXT("the solid stop comes last"), Line.Contacts[2].Prop == ELFProp::Cover);
	TestTrue(TEXT("halfway to the bell"), FMath::IsNearlyEqual(Line.Contacts[0].Seconds * 2, Line.Contacts[1].Seconds));
	TestTrue(TEXT("wood is at the endpoint"), FMath::IsNearlyEqual(Line.Contacts[2].Seconds, Line.Travel));
	TestTrue(TEXT("the caption waits for the glass"), Line.Awaiting(ELFProp::Lamp));
	++Line.NextContact;
	TestTrue(TEXT("the caption can precede a later bounce"), !Line.Awaiting(ELFProp::Lamp) && Line.Awaiting(ELFProp::Bell));

	// A zero-travel Classic shot still needs the ordinary contacts in the right order.
	FLFFightTracer Classic;
	Classic.Points = Shot.Plan.Points;
	Classic.MarkContacts(Shot);
	if (!TestEqual(TEXT("Classic still strikes the deck"), Classic.Contacts.Num(), 3)) return false;
	for (const FLFFightTracer::FContact& Hit : Classic.Contacts)
	{
		TestEqual(TEXT("Classic strikes immediately"), Hit.Seconds, 0.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFerryGlassTest, "LowFerry.Ferry.GlassOnBend",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFFerryGlassTest::RunTest(const FString& Parameters)
{
	const FVector Lamp = LFDeck::PropCentre(ELFProp::Lamp);
	FLFFightEvent Shot;
	Shot.Type = ELFFightEventType::Fired;
	Shot.Plan.Points = {Lamp + FVector(-80, -20, 0), Lamp + FVector(-50, 0, 0), Lamp + FVector(50, 0, 0)};
	Shot.Shot.bBent = true;
	Shot.Shot.bPutOutLamp = true;
	Shot.Shot.Touched = {ELFProp::Lamp};
	FLFFightTracer Line;
	Line.Points = Shot.Plan.Points;
	Line.Travel = LFTuning::TrickTravelSeconds;
	Line.MarkContacts(Shot);
	TestTrue(TEXT("glass on the second piece of a curve"), FMath::IsNearlyEqual(Line.LampDistance, Line.Length - 50.0));
	TestEqual(TEXT("one strike on the curve"), Line.Contacts.Num(), 1);

	FLFFightTracer Spent;
	Spent.Points = Line.Points;
	Spent.Travel = Line.Travel;
	Shot.Shot.bPutOutLamp = false;
	Spent.MarkContacts(Shot);
	TestTrue(TEXT("empty cage stays quiet"), Spent.Contacts.IsEmpty() && Spent.LampDistance < 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPikeBellTest, "LowFerry.Ferry.BellGlassHand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFPikeBellTest::RunTest(const FString& Parameters)
{
	const FVector Hand = LFDeck::DrawingHand(LFDeck::Lane(ELFMan::Pike).Covers[LFTuning::CoversPerLane - 1].Feet);
	FLFFightEvent Fired;
	Fired.Type = ELFFightEventType::Fired;
	Fired.Plan.Points = {LFDeck::PlayerStartFeet() + FVector(0,0,130), LFDeck::PropCentre(ELFProp::Bell), Hand};
	Fired.Shot.bPutOutLamp = true;
	Fired.Shot.End = ELFShotEnd::Disarmed;
	Fired.Shot.Man = LFIndex(ELFMan::Pike);
	Fired.Shot.Touched = {ELFProp::Bell, ELFProp::Lamp};
	FLFFightTracer Line;
	Line.Points = Fired.Plan.Points;
	Line.Travel = LFTuning::TrickTravelSeconds;
	Line.MarkContacts(Fired);
	if (!TestEqual(TEXT("metal and glass"), Line.Contacts.Num(), 2)) return false;
	TestTrue(TEXT("separate sounds before the hand"), Line.Contacts[0].Prop == ELFProp::Bell && Line.Contacts[1].Prop == ELFProp::Lamp
		&& Line.Contacts[1].Seconds - Line.Contacts[0].Seconds >= .1f && Line.Contacts[1].Seconds < Line.Travel);
	TestTrue(TEXT("the bell rings at the rebound"), FMath::IsNearlyEqual(Line.DistanceAt(Line.Contacts[0].Seconds), Line.BellDistance, .01));
	TestTrue(TEXT("the glass breaks on crossing"), FMath::IsNearlyEqual(Line.DistanceAt(Line.Contacts[1].Seconds), Line.LampDistance, .01));
	double Last = 0.;
	for (int32 I = 0; I <= 200; ++I)
	{
		const double T = I / 200. * Line.Travel;
		const double Distance = Line.DistanceAt(T);
		if (Distance < Last || !FMath::IsNearlyEqual(T, Line.TimeAt(Distance), .00001))
		{
			AddError(TEXT("impact clock diverged from the bright tip"));
			return false;
		}
		Last = Distance;
	}
	TestTrue(TEXT("still ends in his hand"), FMath::IsNearlyEqual(Last, Line.Length, .01));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
