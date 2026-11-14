// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/AbilityComponent/YSPlaybackMachine.h"

#include "Ability/AbilityComponent/YSAbilityPlayback.h"
#include "Ability/AbilityComponent/YSPlaybackTask.h"

namespace YSPlaybackMachine
{
	FString DescribeNode(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, int32 Index)
	{
		const UYSAbilityPlaybackBase* Node = Nodes.IsValidIndex(Index) ? Nodes[Index].Get() : nullptr;

		if ( IsValid(Node) == false || Node->StateName.IsNone() )
		{
			return FString::FromInt(Index);
		}

		return FString::Printf(TEXT("%d(%s)"), Index, *Node->StateName.ToString());
	}
}

bool FYSPlaybackMachine::CanEnter(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, int32 Index, const TSharedPtr<FYSPlaybackContext>& Context)
{
	return ResolveEntry(Nodes, Index, Context, 0, nullptr);
}

bool FYSPlaybackMachine::CanEnter(int32 Index) const
{
	if ( Host == nullptr )
	{
		return false;
	}

	return CanEnter(Host->GetPlaybackNodes(), Index, Host->GetPlaybackContextForMachine());
}

bool FYSPlaybackMachine::ResolveEntry(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, int32 Index, const TSharedPtr<FYSPlaybackContext>& Context, int32 InDepth, TArray<FEntryStep>* OutSteps)
{
	const UYSAbilityPlaybackBase* Node = Nodes.IsValidIndex(Index) ? Nodes[Index].Get() : nullptr;

	if ( IsValid(Node) == false )
	{
		return false;
	}

	if ( InDepth >= MaxDepth )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Playback] 노드 %s: 진입 경로가 %d 단을 넘는다. 고리로 보고 들어가지 않는다."), *YSPlaybackMachine::DescribeNode(Nodes, Index), MaxDepth);
		return false;
	}

	const UYSPlaybackGroup* Group = Cast<UYSPlaybackGroup>(Node);

	// 잎. 첫 태스크가 즉시 분기면 통과할 경로가 있어야 한다. 고르기는 Play 에서 분기가 한다.
	if ( IsValid(Group) == false )
	{
		const UYSPlaybackTask_Branch* Branch = Node->Tasks.Num() > 0 ? Cast<UYSPlaybackTask_Branch>(Node->Tasks[0]) : nullptr;

		if ( Branch == nullptr )
		{
			return true;
		}

		if ( Context.IsValid() == false || Branch->OutputRoutes.IsValidIndex(0) == false )
		{
			return false;
		}

		for ( const FYSPlaybackRoute& Route : Branch->OutputRoutes[0].Routes )
		{
			if ( IsRoutePassable(Nodes, Route, Context, InDepth + 1) )
			{
				return true;
			}
		}

		return false;
	}

	if ( Context.IsValid() == false )
	{
		return false;
	}

	for ( const FYSPlaybackRoute& Route : Group->EntryRoutes )
	{
		const UYSAbilityPlaybackBase* Child = Nodes.IsValidIndex(Route.NextNodeIndex) ? Nodes[Route.NextNodeIndex].Get() : nullptr;

		// 진입 경로는 바로 아래 자식만 고른다.
		if ( Route.Target != EYSRouteTarget::Node || IsValid(Child) == false || Child->ParentIndex != Index )
		{
			continue;
		}

		if ( UYSAbilityPlaybackBase::AreConditionsSatisfied(Route.Conditions, Context) == false || UYSAbilityPlaybackBase::AreActionsReady(Route.Actions, Context) == false )
		{
			continue;
		}

		const int32 Mark = OutSteps != nullptr ? OutSteps->Num() : 0;

		if ( OutSteps != nullptr )
		{
			OutSteps->Add({ Index, &Route });
		}

		if ( ResolveEntry(Nodes, Route.NextNodeIndex, Context, InDepth + 1, OutSteps) )
		{
			return true;
		}

		if ( OutSteps != nullptr )
		{
			OutSteps->SetNum(Mark);
		}
	}

	return false;
}

bool FYSPlaybackMachine::IsRoutePassable(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, const FYSPlaybackRoute& Route, const TSharedPtr<FYSPlaybackContext>& Context, int32 InDepth)
{
	if ( UYSAbilityPlaybackBase::AreConditionsSatisfied(Route.Conditions, Context) == false || UYSAbilityPlaybackBase::AreActionsReady(Route.Actions, Context) == false )
	{
		return false;
	}

	if ( Route.Target != EYSRouteTarget::Node )
	{
		return true;
	}

	return ResolveEntry(Nodes, Route.NextNodeIndex, Context, InDepth, nullptr);
}

bool FYSPlaybackMachine::IsAncestorOf(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, int32 Ancestor, int32 Index)
{
	int32 Current = Nodes.IsValidIndex(Index) && IsValid(Nodes[Index]) ? Nodes[Index]->ParentIndex : INDEX_NONE;

	// 부모 번호가 고리를 이뤄도 노드 수만큼만 오른다.
	for ( int32 Step = 0; Step < Nodes.Num() && Current != INDEX_NONE; ++Step )
	{
		if ( Current == Ancestor )
		{
			return true;
		}

		Current = Nodes.IsValidIndex(Current) && IsValid(Nodes[Current]) ? Nodes[Current]->ParentIndex : INDEX_NONE;
	}

	return false;
}

bool FYSPlaybackMachine::Transition(int32 Index)
{
	if ( Host == nullptr )
	{
		return false;
	}

	const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes = Host->GetPlaybackNodes();
	const TSharedPtr<FYSPlaybackContext> Context = Host->GetPlaybackContextForMachine();

	// 범위 밖 · null 은 데이터 오류다. 그냥 돌려보내면 체인을 이어갈 주체가 없어 어빌리티가 켜진 채 남는다.
	if ( IsValid(GetNode(Index)) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Playback] 노드 %d 를 켤 수 없다(범위 밖 또는 null, 노드 %d개). 체인을 끝낸다."), Index, Nodes.Num());
		Finish();
		return false;
	}

	if ( Depth >= MaxDepth )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Playback] 노드 %s: 전이 안의 전이가 %d 번 겹쳤다. 고리로 보고 체인을 끝낸다."), *YSPlaybackMachine::DescribeNode(Nodes, Index), MaxDepth);
		Finish();
		return false;
	}

	TArray<FEntryStep> Steps;

	if ( ResolveEntry(Nodes, Index, Context, 0, &Steps) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Playback] 노드 %s 로 들어갈 진입 경로가 없다. 지금 노드 %s 그대로."),
			*YSPlaybackMachine::DescribeNode(Nodes, Index), *YSPlaybackMachine::DescribeNode(Nodes, GetCurrentIndex()));

		// 지금 노드가 없으면 남을 상태도 없다.
		if ( ActiveChain.Num() == 0 )
		{
			Finish();
		}

		return false;
	}

	TGuardValue<int32> DepthGuard(Depth, Depth + 1);
	const int32 StartEpoch = ++Epoch;

	const int32 KeepCount = FindExitBoundary(Index);
	const int32 Boundary = KeepCount > 0 ? ActiveChain[KeepCount - 1] : INDEX_NONE;
	ExitAbove(KeepCount);

	if ( Epoch != StartEpoch )
	{
		return true;
	}

	// 경계 아래부터 목적지까지 켠다. 목적지의 조상 중 아직 안 켜진 것이 위에서부터 켜진다.
	TArray<int32> Path;

	for ( int32 Current = Index; Current != INDEX_NONE && Current != Boundary && Path.Num() <= Nodes.Num(); Current = Nodes[Current]->ParentIndex )
	{
		if ( IsValid(GetNode(Current)) == false )
		{
			break;
		}

		Path.Insert(Current, 0);
	}

	for ( const int32 PathIndex : Path )
	{
		if ( EnterNode(PathIndex, Context, StartEpoch) == false )
		{
			return true;
		}
	}

	// 목적지가 묶음이면 고른 진입 경로대로 자식을 켠다.
	for ( const FEntryStep& Step : Steps )
	{
		UYSAbilityPlaybackBase::ConsumeConditions(Step.Route->Conditions, Context);
		UYSAbilityPlaybackBase::ExecuteActions(Step.Route->Actions, Context);

		if ( Epoch != StartEpoch )
		{
			return true;
		}

		if ( EnterNode(Step.Route->NextNodeIndex, Context, StartEpoch) == false )
		{
			return true;
		}
	}

	return true;
}

void FYSPlaybackMachine::Finish()
{
	++Epoch;

	if ( Host != nullptr )
	{
		Host->OnPlaybackChainFinished();
	}
}

void FYSPlaybackMachine::Stop()
{
	++Epoch;

	while ( ActiveChain.Num() > 0 )
	{
		UYSAbilityPlaybackBase* Node = GetNode(ActiveChain.Pop());

		if ( IsValid(Node) == false )
		{
			continue;
		}

		Node->ReleaseMotionWarp();
		// 시퀀스 플레이어는 어빌리티가 끝나도 스스로 멈추지 않는다. 안 끊으면 OnFinished 가 null 컨텍스트로 돌아오거나 bPauseAtEnd 로 굳는다.
		Node->EndPlay();

		if ( Host != nullptr )
		{
			Host->OnPlaybackExited(*Node);
		}
	}
}

bool FYSPlaybackMachine::Resume(int32 Index, const FGameplayTag& InputTag, EYSInputPhase InputPhase)
{
	UYSAbilityPlaybackBase* Node = GetNode(Index);
	const TSharedPtr<FYSPlaybackContext> Context = Host != nullptr ? Host->GetPlaybackContextForMachine() : nullptr;

	if ( IsValid(Node) == false || Context.IsValid() == false )
	{
		return false;
	}

	// 경로가 다음 노드를 켤 때 이 노드를 끝내야 하므로 지금 노드로 둔다. 조상은 켜지 않았으니 사슬에 넣지 않는다.
	++Epoch;
	ActiveChain.Reset();
	ActiveChain.Add(Index);

	if ( Node->Resume(Context, InputTag, InputPhase) )
	{
		return true;
	}

	// 노드가 스스로 끝났다.
	if ( ActiveChain.Num() == 1 && ActiveChain[0] == Index )
	{
		ActiveChain.Reset();
	}

	return false;
}

bool FYSPlaybackMachine::HandleInput(const FGameplayTag& InputTag, EYSInputPhase InputPhase)
{
	const TArray<int32> Chain = ActiveChain;
	const int32 StartEpoch = Epoch;

	for ( int32 i = Chain.Num() - 1; i >= 0; --i )
	{
		UYSAbilityPlaybackBase* Node = GetNode(Chain[i]);

		if ( IsValid(Node) && Node->HandleInput(InputTag, InputPhase) )
		{
			return true;
		}

		if ( Epoch != StartEpoch )
		{
			return false;
		}
	}

	return false;
}

void FYSPlaybackMachine::HandleInputWindowClosed()
{
	const TArray<int32> Chain = ActiveChain;
	const int32 StartEpoch = Epoch;

	for ( int32 i = Chain.Num() - 1; i >= 0; --i )
	{
		UYSAbilityPlaybackBase* Node = GetNode(Chain[i]);

		if ( IsValid(Node) && Node->HandleInputWindowClosed() )
		{
			return;
		}

		if ( Epoch != StartEpoch )
		{
			return;
		}
	}

	const UYSAbilityPlaybackBase* Leaf = Chain.Num() > 0 ? GetNode(Chain.Last()) : nullptr;

	if ( IsValid(Leaf) == false || Leaf->GetContext().IsValid() == false )
	{
		return;
	}

	if ( Leaf->bEndChainOnUnmatchedInput )
	{
		Finish();
	}
}

bool FYSPlaybackMachine::IsInLateInput() const
{
	for ( const int32 Index : ActiveChain )
	{
		const UYSAbilityPlaybackBase* Node = GetNode(Index);

		if ( IsValid(Node) && Node->IsInLateInput() )
		{
			return true;
		}
	}

	return false;
}

void FYSPlaybackMachine::OnHit(const TArray<FHitResult>& HitResults)
{
	const TArray<int32> Chain = ActiveChain;
	const int32 StartEpoch = Epoch;

	for ( int32 i = Chain.Num() - 1; i >= 0; --i )
	{
		UYSAbilityPlaybackBase* Node = GetNode(Chain[i]);

		if ( IsValid(Node) )
		{
			Node->OnHit(HitResults);
		}

		if ( Epoch != StartEpoch )
		{
			return;
		}
	}
}

void FYSPlaybackMachine::HandleContextTagChanged()
{
	const TArray<int32> Chain = ActiveChain;
	const int32 StartEpoch = Epoch;

	for ( int32 i = Chain.Num() - 1; i >= 0; --i )
	{
		UYSAbilityPlaybackBase* Node = GetNode(Chain[i]);

		if ( IsValid(Node) )
		{
			Node->HandleContextTagChanged();
		}

		if ( Epoch != StartEpoch )
		{
			return;
		}
	}
}

UYSAbilityPlaybackBase* FYSPlaybackMachine::GetCurrent() const
{
	return GetNode(GetCurrentIndex());
}

UYSAbilityPlaybackBase* FYSPlaybackMachine::GetNode(int32 Index) const
{
	if ( Host == nullptr )
	{
		return nullptr;
	}

	const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes = Host->GetPlaybackNodes();

	return Nodes.IsValidIndex(Index) ? Nodes[Index].Get() : nullptr;
}

int32 FYSPlaybackMachine::FindExitBoundary(int32 Target) const
{
	const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes = Host->GetPlaybackNodes();
	int32 KeepCount = 0;

	// 목적지의 진짜 조상인 활성 노드는 남긴다. 목적지 자신이나 그 아래는 다시 켜도록 끝낸다.
	while ( KeepCount < ActiveChain.Num() && IsAncestorOf(Nodes, ActiveChain[KeepCount], Target) )
	{
		++KeepCount;
	}

	return KeepCount;
}

void FYSPlaybackMachine::ExitAbove(int32 KeepCount)
{
	while ( ActiveChain.Num() > KeepCount )
	{
		UYSAbilityPlaybackBase* Node = GetNode(ActiveChain.Pop());

		if ( IsValid(Node) == false )
		{
			continue;
		}

		Node->EndPlay();
		Host->OnPlaybackExited(*Node);
	}
}

bool FYSPlaybackMachine::EnterNode(int32 Index, const TSharedPtr<FYSPlaybackContext>& Context, int32 StartEpoch)
{
	UYSAbilityPlaybackBase* Node = GetNode(Index);

	if ( IsValid(Node) == false )
	{
		return false;
	}

	ActiveChain.Add(Index);
	Host->OnPlaybackEntering(*Node);

	if ( Epoch != StartEpoch )
	{
		return false;
	}

	Node->Play(Context);

	// 일이 시작됐는지는 Play 가 끝난 뒤에 안다. Play 안에서 체인이 끝나도 이 노드의 몫은 센다.
	Host->OnPlaybackEntered(*Node);

	return Epoch == StartEpoch;
}
