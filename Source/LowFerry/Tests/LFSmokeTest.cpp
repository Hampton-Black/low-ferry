#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSmokeTest, "LowFerry.Smoke.TestsRun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FLFSmokeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("five live rounds"), 6 - 1, 5);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
