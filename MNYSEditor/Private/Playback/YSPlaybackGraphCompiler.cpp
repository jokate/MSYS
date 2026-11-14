// Fill out your copyright notice in the Description page of Project Settings.


#include "Playback/YSPlaybackGraphCompiler.h"

#include "Ability/AbilityComponent/YSAbilityPlayback.h"
#include "Ability/AbilityComponent/YSPlaybackGraphAsset.h"
#include "EdGraph/EdGraph.h"
#include "Playback/YSPlaybackGraphNode.h"

namespace YSPlaybackCompile
{
	static UYSPlaybackGraphNode_State* FindEntryState(const UEdGraph& Graph)
	{
		for (UEdGraphNode* Node : Graph.Nodes)
		{
			const UYSPlaybackGraphNode_Entry* EntryNode = Cast<UYSPlaybackGraphNode_Entry>(Node);

			if (EntryNode == nullptr)
			{
				continue;
			}

			const UEdGraphPin* OutputPin = EntryNode->GetOutputPin();

			if (OutputPin == nullptr || OutputPin->LinkedTo.Num() == 0)
			{
				return nullptr;
			}

			return Cast<UYSPlaybackGraphNode_State>(OutputPin->LinkedTo[0]->GetOwningNode());
		}

		return nullptr;
	}

	// 묶음은 상자 위치로 정한다. 묶음 노드가 플레이백을 잃었으면 부모 없음으로 둔다.
	static int32 FindParentIndex(const UYSPlaybackGraphNode_State& State, const TMap<const UYSPlaybackGraphNode_State*, int32>& NodeToIndex)
	{
		const UYSPlaybackGraphNode_Group* Parent = UYSPlaybackGraphNode_Group::FindParentGroup(State);

		if (Parent == nullptr)
		{
			return INDEX_NONE;
		}

		const int32* ParentIndex = NodeToIndex.Find(Parent);

		return (ParentIndex != nullptr) ? *ParentIndex : INDEX_NONE;
	}

	// "콤보/1타" 꼴. 로그와 에디터에서 노드를 찾는 데 쓴다.
	static FString BuildStatePath(const UYSPlaybackGraphNode_State& State)
	{
		FString Path = State.GetNodeTitle(ENodeTitleType::FullTitle).ToString();

		for (const UYSPlaybackGraphNode_Group* Parent = UYSPlaybackGraphNode_Group::FindParentGroup(State); Parent != nullptr; Parent = UYSPlaybackGraphNode_Group::FindParentGroup(*Parent))
		{
			Path = Parent->GetNodeTitle(ENodeTitleType::FullTitle).ToString() / Path;
		}

		return Path;
	}

	// 묶음마다 입구는 하나다. 둘 이상이면 안쪽 묶음을 지울 때 경로가 소리 없이 합쳐지므로, 그 묶음의 진입 경로를 굽지 않는다.
	static TMap<int32, TArray<UYSPlaybackGraphNode_Transition*>> GatherEntryTransitions(const UYSPlaybackGraphAsset& Asset, const TMap<const UYSPlaybackGraphNode_State*, int32>& NodeToIndex)
	{
		TMap<int32, const UYSPlaybackGraphNode_GroupEntry*> GroupToEntry;
		TSet<int32> DuplicatedGroups;

		for (UEdGraphNode* Node : Asset.EdGraph->Nodes)
		{
			const UYSPlaybackGraphNode_GroupEntry* EntryNode = Cast<UYSPlaybackGraphNode_GroupEntry>(Node);

			if (EntryNode == nullptr)
			{
				continue;
			}

			const UYSPlaybackGraphNode_Group* Group = UYSPlaybackGraphNode_Group::FindParentGroup(*EntryNode);

			if (Group == nullptr)
			{
				UE_LOG(LogTemp, Warning, TEXT("%s : 묶음 입구가 묶음 상자 밖에 있다. 진입 경로로 굽지 않는다."), *Asset.GetPathName());
				continue;
			}

			const int32* GroupIndex = NodeToIndex.Find(Group);

			if (GroupIndex == nullptr)
			{
				continue;
			}

			if (GroupToEntry.Contains(*GroupIndex))
			{
				UE_LOG(LogTemp, Warning, TEXT("%s : 묶음 %s 에 묶음 입구가 둘 이상이다. 하나만 둔다. 이 묶음의 진입 경로를 굽지 않는다."),
					*Asset.GetPathName(), *Group->GetNodeTitle(ENodeTitleType::FullTitle).ToString());
				DuplicatedGroups.Add(*GroupIndex);
				continue;
			}

			GroupToEntry.Add(*GroupIndex, EntryNode);
		}

		TMap<int32, TArray<UYSPlaybackGraphNode_Transition*>> GroupToTransitions;

		for (const TPair<int32, const UYSPlaybackGraphNode_GroupEntry*>& Pair : GroupToEntry)
		{
			if (DuplicatedGroups.Contains(Pair.Key))
			{
				continue;
			}

			TArray<UYSPlaybackGraphNode_Transition*> Transitions;
			FYSPlaybackGraphCompiler::GatherOutgoingTransitions(*Pair.Value, Transitions);

			GroupToTransitions.Add(Pair.Key, MoveTemp(Transitions));
		}

		return GroupToTransitions;
	}

	// 전환 노드는 쿠킹 때 사라지므로 조건과 행동을 산출물 쪽에 옮긴다. 갈 곳은 부르는 쪽이 정한다.
	static FYSPlaybackRoute MakeRoute(const UYSPlaybackGraphNode_Transition& Transition, UObject* ActionOuter)
	{
		FYSPlaybackRoute Route;
		Route.Conditions = Transition.TransitionConditions;

		for (const UYSPlaybackAction* Action : Transition.Actions)
		{
			if (Action == nullptr)
			{
				continue;
			}

			Route.Actions.Add(DuplicateObject<UYSPlaybackAction>(Action, ActionOuter));
		}

		return Route;
	}

	static void CompileEntryRoutes(UYSPlaybackGroup& CompiledGroup, const TArray<UYSPlaybackGraphNode_Transition*>& Transitions, const TMap<const UYSPlaybackGraphNode_State*, int32>& NodeToIndex)
	{
		for (const UYSPlaybackGraphNode_Transition* Transition : Transitions)
		{
			// 런타임은 바로 아래 자식으로만 들어간다. 손자로 가려면 그 사이 묶음의 입구를 거친다.
			if (Transition->HasValidOutput() == false)
			{
				UE_LOG(LogTemp, Warning, TEXT("%s : 묶음 %s 의 진입 화살표가 같은 묶음 안의 상태로 가지 않는다. 뺀다."),
					*CompiledGroup.GetOuter()->GetPathName(), *CompiledGroup.StateName.ToString());
				continue;
			}

			const int32* NextIndex = NodeToIndex.Find(Transition->GetNextState());

			if (NextIndex == nullptr)
			{
				continue;
			}

			FYSPlaybackRoute Route = MakeRoute(*Transition, &CompiledGroup);
			Route.Target = EYSRouteTarget::Node;
			Route.NextNodeIndex = *NextIndex;

			CompiledGroup.EntryRoutes.Add(Route);
		}
	}
}

void FYSPlaybackGraphCompiler::GatherOutgoingTransitions(const UYSPlaybackGraphNode_Base& Source, TArray<UYSPlaybackGraphNode_Transition*>& OutTransitions)
{
	const UEdGraphPin* OutputPin = Source.GetOutputPin();

	if (OutputPin == nullptr)
	{
		return;
	}

	for (const UEdGraphPin* LinkedPin : OutputPin->LinkedTo)
	{
		if (LinkedPin == nullptr)
		{
			continue;
		}

		if (UYSPlaybackGraphNode_Transition* Transition = Cast<UYSPlaybackGraphNode_Transition>(LinkedPin->GetOwningNode()))
		{
			OutTransitions.Add(Transition);
		}
	}

	// 우선순위가 같은 전환끼리 순서가 뒤집히면 컴파일마다 에셋이 더러워지므로 StableSort 를 쓴다.
	OutTransitions.StableSort([](const UYSPlaybackGraphNode_Transition& A, const UYSPlaybackGraphNode_Transition& B)
	{
		return A.PriorityOrder > B.PriorityOrder;
	});
}

void FYSPlaybackGraphCompiler::Compile(UYSPlaybackGraphAsset* Asset)
{
	if (IsValid(Asset) == false || Asset->EdGraph == nullptr)
	{
		return;
	}

	const UEdGraph& Graph = *Asset->EdGraph;

	// ── 1단계 : 상태 노드를 모으고 순서를 정한다 ──────────────────────────
	TArray<UYSPlaybackGraphNode_State*> StateNodes;

	for (UEdGraphNode* Node : Graph.Nodes)
	{
		if (UYSPlaybackGraphNode_State* StateNode = Cast<UYSPlaybackGraphNode_State>(Node))
		{
			if (StateNode->Playback != nullptr)
			{
				StateNodes.Add(StateNode);
			}
		}
	}

	// 어빌리티는 0번부터 시작하므로 시작 상태를 맨 앞으로 끌어온다.
	if (UYSPlaybackGraphNode_State* EntryState = YSPlaybackCompile::FindEntryState(Graph))
	{
		const int32 EntryIndex = StateNodes.IndexOfByKey(EntryState);

		if (EntryIndex > 0)
		{
			StateNodes.Swap(0, EntryIndex);
		}
	}

	// ── 2단계 : 노드 → 인덱스 표를 만든다 ────────────────────────────────
	TMap<const UYSPlaybackGraphNode_State*, int32> NodeToIndex;
	NodeToIndex.Reserve(StateNodes.Num());

	for (int32 Index = 0; Index < StateNodes.Num(); ++Index)
	{
		NodeToIndex.Add(StateNodes[Index], Index);
	}

	// ── 3단계 : 플레이백을 에셋으로 복제한다 ─────────────────────────────
	Asset->Modify();
	Asset->Playbacks.Reset(StateNodes.Num());

	for (const UYSPlaybackGraphNode_State* StateNode : StateNodes)
	{
		UYSAbilityPlaybackBase* Compiled = DuplicateObject<UYSAbilityPlaybackBase>(StateNode->Playback, Asset);
		Compiled->ParentIndex = YSPlaybackCompile::FindParentIndex(*StateNode, NodeToIndex);
		Compiled->StateName = FName(YSPlaybackCompile::BuildStatePath(*StateNode));

		// 진입 경로의 출처는 묶음 입구의 화살표뿐이다.
		if (UYSPlaybackGroup* CompiledGroup = Cast<UYSPlaybackGroup>(Compiled))
		{
			CompiledGroup->EntryRoutes.Reset();
		}

		Asset->Playbacks.Add(Compiled);
	}

	// ── 4단계 : 화살표를 Task 출력의 경로로 굽는다 ──────────────────────
	for (int32 Index = 0; Index < StateNodes.Num(); ++Index)
	{
		UYSAbilityPlaybackBase* Compiled = Asset->Playbacks[Index];

		// 그래프의 화살표만이 경로의 출처다.
		for (UYSPlaybackTask* Task : Compiled->Tasks)
		{
			if (IsValid(Task))
			{
				Task->ResetRoutes();
			}
		}

		TArray<UYSPlaybackGraphNode_Transition*> Transitions;
		GatherOutgoingTransitions(*StateNodes[Index], Transitions);

		for (const UYSPlaybackGraphNode_Transition* Transition : Transitions)
		{
			if (Transition->HasValidOutput() == false || Compiled->Tasks.IsValidIndex(Transition->TaskIndex) == false)
			{
				continue;
			}

			UYSPlaybackTask* CompiledTask = Compiled->Tasks[Transition->TaskIndex];
			const UYSPlaybackGraphNode_Base* Target = Transition->GetTargetNode();

			FYSPlaybackRoute Route = YSPlaybackCompile::MakeRoute(*Transition, CompiledTask);

			// 종료 노드로 갔거나 아무 데도 안 닿은 경우. 런타임 결과는 같다.
			Route.Target = EYSRouteTarget::End;

			if (const UYSPlaybackGraphNode_State* NextState = Cast<UYSPlaybackGraphNode_State>(Target))
			{
				if (const int32* NextIndex = NodeToIndex.Find(NextState))
				{
					Route.Target = EYSRouteTarget::Node;
					Route.NextNodeIndex = *NextIndex;
				}
			}
			else if (Target != nullptr && Target->IsA<UYSPlaybackGraphNode_Stay>())
			{
				Route.Target = EYSRouteTarget::Stay;

				if (CompiledTask->IsRepeatable() == false)
				{
					UE_LOG(LogTemp, Warning, TEXT("%s : 한 번만 나는 출력(%s)이 유지로 간다. 노드가 멈춘 채 남는다."),
						*Asset->GetPathName(), *CompiledTask->GetClass()->GetName());
				}
			}

			CompiledTask->AddRoute(Transition->OutputIndex, Route);
		}
	}

	// ── 5단계 : 묶음 입구의 화살표를 묶음의 진입 경로로 굽는다 ──────────
	for (const TPair<int32, TArray<UYSPlaybackGraphNode_Transition*>>& Pair : YSPlaybackCompile::GatherEntryTransitions(*Asset, NodeToIndex))
	{
		UYSPlaybackGroup* CompiledGroup = Cast<UYSPlaybackGroup>(Asset->Playbacks[Pair.Key]);

		if (CompiledGroup == nullptr)
		{
			continue;
		}

		YSPlaybackCompile::CompileEntryRoutes(*CompiledGroup, Pair.Value, NodeToIndex);
	}

	for (const UYSAbilityPlaybackBase* Compiled : Asset->Playbacks)
	{
		const UYSPlaybackGroup* CompiledGroup = Cast<UYSPlaybackGroup>(Compiled);

		if (CompiledGroup == nullptr)
		{
			continue;
		}

		if (CompiledGroup->EntryRoutes.Num() > 0)
		{
			continue;
		}

		UE_LOG(LogTemp, Warning, TEXT("%s : 묶음 %s 에 진입 경로가 없다. 이 묶음으로 가는 전이는 막힌다."),
			*Asset->GetPathName(), *CompiledGroup->StateName.ToString());
	}

	// 이미 사본을 뜬 어빌리티가 이 번호를 보고 다시 뜬다.
	++Asset->CompileSerial;

	Asset->MarkPackageDirty();
}
