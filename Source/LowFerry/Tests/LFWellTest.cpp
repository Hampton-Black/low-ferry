#include "Misc/AutomationTest.h"
#include "Rules/LFTuning.h"
#include "World/LFWellSet.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFWellMotionTest, "LowFerry.Well.TheDraw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFWellMotionTest::RunTest(const FString& Parameters)
{
	for (const int32 Rate : {12, 20, 30, 60, 120})
	{
		for (const bool bReturned : {false, true})
		{
			const float Duration = LFTuning::WellDrawSeconds + (bReturned ? LFTuning::WellSecondLook : 0.f);
			const FLFWellMotion Rest;
			FLFWellMotion Last;
			int32 Raises = 0, Pours = 0, AtPail = 0;
			float Looks = 0.f;
			for (int32 Frame = 0; Frame <= FMath::CeilToInt(Rate * Duration); ++Frame)
			{
				const float T = Frame / float(Rate);
				const FLFWellMotion Now = FLFWellMotion::Sample(T, bReturned);
				double Distance = FVector::Dist(Now.Grip(), FLFWellSet::Centre + FVector(157,0,142));
				if (!FMath::IsNearlyEqual(Distance, LFTuning::WellCrankRadius, .001)
					|| !FMath::IsWithinInclusive(Now.Turn, 0.f, 1.f) || (Now.Tilt > 0 && Now.Turn < 1)
					|| Now.Rise() > LFTuning::WellLiftTravel + .01
					|| (Now.Pour > 0 && (Now.Tilt <= 0 || Now.Rise() < 75))
					|| FVector::Dist(Last.Grip(), Now.Grip()) > 82. / Rate)
				{
					AddError(FString::Printf(TEXT("Disconnected grip, rope or flume at %.3f seconds (%d fps)"), T, Rate));
					return false;
				}
				Raises += Now.Turn > 0 && Last.Turn == 0;
				Pours += Now.Pour > 0 && Last.Pour == 0;
				AtPail += Now.Stream > 0 && Last.Stream == 0;
				if (Now.Watch > .7f) Looks += 1.f / Rate;
				if (AtPail > Pours || Pours > Raises)
				{
					AddError(TEXT("Water reached a dry trough before the bucket tipped"));
					return false;
				}
				Last = Now;
			}
			TestEqual(TEXT("one lift"), Raises, 1);
			TestEqual(TEXT("one tipping of the bucket"), Pours, 1);
			TestEqual(TEXT("one stream"), AtPail, 1);
			TestEqual(TEXT("only a returned man looks up the road"), Looks > 2.f, bReturned);
			TestTrue(TEXT("the tackle comes to rest"), Last.Grip().Equals(Rest.Grip(), .01) && Last.Turn == 0 && Last.Stream == 0);
		}
	}
	return true;
}

#endif
