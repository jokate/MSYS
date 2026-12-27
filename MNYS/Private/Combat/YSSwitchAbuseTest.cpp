// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/YSSwitchAbusePolicy.h"
#include "GameFramework/Actor.h"
#include "General/YSEnum.h"
#include "General/YSStruct.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSSwitchAbuseRepeatTest, "MNYS.Combat.Switch.RepeatTarget", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSSwitchAbuseRepeatTest::RunTest(const FString& Parameters)
{
	const AActor* Hit = NewObject<AActor>(GetTransientPackage());
	const AActor* Passed = NewObject<AActor>(GetTransientPackage());

	FYSSwitchAbusePolicy_PerTargetDecay Policy;
	Policy.DecayWindow = 6.f;

	FYSSwitchAbuseState State;
	TestEqual(TEXT("처음 치는 적은 반복이 아니다"), Policy.GetCooldownRemaining(State, Hit, 10.f), 0.f);

	State.Record(Hit, 10.f);
	TestTrue(TEXT("6초 안이면 반복이다"), Policy.GetCooldownRemaining(State, Hit, 15.f) > 0.f);
	TestEqual(TEXT("6초가 지나면 반복이 아니다"), Policy.GetCooldownRemaining(State, Hit, 16.f), 0.f);
	TestEqual(TEXT("치지 않은 적은 반복이 아니다"), Policy.GetCooldownRemaining(State, Passed, 11.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSStaggerRuleNoStaggerTest, "MNYS.Combat.Stagger.NoStagger", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSStaggerRuleNoStaggerTest::RunTest(const FString& Parameters)
{
	FYSStaggerRule Light;
	FYSStaggerRule Firm;
	Firm.RequiredHitTraits = static_cast<int32>(EYSHitTrait::Heavy);
	FYSStaggerRule Immovable;
	Immovable.bReceivesReaction = false;

	TestTrue(TEXT("잡몹은 모든 판정에 경직한다"), Light.AdmitsReaction(EYSHitTrait::None));
	TestTrue(TEXT("정예는 강공격에 경직한다"), Firm.AdmitsReaction(EYSHitTrait::Heavy));
	TestFalse(TEXT("잡몹도 경직 없는 판정에는 경직하지 않는다"), Light.AdmitsReaction(EYSHitTrait::NoStagger));
	TestFalse(TEXT("강공격이어도 경직 없음이 이긴다"), Firm.AdmitsReaction(EYSHitTrait::Heavy | EYSHitTrait::NoStagger));
	TestFalse(TEXT("부동은 강공격에도 경직하지 않는다"), Immovable.AdmitsReaction(EYSHitTrait::Heavy));
	return true;
}

#endif
