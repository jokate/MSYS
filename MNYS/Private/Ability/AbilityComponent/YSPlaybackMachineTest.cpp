// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Ability/AbilityComponent/YSAbilityPlayback.h"
#include "Ability/AbilityComponent/YSPlaybackCondition.h"
#include "Ability/AbilityComponent/YSPlaybackMachine.h"
#include "Ability/AbilityComponent/YSPlaybackTask.h"
#include "General/YSGameplayTag.h"

namespace YSPlaybackMachineTest
{
	/** 어빌리티 없이 상태 기계만 돌리는 주인. 노드 출입을 이름으로 적는다. */
	struct FTestHost : public FYSPlaybackHost
	{
		FTestHost()
		{
			Context->Machine = &Machine;
			Machine.SetHost(this);
		}

		virtual ~FTestHost() override
		{
			for ( UYSAbilityPlaybackBase* Node : Nodes )
			{
				if ( IsValid(Node) )
				{
					Node->RemoveFromRoot();
				}
			}
		}

		virtual const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& GetPlaybackNodes() override { return Nodes; }
		virtual TSharedPtr<FYSPlaybackContext> GetPlaybackContextForMachine() const override { return Context; }
		virtual void OnPlaybackEntering(UYSAbilityPlaybackBase& Node) override { Log.Add(TEXT("+") + Node.StateName.ToString()); }
		virtual void OnPlaybackExited(UYSAbilityPlaybackBase& Node) override { Log.Add(TEXT("-") + Node.StateName.ToString()); }

		virtual void OnPlaybackChainFinished() override
		{
			Log.Add(TEXT("끝"));
			Machine.Stop();
		}

		int32 AddLeaf(const TCHAR* Name, int32 Parent)
		{
			UYSAbilityPlaybackBase* Node = NewObject<UYSAbilityPlaybackBase>(GetTransientPackage());
			UYSPlaybackTask_WaitInput* WaitInput = NewObject<UYSPlaybackTask_WaitInput>(Node);
			WaitInput->InputTag = YSTags::Event_TraceStart;
			WaitInput->ResetRoutes();
			Node->Tasks.Add(WaitInput);
			return Register(Node, Name, Parent);
		}

		int32 AddBranchLeaf(const TCHAR* Name, int32 Parent)
		{
			UYSAbilityPlaybackBase* Node = NewObject<UYSAbilityPlaybackBase>(GetTransientPackage());
			UYSPlaybackTask_Branch* Branch = NewObject<UYSPlaybackTask_Branch>(Node);
			Branch->ResetRoutes();
			Node->Tasks.Add(Branch);
			return Register(Node, Name, Parent);
		}

		int32 AddGroup(const TCHAR* Name, int32 Parent)
		{
			return Register(NewObject<UYSPlaybackGroup>(GetTransientPackage()), Name, Parent);
		}

		/** 노드의 첫 태스크(입력 대기 · 즉시 분기)에 경로를 단다. */
		void AddRoute(int32 From, int32 To, const FGameplayTag& RequiredContextTag = FGameplayTag())
		{
			Nodes[From]->Tasks[0]->AddRoute(0, MakeRoute(To, RequiredContextTag));
		}

		/** 묶음 노드 자체에 입력 대기 태스크를 달고 경로를 단다. */
		void AddGroupInputRoute(int32 Group, int32 To, const FGameplayTag& RequiredContextTag = FGameplayTag())
		{
			UYSAbilityPlaybackBase* Node = Nodes[Group];

			if ( Node->Tasks.Num() == 0 )
			{
				UYSPlaybackTask_WaitInput* WaitInput = NewObject<UYSPlaybackTask_WaitInput>(Node);
				WaitInput->InputTag = YSTags::Event_TraceStart;
				WaitInput->ResetRoutes();
				Node->Tasks.Add(WaitInput);
			}

			Node->Tasks[0]->AddRoute(0, MakeRoute(To, RequiredContextTag));
		}

		/** 노드의 입력 대기가 창이 닫힐 때 경로를 보게 한다. */
		void WaitWindowClose(int32 Index)
		{
			CastChecked<UYSPlaybackTask_WaitInput>(Nodes[Index]->Tasks[0])->bWaitInputWindowClose = true;
		}

		void AddEntry(int32 Group, int32 Child, const FGameplayTag& RequiredContextTag = FGameplayTag())
		{
			CastChecked<UYSPlaybackGroup>(Nodes[Group])->EntryRoutes.Add(MakeRoute(Child, RequiredContextTag));
		}

		FString TakeLog()
		{
			const FString Joined = FString::Join(Log, TEXT(","));
			Log.Reset();
			return Joined;
		}

		FString DescribeChain() const
		{
			TArray<FString> Names;

			for ( const int32 Index : Machine.GetActiveChain() )
			{
				Names.Add(Nodes[Index]->StateName.ToString());
			}

			return FString::Join(Names, TEXT("/"));
		}

		bool Input()
		{
			return Machine.HandleInput(YSTags::Event_TraceStart, EYSInputPhase::Pressed);
		}

		TArray<TObjectPtr<UYSAbilityPlaybackBase>> Nodes;
		TSharedPtr<FYSPlaybackContext> Context = MakeShared<FYSPlaybackContext>();
		FYSPlaybackMachine Machine;
		TArray<FString> Log;

	private :
		int32 Register(UYSAbilityPlaybackBase* Node, const TCHAR* Name, int32 Parent)
		{
			Node->AddToRoot();
			Node->StateName = Name;
			Node->ParentIndex = Parent;
			return Nodes.Add(Node);
		}

		static FYSPlaybackRoute MakeRoute(int32 To, const FGameplayTag& RequiredContextTag)
		{
			FYSPlaybackRoute Route;
			Route.Target = To == INDEX_NONE ? EYSRouteTarget::End : EYSRouteTarget::Node;
			Route.NextNodeIndex = To;

			if ( RequiredContextTag.IsValid() )
			{
				FYSPlaybackCondition_ContextTag Condition;
				Condition.RequiredTags.AddTag(RequiredContextTag);
				Route.Conditions.Add(FInstancedStruct::Make(Condition));
			}

			return Route;
		}
	};
}

using namespace YSPlaybackMachineTest;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSPlaybackMachineFlatTest, "MNYS.Playback.Machine.Flat", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSPlaybackMachineFlatTest::RunTest(const FString& Parameters)
{
	// 묶음이 없는 그래프는 지금 동작과 같다: 끝내고 켠다.
	FTestHost Host;
	const int32 A = Host.AddLeaf(TEXT("A"), INDEX_NONE);
	const int32 B = Host.AddLeaf(TEXT("B"), INDEX_NONE);
	Host.AddRoute(A, B);
	Host.AddRoute(B, INDEX_NONE);

	TestTrue(TEXT("A 로 시작"), Host.Machine.Transition(A));
	TestEqual(TEXT("시작 기록"), Host.TakeLog(), FString(TEXT("+A")));

	TestTrue(TEXT("A 입력"), Host.Input());
	TestEqual(TEXT("A → B"), Host.TakeLog(), FString(TEXT("-A,+B")));

	TestTrue(TEXT("B 입력"), Host.Input());
	TestEqual(TEXT("B → 끝"), Host.TakeLog(), FString(TEXT("끝,-B")));
	TestEqual(TEXT("사슬 비움"), Host.Machine.GetActiveChain().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSPlaybackMachineExitEnterTest, "MNYS.Playback.Machine.ExitEnterOrder", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSPlaybackMachineExitEnterTest::RunTest(const FString& Parameters)
{
	// G1[ A, G2[ B ] ], C
	FTestHost Host;
	const int32 G1 = Host.AddGroup(TEXT("G1"), INDEX_NONE);
	const int32 A = Host.AddLeaf(TEXT("A"), G1);
	const int32 G2 = Host.AddGroup(TEXT("G2"), G1);
	const int32 B = Host.AddLeaf(TEXT("B"), G2);
	const int32 C = Host.AddLeaf(TEXT("C"), INDEX_NONE);
	Host.AddEntry(G1, A);
	Host.AddEntry(G2, B);

	TestTrue(TEXT("G1 진입"), Host.Machine.Transition(G1));
	TestEqual(TEXT("G1 진입 기록"), Host.TakeLog(), FString(TEXT("+G1,+A")));

	TestTrue(TEXT("A → B"), Host.Machine.Transition(B));
	TestEqual(TEXT("공통 조상 G1 은 남는다"), Host.TakeLog(), FString(TEXT("-A,+G2,+B")));
	TestEqual(TEXT("사슬"), Host.DescribeChain(), FString(TEXT("G1/G2/B")));

	TestTrue(TEXT("B → G2 (조상)"), Host.Machine.Transition(G2));
	TestEqual(TEXT("조상으로 가면 다시 켠다"), Host.TakeLog(), FString(TEXT("-B,-G2,+G2,+B")));

	TestTrue(TEXT("B → C"), Host.Machine.Transition(C));
	TestEqual(TEXT("잎부터 끝낸다"), Host.TakeLog(), FString(TEXT("-B,-G2,-G1,+C")));

	TestTrue(TEXT("C → C"), Host.Machine.Transition(C));
	TestEqual(TEXT("자기 자신으로 가면 다시 켠다"), Host.TakeLog(), FString(TEXT("-C,+C")));

	Host.Machine.Stop();
	TestEqual(TEXT("정지"), Host.TakeLog(), FString(TEXT("-C")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSPlaybackMachineEntryTest, "MNYS.Playback.Machine.GroupEntry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSPlaybackMachineEntryTest::RunTest(const FString& Parameters)
{
	FTestHost Host;
	const int32 Start = Host.AddLeaf(TEXT("시작"), INDEX_NONE);
	const int32 G = Host.AddGroup(TEXT("G"), INDEX_NONE);
	const int32 A = Host.AddLeaf(TEXT("A"), G);
	const int32 B = Host.AddLeaf(TEXT("B"), G);
	const int32 Closed = Host.AddGroup(TEXT("닫힘"), INDEX_NONE);
	const int32 D = Host.AddLeaf(TEXT("D"), Closed);
	Host.AddEntry(G, A, YSTags::BlockInput);
	Host.AddEntry(G, B);
	Host.AddEntry(Closed, D, YSTags::BlockLockOn);

	Host.Machine.Transition(Start);
	Host.TakeLog();

	TestTrue(TEXT("조건 없는 경로"), Host.Machine.Transition(G));
	TestEqual(TEXT("B 를 고른다"), Host.DescribeChain(), FString(TEXT("G/B")));

	Host.Context->ContextTags.AddTag(YSTags::BlockInput);
	TestTrue(TEXT("조건 경로"), Host.Machine.Transition(G));
	TestEqual(TEXT("A 를 고른다"), Host.DescribeChain(), FString(TEXT("G/A")));
	Host.TakeLog();

	AddExpectedMessage(TEXT("진입 경로가 없다"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	TestFalse(TEXT("못 고르는 묶음"), Host.Machine.Transition(Closed));
	TestEqual(TEXT("상태 그대로"), Host.DescribeChain(), FString(TEXT("G/A")));
	TestEqual(TEXT("아무것도 안 끝냄"), Host.TakeLog(), FString());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSPlaybackMachineRouteOrderTest, "MNYS.Playback.Machine.RouteOrder", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSPlaybackMachineRouteOrderTest::RunTest(const FString& Parameters)
{
	FTestHost Host;
	const int32 G = Host.AddGroup(TEXT("G"), INDEX_NONE);
	const int32 A = Host.AddLeaf(TEXT("A"), G);
	const int32 LeafTarget = Host.AddLeaf(TEXT("잎목적지"), INDEX_NONE);
	const int32 GroupTarget = Host.AddLeaf(TEXT("묶음목적지"), INDEX_NONE);
	Host.AddEntry(G, A);
	Host.AddRoute(A, LeafTarget);
	Host.AddGroupInputRoute(G, GroupTarget, YSTags::BlockInput);

	Host.Context->ContextTags.AddTag(YSTags::BlockInput);
	Host.Machine.Transition(G);
	TestTrue(TEXT("입력"), Host.Input());
	TestEqual(TEXT("묶음 경로가 먼저"), Host.DescribeChain(), FString(TEXT("묶음목적지")));

	Host.Context->ContextTags.RemoveTag(YSTags::BlockInput);
	Host.Machine.Transition(G);
	TestTrue(TEXT("입력"), Host.Input());
	TestEqual(TEXT("묶음이 못 타면 잎 경로"), Host.DescribeChain(), FString(TEXT("잎목적지")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSPlaybackMachineWindowOrderTest, "MNYS.Playback.Machine.WindowOrder", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSPlaybackMachineWindowOrderTest::RunTest(const FString& Parameters)
{
	FTestHost Host;
	const int32 G = Host.AddGroup(TEXT("G"), INDEX_NONE);
	const int32 A = Host.AddLeaf(TEXT("A"), G);
	const int32 LeafTarget = Host.AddLeaf(TEXT("잎목적지"), INDEX_NONE);
	const int32 GroupTarget = Host.AddLeaf(TEXT("묶음목적지"), INDEX_NONE);
	Host.AddEntry(G, A);
	Host.AddRoute(A, LeafTarget);
	Host.AddGroupInputRoute(G, GroupTarget, YSTags::BlockInput);
	Host.WaitWindowClose(A);
	Host.WaitWindowClose(G);

	Host.Context->ContextTags.AddTag(YSTags::BlockInput);
	Host.Machine.Transition(G);
	TestTrue(TEXT("입력은 기록만"), Host.Input());
	TestEqual(TEXT("창이 열린 동안 그대로"), Host.DescribeChain(), FString(TEXT("G/A")));
	Host.Machine.HandleInputWindowClosed();
	TestEqual(TEXT("닫힐 때 묶음 경로가 먼저"), Host.DescribeChain(), FString(TEXT("묶음목적지")));

	Host.Context->ContextTags.RemoveTag(YSTags::BlockInput);
	Host.Machine.Transition(G);
	TestTrue(TEXT("입력은 기록만"), Host.Input());
	Host.Machine.HandleInputWindowClosed();
	TestEqual(TEXT("묶음이 못 타면 잎도 같은 입력으로 탄다"), Host.DescribeChain(), FString(TEXT("잎목적지")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSPlaybackMachineProbeTest, "MNYS.Playback.Machine.Probe", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSPlaybackMachineProbeTest::RunTest(const FString& Parameters)
{
	FTestHost Host;
	const int32 Start = Host.AddBranchLeaf(TEXT("시작"), INDEX_NONE);
	const int32 G = Host.AddGroup(TEXT("G"), INDEX_NONE);
	const int32 A = Host.AddLeaf(TEXT("A"), G);
	const int32 Other = Host.AddLeaf(TEXT("다른"), INDEX_NONE);
	Host.AddEntry(G, A, YSTags::BlockInput);
	Host.AddRoute(Start, G);

	// 분기 → 묶음 → 진입 조건까지 깊게 본다.
	Host.Machine.Transition(Other);
	Host.TakeLog();

	const int32 EpochBefore = Host.Machine.GetEpoch();
	const bool bClosed = FYSPlaybackMachine::CanEnter(Host.Nodes, Start, Host.Context);
	TestFalse(TEXT("진입 조건 없음 → 못 들어감"), bClosed);
	TestEqual(TEXT("미리 보기는 상태를 안 바꾼다"), Host.DescribeChain(), FString(TEXT("다른")));
	TestEqual(TEXT("전이 번호 그대로"), Host.Machine.GetEpoch(), EpochBefore);

	AddExpectedMessage(TEXT("진입 경로가 없다"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	TestEqual(TEXT("Transition 결과 = 미리 보기"), Host.Machine.Transition(Start), bClosed);
	TestEqual(TEXT("못 들어가면 그대로"), Host.DescribeChain(), FString(TEXT("다른")));

	Host.Context->ContextTags.AddTag(YSTags::BlockInput);
	const bool bOpen = FYSPlaybackMachine::CanEnter(Host.Nodes, Start, Host.Context);
	TestTrue(TEXT("진입 조건 있음 → 들어감"), bOpen);
	TestEqual(TEXT("Transition 결과 = 미리 보기"), Host.Machine.Transition(Start), bOpen);
	TestEqual(TEXT("분기가 묶음 안 A 로"), Host.DescribeChain(), FString(TEXT("G/A")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSPlaybackMachineLoopTest, "MNYS.Playback.Machine.LoopGuard", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSPlaybackMachineLoopTest::RunTest(const FString& Parameters)
{
	// 즉시 분기 둘이 서로를 부른다. 깊이 상한에서 끊고 체인을 끝낸다.
	FTestHost Host;
	const int32 X = Host.AddBranchLeaf(TEXT("X"), INDEX_NONE);
	const int32 Y = Host.AddBranchLeaf(TEXT("Y"), INDEX_NONE);
	Host.AddRoute(X, Y);
	Host.AddRoute(Y, X);

	AddExpectedMessage(TEXT("고리로 보고"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
	AddExpectedMessage(TEXT("진입 경로가 없다"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	TestFalse(TEXT("미리 보기도 막는다"), FYSPlaybackMachine::CanEnter(Host.Nodes, X, Host.Context));

	TestFalse(TEXT("못 들어간다"), Host.Machine.Transition(X));
	TestTrue(TEXT("지금 노드가 없으니 체인 종료"), Host.Log.Contains(FString(TEXT("끝"))));
	TestEqual(TEXT("사슬 비움"), Host.Machine.GetActiveChain().Num(), 0);
	return true;
}

#endif
