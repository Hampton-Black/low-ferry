#include "Misc/AutomationTest.h"
#include "Rules/LFTuning.h"
#include "World/LFTelegraphSet.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFTelegraphTest, "LowFerry.Telegraph.WorkAtTheKey",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFTelegraphTest::RunTest(const FString& Parameters)
{
	// There should be a downstroke and an upstroke for every click, including at low frame rates.
	for (const int32 FPS : {20, 30, 60, 120})
	{
		int32 Edges = 0;
		bool bPressed = false;
		float Furthest = 0;
		for (int32 Frame = 0; Frame <= FMath::CeilToInt(FPS * LFTuning::TelegraphPeriod); ++Frame)
		{
			const float T = Frame / float(FPS);
			const FLFDeskMotion AtKey = FLFDeskMotion::Sample(T, false);
			const FLFDeskMotion After = FLFDeskMotion::Sample(T, true);
			Furthest = FMath::Max(Furthest, After.Square);
			if (After.Press != 0 || After.Square != AtKey.Square || AtKey.Press * AtKey.Square != 0 ||
				!FMath::IsWithinInclusive(AtKey.Press, 0.f, 1.f) || !FMath::IsWithinInclusive(AtKey.Square, 0.f, 1.f))
			{
				AddError(TEXT("The clerk should straighten the same stack and keep the key quiet after dark"));
				return false;
			}
			const bool bDown = AtKey.Press >= LFTuning::TelegraphContact;
			if (bDown != bPressed) ++Edges;
			bPressed = bDown;
		}
		TestEqual(TEXT("five paired key contacts"), Edges, 10);
		TestFalse(TEXT("the lever comes back up"), bPressed);
		TestEqual(TEXT("the clerk still works at night"), Furthest, 1.f);
	}
	return true;
}

#endif
