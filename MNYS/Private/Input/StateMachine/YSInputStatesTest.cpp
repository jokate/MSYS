// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "YSDeveloperSettings.h"
#include "General/YSInputGameplayTags.h"
#include "Input/StateMachine/YSInputStates.h"

namespace
{
	UYSInputStates* MakeState(FName Name)
	{
		const FYSInputStateDefinition* Definition = GetDefault<UYSDeveloperSettings>()->FindInputStateDefinition(Name);

		if ( Definition == nullptr )
		{
			return nullptr;
		}

		UYSInputStates* State = NewObject<UYSInputStates>(GetTransientPackage());
		State->InitState(nullptr, Name, *Definition);
		return State;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSInputStateBufferTest, "MNYS.Input.State.Buffer", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSInputStateBufferTest::RunTest(const FString& Parameters)
{
	UYSInputStates* SwitchAttack = MakeState(TEXT("ContextSwitch"));
	UYSInputStates* Damaged = MakeState(TEXT("Damaged"));
	UYSInputStates* Follow = MakeState(TEXT("SwitchFollow"));

	if ( TestTrue(TEXT("입력 상태 행이 있다"), SwitchAttack && Damaged && Follow) == false )
	{
		return false;
	}

	TestTrue(TEXT("전환 공격은 회피를 받는다"), SwitchAttack->CanBuffer(YSInputTags::InputDodge, false));
	TestFalse(TEXT("전환 공격 중 연타한 공격은 남지 않는다"), SwitchAttack->CanBuffer(YSInputTags::InputAttack, false));
	TestFalse(TEXT("큰 피격으로 막힌 동안의 회피는 남지 않는다"), Damaged->CanBuffer(YSInputTags::InputDodge, true));
	TestTrue(TEXT("막힌 동안의 공격은 지금처럼 남는다"), Damaged->CanBuffer(YSInputTags::InputAttack, true));

	for ( const FGameplayTag& Skill : { YSInputTags::InputSkill1.GetTag(), YSInputTags::InputSkill2.GetTag(), YSInputTags::InputUltimate.GetTag() } )
	{
		TestTrue(FString::Printf(TEXT("후딜이 받는다: %s"), *Skill.ToString()), Follow->CanBuffer(Skill, false));
	}

	// 혼의 궁극기는 이 태그에 묶여 있다. 분류가 빠지면 받는 입력에 있어도 나가지 않는다.
	TArray<FGameplayTag> Intents;
	Follow->ResolveIntents(YSInputTags::InputUltimate, Intents);
	TestTrue(TEXT("후딜에서 궁극기 의도가 풀린다"), Intents.Contains(FGameplayTag::RequestGameplayTag(TEXT("Actionable.Input.Ultimate"))));

	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();

	// 장전 중에 누른 공격은 장전이 끝날 때까지 남아 있다가 나간다.
	UYSInputStates* Reload = MakeState(TEXT("Reload"));

	if ( TestNotNull(TEXT("장전 상태 행이 있다"), Reload) )
	{
		TestTrue(TEXT("장전 중 공격은 선입력으로 남는다"), Reload->CanBuffer(YSInputTags::InputAttack, false));
		TestTrue(TEXT("장전의 선입력은 기본값보다 오래 남는다"), Reload->GetBufferTime() > Settings->InputBufferTime);
	}

	TestEqual(TEXT("칸을 비운 상태는 기본값을 쓴다"), Damaged->GetBufferTime(), Settings->InputBufferTime);

	TestTrue(TEXT("피격 경직 중에도 회피는 통과한다"), Settings->ActionBlockPassInputs.HasTagExact(YSInputTags::InputDodge));
	TestFalse(TEXT("피격 경직 중에는 타겟 선택을 막는다"), Settings->ActionBlockPassInputs.HasTagExact(YSInputTags::InputTargetNext));
	const FYSInputWindowRule* SwitchRule = Settings->FindInputWindowRule(TEXT("Switch"));
	const FYSInputWindowRule* AttackRule = Settings->FindInputWindowRule(TEXT("ContextSwitch"));
	TestTrue(TEXT("선택 창이 전환 공격 상태보다 위에 온다"), SwitchRule && AttackRule && SwitchRule->Priority > AttackRule->Priority);

	const FYSInputWindowRule* RecoveryRule = Settings->FindInputWindowRule(TEXT("SkillRecovery"));

	if ( TestTrue(TEXT("창 규칙이 있다"), SwitchRule != nullptr && RecoveryRule != nullptr) == false )
	{
		return false;
	}

	TestTrue(TEXT("선택 창이 스킬 후딜 창보다 위에 온다"), SwitchRule->Priority > RecoveryRule->Priority);

	for ( const FGameplayTag& Input : { YSInputTags::InputAttack.GetTag(), YSInputTags::InputDodge.GetTag(), YSInputTags::InputJump.GetTag(), YSInputTags::InputUltimate.GetTag() } )
	{
		TestTrue(FString::Printf(TEXT("선택 창을 닫는다: %s"), *Input.ToString()), SwitchRule->CloseInputs.Contains(Input));
	}

	return true;
}

#endif
