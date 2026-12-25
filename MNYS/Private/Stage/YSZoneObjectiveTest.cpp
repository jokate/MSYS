// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Stage/YSMonsterSpawner.h"
#include "Subsystem/YSRunSubsystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSZoneGoalTest, "MNYS.Stage.Zone.Goals", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSZoneGoalTest::RunTest(const FString& Parameters)
{
	FYSZoneObjectiveState InProgress;
	InProgress.Progress = 2;
	FYSZoneObjectiveState Done;
	Done.bCompleted = true;

	FYSZoneState State;
	State.RemainingGoals = 2;

	TestFalse(TEXT("목표가 남아 있으면 적을 다 잡아도 안 깨진다"), State.RecordDefeated(TEXT("Enemy")));
	TestFalse(TEXT("같은 처치는 두 번 세지 않는다"), State.RecordDefeated(TEXT("Enemy")));
	TestFalse(TEXT("진행만 바뀌면 안 깨진다"), State.RecordObjective(TEXT("Spawner"), InProgress, true));
	TestEqual(TEXT("진행이 남는다"), State.Objectives[TEXT("Spawner")].Progress, 2);
	TestFalse(TEXT("필요 없는 목표는 세지 않는다"), State.RecordObjective(TEXT("Optional"), Done, false));
	TestEqual(TEXT("남은 것은 하나다"), State.RemainingGoals, 1);
	TestTrue(TEXT("마지막 필요 목표가 끝나면 깨진다"), State.RecordObjective(TEXT("Spawner"), Done, true));

	State.bCleared = true;
	TestFalse(TEXT("깬 구역은 다시 깨지지 않는다"), State.RecordDefeated(TEXT("Late")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSSpawnProgressTest, "MNYS.Stage.Spawner.Progress", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSSpawnProgressTest::RunTest(const FString& Parameters)
{
	TArray<FYSMonsterSpawnStep> Steps;
	Steps.SetNum(3);
	Steps[0].RepeatCount = 2;
	Steps[1].RepeatCount = 1;
	Steps[2].RepeatCount = 0;

	TestEqual(TEXT("첫 단계의 처음은 0 이다"), FYSSpawnProgress{0, 0, false}.ToNumber(Steps), 0);
	TestEqual(TEXT("둘째 단계 앞에 반복 둘이 있다"), FYSSpawnProgress{1, 0, false}.ToNumber(Steps), 2);
	TestEqual(TEXT("계속 나오는 단계는 몇 번을 돌아도 같다"), FYSSpawnProgress{2, 7, false}.ToNumber(Steps), 3);

	for ( const FYSSpawnProgress& Saved : { FYSSpawnProgress{0, 1, false}, FYSSpawnProgress{1, 0, false}, FYSSpawnProgress{2, 0, false}, FYSSpawnProgress{0, 0, true}, FYSSpawnProgress{2, 0, true} } )
	{
		const FYSSpawnProgress Restored = FYSSpawnProgress::FromNumber(Steps, Saved.ToNumber(Steps));
		TestTrue(FString::Printf(TEXT("단계 %d 반복 %d 멈춤 %d 이 그대로 돌아온다"), Saved.Step, Saved.Repeat, Saved.bStopped),
			Restored.Step == Saved.Step && Restored.Repeat == Saved.Repeat && Restored.bStopped == Saved.bStopped);
	}

	const FYSSpawnProgress Shortened = FYSSpawnProgress::FromNumber(MakeArrayView(Steps).Left(2), 3);
	TestEqual(TEXT("단계를 줄였으면 마지막 단계다"), Shortened.Step, 1);
	return true;
}

#endif
