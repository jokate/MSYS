// Fill out your copyright notice in the Description page of Project Settings.


#include "Playback/YSPlaybackGraphNode.h"

#include "Ability/AbilityComponent/YSPlaybackTask.h"
#include "EdGraph/EdGraph.h"
#include "Framework/Commands/GenericCommands.h"
#include "GraphEditorActions.h"
#include "Playback/YSPlaybackGraphSchema.h"
#include "ToolMenu.h"
#include "ToolMenuSection.h"

#define LOCTEXT_NAMESPACE "YSPlaybackGraphNode"

UEdGraphPin* UYSPlaybackGraphNode_Base::GetInputPin() const
{
	for (UEdGraphPin* Pin : Pins)
	{
		if (Pin != nullptr && Pin->Direction == EGPD_Input)
		{
			return Pin;
		}
	}

	return nullptr;
}

UEdGraphPin* UYSPlaybackGraphNode_Base::GetOutputPin() const
{
	for (UEdGraphPin* Pin : Pins)
	{
		if (Pin != nullptr && Pin->Direction == EGPD_Output)
		{
			return Pin;
		}
	}

	return nullptr;
}

void UYSPlaybackGraphNode_Base::NotifyLayoutChanged() const
{
	UEdGraph* Graph = GetGraph();

	if (Graph == nullptr)
	{
		return;
	}

	// 기본 종류로 알리면 그래프 화면 전체를 다시 만든다. 노드 하나만 새로 그리는 종류로 알린다.
	Graph->NotifyNodeChanged(this);
}


void UYSPlaybackGraphNode_Base::GetNodeContextMenuActions(UToolMenu* Menu, UGraphNodeContextMenuContext* Context) const
{
	if (Menu == nullptr || Context == nullptr || Context->Node == nullptr)
	{
		return;
	}

	// 핀을 직접 우클릭한 경우는 엔진이 핀 메뉴를 띄운다.
	if (Context->Pin != nullptr)
	{
		return;
	}

	FToolMenuSection& Section = Menu->AddSection(TEXT("YSPlaybackNodeActions"), LOCTEXT("NodeActionsHeader", "노드 동작"));

	// 툴킷의 GraphEditorCommands 에 매핑돼 있어야 한다. 아니면 항목이 회색으로 죽어 있다.
	Section.AddMenuEntry(FGenericCommands::Get().Delete);
	Section.AddMenuEntry(FGraphEditorCommands::Get().BreakNodeLinks);
}


void UYSPlaybackGraphNode_State::AllocateDefaultPins()
{
	CreatePin(EGPD_Input, UYSPlaybackGraphSchema::PC_Transition, TEXT("In"));
	CreatePin(EGPD_Output, UYSPlaybackGraphSchema::PC_Transition, TEXT("Out"));
}

void UYSPlaybackGraphNode_State::PostPlacedNewNode()
{
	Super::PostPlacedNewNode();

	// 붙여넣기로 온 노드는 이미 인스턴스를 갖고 있다.
	if (Playback == nullptr && PlaybackClass != nullptr)
	{
		Playback = NewObject<UYSAbilityPlaybackBase>(this, PlaybackClass, NAME_None, RF_Transactional);
	}
}

FText UYSPlaybackGraphNode_State::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	if (StateName.IsEmpty() == false)
	{
		return FText::FromString(StateName);
	}

	if (Playback == nullptr)
	{
		return LOCTEXT("EmptyState", "빈 플레이백");
	}

	return Playback->GetClass()->GetDisplayNameText();
}

void UYSPlaybackGraphNode_State::OnRenameNode(const FString& NewName)
{
	Modify();
	StateName = NewName;

	// 경로 이름에 들어가므로 다시 굽는다.
	NotifyLayoutChanged();
}

FLinearColor UYSPlaybackGraphNode_State::GetNodeTitleColor() const
{
	return FLinearColor(0.12f, 0.35f, 0.60f);
}

FText UYSPlaybackGraphNode_State::GetTooltipText() const
{
	return LOCTEXT("StateTooltip", "플레이백 노드. 몽타주 또는 시퀀스를 재생한다.");
}


UYSPlaybackGraphNode_Group::UYSPlaybackGraphNode_Group()
{
	PlaybackClass = UYSPlaybackGroup::StaticClass();

	bCanResizeNode = true;
	NodeWidth = 640;
	NodeHeight = 400;
}

bool UYSPlaybackGraphNode_Group::Contains(const UEdGraphNode& Node) const
{
	if (&Node == this)
	{
		return false;
	}

	const int32 Right = NodePosX + NodeWidth;
	const int32 Bottom = NodePosY + NodeHeight;

	if (const UYSPlaybackGraphNode_Group* Group = Cast<UYSPlaybackGraphNode_Group>(&Node))
	{
		const bool bInside = Group->NodePosX >= NodePosX && Group->NodePosY >= NodePosY
			&& Group->NodePosX + Group->NodeWidth <= Right && Group->NodePosY + Group->NodeHeight <= Bottom;

		return bInside && Group->GetArea() < GetArea();
	}

	return Node.NodePosX >= NodePosX && Node.NodePosX < Right && Node.NodePosY >= NodePosY && Node.NodePosY < Bottom;
}

UYSPlaybackGraphNode_Group* UYSPlaybackGraphNode_Group::FindParentGroup(const UEdGraphNode& Node)
{
	const UEdGraph* Graph = Node.GetGraph();

	if (Graph == nullptr)
	{
		return nullptr;
	}

	UYSPlaybackGraphNode_Group* Smallest = nullptr;

	for (UEdGraphNode* Candidate : Graph->Nodes)
	{
		UYSPlaybackGraphNode_Group* Group = Cast<UYSPlaybackGraphNode_Group>(Candidate);

		if (Group == nullptr)
		{
			continue;
		}

		if (Group->Contains(Node) == false)
		{
			continue;
		}

		if (Smallest != nullptr && Smallest->GetArea() <= Group->GetArea())
		{
			continue;
		}

		Smallest = Group;
	}

	return Smallest;
}

int32 UYSPlaybackGraphNode_Group::GetNestingDepth() const
{
	int32 Depth = 0;

	// 부모는 늘 자식보다 넓어서 고리가 없다.
	for (const UYSPlaybackGraphNode_Group* Parent = FindParentGroup(*this); Parent != nullptr; Parent = FindParentGroup(*Parent))
	{
		++Depth;
	}

	return Depth;
}

void UYSPlaybackGraphNode_Group::ResizeNode(const FVector2f& NewSize)
{
	// 엔진 기본 구현은 크기를 저장하지 않는다.
	Modify();

	NodeWidth = FMath::RoundToInt(NewSize.X);
	NodeHeight = FMath::RoundToInt(NewSize.Y);
}

FLinearColor UYSPlaybackGraphNode_Group::GetNodeTitleColor() const
{
	return FLinearColor(0.20f, 0.30f, 0.45f);
}

FText UYSPlaybackGraphNode_Group::GetTooltipText() const
{
	return LOCTEXT("GroupTooltip",
		"묶음. 상자 안에 놓인 노드가 자식이다.\n"
		"들어오면 묶음 입구의 조건 순서대로 자식 하나를 고른다. 나가는 화살표는 자식 어디에 있든 이 묶음의 Task 로 본다.");
}


void UYSPlaybackGraphNode_GroupEntry::AllocateDefaultPins()
{
	CreatePin(EGPD_Output, UYSPlaybackGraphSchema::PC_Transition, TEXT("Entry"));
}

FText UYSPlaybackGraphNode_GroupEntry::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return LOCTEXT("GroupEntryTitle", "묶음 입구");
}

FLinearColor UYSPlaybackGraphNode_GroupEntry::GetNodeTitleColor() const
{
	return FLinearColor(0.10f, 0.45f, 0.15f);
}

FText UYSPlaybackGraphNode_GroupEntry::GetTooltipText() const
{
	return LOCTEXT("GroupEntryTooltip", "묶음 상자 안에 둔다. 여기서 나가는 화살표가 묶음의 진입 경로다. 우선순위 순서로 조건을 보고 처음 맞는 자식으로 간다.");
}


void UYSPlaybackGraphNode_Entry::AllocateDefaultPins()
{
	CreatePin(EGPD_Output, UYSPlaybackGraphSchema::PC_Transition, TEXT("Entry"));
}

FText UYSPlaybackGraphNode_Entry::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return LOCTEXT("EntryTitle", "시작");
}

FLinearColor UYSPlaybackGraphNode_Entry::GetNodeTitleColor() const
{
	return FLinearColor(0.10f, 0.45f, 0.15f);
}


void UYSPlaybackGraphNode_Exit::AllocateDefaultPins()
{
	CreatePin(EGPD_Input, UYSPlaybackGraphSchema::PC_Transition, TEXT("In"));
}

FText UYSPlaybackGraphNode_Exit::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return LOCTEXT("ExitTitle", "종료");
}

FText UYSPlaybackGraphNode_Exit::GetTooltipText() const
{
	return LOCTEXT("ExitTooltip", "여기로 들어온 전환은 체인을 끝낸다. 어빌리티가 EndAbility 된다.");
}

void UYSPlaybackGraphNode_Stay::AllocateDefaultPins()
{
	CreatePin(EGPD_Input, UYSPlaybackGraphSchema::PC_Transition, TEXT("In"));
}

FText UYSPlaybackGraphNode_Stay::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return LOCTEXT("StayTitle", "유지");
}

FText UYSPlaybackGraphNode_Stay::GetTooltipText() const
{
	return LOCTEXT("StayTooltip",
		"전환하지 않고 현재 플레이백을 계속 재생한다.\n"
		"화살표의 경로 행동은 그대로 실행된다. 입력·이벤트 대기처럼 여러 번 나는 출력에만 쓴다.");
}


void UYSPlaybackGraphNode_Transition::PostInitProperties()
{
	Super::PostInitProperties();

	// 기본값을 0 으로 두고 새 노드만 최신으로 올린다 — 기본값이 최신이면 버전 칸이 없는 옛 에셋도 최신으로 읽힌다.
	if ( HasAnyFlags(RF_ClassDefaultObject | RF_NeedLoad | RF_WasLoaded) == false )
	{
		DataVersion = CurrentDataVersion;
	}
}

void UYSPlaybackGraphNode_Transition::Serialize(FArchive& Ar)
{
	Super::Serialize(Ar);

	// 런타임 산출물은 옛 정렬로 이미 구워져 있다. 다시 컴파일해도 같은 순서가 나오게 편집 값만 맞춘다.
	// PostLoad 가 아니라 여기서 한다 — 에디터 시작 중 일찍 로드되는 그래프는 PostLoad 에서 고친 값이 남지 않았다.
	if ( Ar.IsLoading() == false || DataVersion >= CurrentDataVersion )
	{
		return;
	}

	if ( DataVersion < 1 )
	{
		PriorityOrder = -PriorityOrder;
	}

	DataVersion = CurrentDataVersion;
}

void UYSPlaybackGraphNode_Transition::AllocateDefaultPins()
{
	CreatePin(EGPD_Input, UYSPlaybackGraphSchema::PC_Transition, TEXT("In"));
	CreatePin(EGPD_Output, UYSPlaybackGraphSchema::PC_Transition, TEXT("Out"));
}

UYSPlaybackTask* UYSPlaybackGraphNode_Transition::GetSourceTask() const
{
	const UYSPlaybackGraphNode_State* PrevState = GetPreviousState();

	if (PrevState == nullptr || PrevState->Playback == nullptr)
	{
		return nullptr;
	}

	const TArray<TObjectPtr<UYSPlaybackTask>>& Tasks = PrevState->Playback->Tasks;

	return Tasks.IsValidIndex(TaskIndex) ? Tasks[TaskIndex].Get() : nullptr;
}

bool UYSPlaybackGraphNode_Transition::HasValidOutput() const
{
	if (IsEntryRoute())
	{
		const UYSPlaybackGraphNode_State* NextState = GetNextState();
		const UYSPlaybackGraphNode_Group* Group = UYSPlaybackGraphNode_Group::FindParentGroup(*GetSourceNode());

		return NextState != nullptr && Group != nullptr && UYSPlaybackGraphNode_Group::FindParentGroup(*NextState) == Group;
	}

	const UYSPlaybackTask* Task = GetSourceTask();

	return Task != nullptr && OutputIndex >= 0 && OutputIndex < Task->GetOutputCount();
}

void UYSPlaybackGraphNode_Transition::CreateConnections(UYSPlaybackGraphNode_Base* From, UYSPlaybackGraphNode_Base* To)
{
	if (From == nullptr || To == nullptr)
	{
		return;
	}

	UEdGraphPin* MyInput = GetInputPin();
	UEdGraphPin* MyOutput = GetOutputPin();

	if (MyInput == nullptr || MyOutput == nullptr)
	{
		return;
	}

	MyInput->Modify();
	MyInput->BreakAllPinLinks();

	MyOutput->Modify();
	MyOutput->BreakAllPinLinks();

	if (UEdGraphPin* FromOutput = From->GetOutputPin())
	{
		FromOutput->Modify();
		FromOutput->MakeLinkTo(MyInput);
	}

	if (UEdGraphPin* ToInput = To->GetInputPin())
	{
		ToInput->Modify();
		MyOutput->MakeLinkTo(ToInput);
	}
}

UYSPlaybackGraphNode_Base* UYSPlaybackGraphNode_Transition::GetTargetNode() const
{
	const UEdGraphPin* MyOutput = GetOutputPin();

	if (MyOutput == nullptr || MyOutput->LinkedTo.Num() == 0)
	{
		return nullptr;
	}

	return Cast<UYSPlaybackGraphNode_Base>(MyOutput->LinkedTo[0]->GetOwningNode());
}

UYSPlaybackGraphNode_State* UYSPlaybackGraphNode_Transition::GetNextState() const
{
	return Cast<UYSPlaybackGraphNode_State>(GetTargetNode());
}

bool UYSPlaybackGraphNode_Transition::IsEntryRoute() const
{
	const UYSPlaybackGraphNode_Base* Source = GetSourceNode();

	return Source != nullptr && Source->IsA<UYSPlaybackGraphNode_GroupEntry>();
}

UYSPlaybackGraphNode_Base* UYSPlaybackGraphNode_Transition::GetSourceNode() const
{
	const UEdGraphPin* MyInput = GetInputPin();

	if (MyInput == nullptr || MyInput->LinkedTo.Num() == 0)
	{
		return nullptr;
	}

	return Cast<UYSPlaybackGraphNode_Base>(MyInput->LinkedTo[0]->GetOwningNode());
}

UYSPlaybackGraphNode_State* UYSPlaybackGraphNode_Transition::GetPreviousState() const
{
	return Cast<UYSPlaybackGraphNode_State>(GetSourceNode());
}

FText UYSPlaybackGraphNode_Transition::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	if (HasValidOutput() == false)
	{
		return IsEntryRoute() ? LOCTEXT("InvalidEntry", "진입 대상 없음") : LOCTEXT("InvalidOutput", "출력 없음");
	}

	const FText OutputText = GetOutputText();

	if (Actions.Num() > 0)
	{
		return FText::Format(LOCTEXT("TransitionTitleWithActions", "{0}  ▸ 행동 {1}"), OutputText, FText::AsNumber(Actions.Num()));
	}

	return OutputText;
}

FText UYSPlaybackGraphNode_Transition::GetOutputText() const
{
	if (IsEntryRoute())
	{
		return LOCTEXT("EntryRouteTitle", "진입");
	}

	const UYSPlaybackTask* Task = GetSourceTask();

	if (Task == nullptr)
	{
		return LOCTEXT("InvalidOutput", "출력 없음");
	}

	// 같은 종류의 Task 가 여럿일 수 있어 인덱스를 붙인다.
	return FText::Format(
		LOCTEXT("TransitionTitle", "[{0}] {1} · {2}"),
		FText::AsNumber(TaskIndex),
		Task->GetClass()->GetDisplayNameText(),
		Task->GetOutputDisplayName(OutputIndex));
}

FLinearColor UYSPlaybackGraphNode_Transition::GetNodeTitleColor() const
{
	return FLinearColor(0.45f, 0.30f, 0.10f);
}

FText UYSPlaybackGraphNode_Transition::GetTooltipText() const
{
	return LOCTEXT("TransitionTooltip", "전환 노드. 출발 상태의 Task 출력 하나와 전환 조건을 담는다.");
}

#undef LOCTEXT_NAMESPACE
