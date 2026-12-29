#include "Misc/AutomationTest.h"
#include "Rules/LFNightRecord.h"
#include "Rules/LFTuning.h"
#include "Story/LFStory.h"
#include "World/LFPikeHouse.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPikeChoiceTest, "LowFerry.Pike.TwoNines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFPikeChoiceTest::RunTest(const FString& Parameters)
{
	FLFNightRecord Night;
	TestTrue(TEXT("an optional line before the job"), !LFStory::PikeAside(Night).IsEmpty());
	Night.bHeardPikeAside = true;
	TestTrue(TEXT("the remark alone unlocks nothing"), LFStory::PikeAside(Night).IsEmpty() && !Night.bSecretKnown[LFIndex(ELFMan::Pike)]);
	Night.StartNight(2);
	TestTrue(TEXT("a new night clears the aside"), Night.TakeJob() && !LFStory::PikeAside(Night).IsEmpty());
	TestTrue(TEXT("the ordinary story still works"), Night.LearnSecret(ELFMan::Pike) && Night.BeginFight());
	TestTrue(TEXT("never on deck"), LFStory::PikeAside(Night).IsEmpty());
	for (int32 Index = 0; Index < 4; ++Index)
	{
		FLFShotRecord Shot;
		Shot.Chamber = Night.FireRound();
		if (Index == 0)
		{
			Shot.bPutOutLamp = true;
			Shot.Touched.Add(ELFProp::Lamp);
		}
		if (Index == 2)
		{
			Shot.End = ELFShotEnd::Killed;
			Shot.Man = LFIndex(ELFMan::Pike);
		}
		Night.RecordShot(Shot);
	}
	for (ELFMan Man : {ELFMan::Teague, ELFMan::Marrow, ELFMan::Reese}) TestTrue(TEXT("the others walk away"), Night.BackDown(Man));
	TestTrue(TEXT("one live cartridge"), Night.EndFightIfOver() && Night.LiveRounds() == 1 && Night.PickUpPhone());
	Night.bOfferMade = true;
	FLFNightRecord Kept = Night, Home = Night, Other = Night;
	TestTrue(TEXT("keep the last round"), Kept.KeepRounds() && Kept.LiveRounds() == 1 && Kept.Population() == 8);
	TestTrue(TEXT("bring him home"), Home.Trade(ELFReturned::Pike) && Home.Population() == 9 && Home.LiveRounds() == 0);
	TestTrue(TEXT("spend it on the other line"), Other.Trade(ELFReturned::OtherLine) && Other.Population() == 9 && Other.LiveRounds() == 0);
	TestTrue(TEXT("the casing is only cleared for him"), Kept.CasingMan[2] == LFIndex(ELFMan::Pike)
		&& Other.CasingMan[2] == Kept.CasingMan[2] && Home.CasingMan[2] == INDEX_NONE);
	auto Read = [](ELFReadable What, const FLFNightRecord& N)
	{
		FString Text;
		for (const FLFSpeech& Line : LFStory::Read(What, N)) Text += Line.Text;
		return Text;
	};
	TestEqual(TEXT("identical signs"), LFStory::WorldText(ELFReadable::PopulationSign, Home), LFStory::WorldText(ELFReadable::PopulationSign, Other));
	for (ELFReadable What : {ELFReadable::MachinePike, ELFReadable::PikePhotograph})
	{
		TestTrue(TEXT("the other line leaves this home unchanged"), Read(What, Kept) == Read(What, Other) && Read(What, Home) != Read(What, Other));
	}
	TestTrue(TEXT("only the other line fills the supper window"), Read(ELFReadable::LaidTable, Kept) == Read(ELFReadable::LaidTable, Home)
		&& Read(ELFReadable::LaidTable, Home) != Read(ELFReadable::LaidTable, Other));
	for (const FLFNightRecord* N : {&Kept, &Home, &Other})
	{
		TestTrue(TEXT("the window stays lit when the deck lamp breaks"),
			N->bLampOut && Read(ELFReadable::PikeLamp, *N) == Read(ELFReadable::PikeLamp, FLFNightRecord()));
		TestTrue(TEXT("no late aside"), LFStory::PikeAside(*N).IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPikeMotionTest, "LowFerry.Pike.CapIndoors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFPikeMotionTest::RunTest(const FString& Parameters)
{
	for (int32 Rate : {12, 24, 30, 60, 120})
	{
		for (bool bReturned : {false, true})
		{
			FLFPikeMotion Last;
			int32 Reaches = 0, Touches = 0;
			for (int32 Frame = 0; Frame <= Rate * 10; ++Frame)
			{
				const float T = Frame / float(Rate);
				const auto Now = FLFPikeMotion::Sample(T, T, true, bReturned);
				Touches += Now.Touch > 0 && Last.Touch == 0;
				Reaches += Now.Reach > 0 && Last.Reach == 0;
				if ((Now.Lift > 0 && Now.Pass < 1 && Now.Touch < .998f)
					|| (Now.Release > 0 && Now.Reach < .998f) || (Now.Settle > 0 && Now.Pass < 1)
					|| (bReturned && (Now.Lift > 0 || Now.Pass > 0)) || (!bReturned && Now.Sit > 0)
					|| FVector::Dist(Last.InHands().GetLocation(), Now.InHands().GetLocation()) > 70. / Rate)
				{
					AddError(FString::Printf(TEXT("Lost contact at %.3f (%d Hz)"), T, Rate));
					return false;
				}
				Last = Now;
			}
			TestEqual(TEXT("one offer"), Reaches, 1);
			TestEqual(TEXT("one touch"), Touches, 1);
			TestTrue(TEXT("holds the last pose"), Last.Touch == 0 && (bReturned ? Last.Sit == 1 && Last.Reach == 0 : Last.Settle == 1 && Last.Reach == 1));
		}
	}
	return true;
}

#endif
