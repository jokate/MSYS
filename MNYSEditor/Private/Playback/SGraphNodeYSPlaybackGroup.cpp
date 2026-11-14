// Fill out your copyright notice in the Description page of Project Settings.


#include "Playback/SGraphNodeYSPlaybackGroup.h"

#include "EdGraph/EdGraph.h"
#include "Playback/SGraphNodeYSPlaybackState.h"
#include "Playback/YSPlaybackGraphNode.h"
#include "ScopedTransaction.h"
#include "SGraphPanel.h"
#include "Styling/AppStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/SInlineEditableTextBlock.h"

#define LOCTEXT_NAMESPACE "SGraphNodeYSPlaybackGroup"

namespace YSPlaybackGroupWidget
{
	// 바깥 묶음이 안쪽 묶음보다, 묶음이 보통 노드보다 아래에 그려진다.
	static constexpr int32 BaseSortDepth = -100;

	static constexpr float PinWidth = 36.f;
}

void SGraphNodeYSPlaybackGroup::Construct(const FArguments& InArgs, UYSPlaybackGraphNode_Group* InNode)
{
	GraphNode = InNode;
	UserSize = InNode->GetSize();

	UpdateGraphNode();
}

void SGraphNodeYSPlaybackGroup::UpdateGraphNode()
{
	InputPins.Empty();
	OutputPins.Empty();

	RightNodeBox.Reset();
	LeftNodeBox.Reset();

	LastLayoutPosition = FIntPoint(GraphNode->NodePosX, GraphNode->NodePosY);

	ContentScale.Bind(this, &SGraphNode::GetContentScale);

	GetOrAddSlot(ENodeZone::Center)
	.HAlign(HAlign_Fill)
	.VAlign(VAlign_Fill)
	[
		SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush(TEXT("Kismet.Comment.Background")))
		.BorderBackgroundColor(this, &SGraphNodeYSPlaybackGroup::GetBodyColor)
		.Padding(0.f)
		[
			SNew(SVerticalBox)

			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SAssignNew(TitleBar, SBorder)
				.BorderImage(FAppStyle::GetBrush(TEXT("Graph.Node.TitleBackground")))
				.BorderBackgroundColor(this, &SGraphNodeYSPlaybackGroup::GetTitleColor)
				.Padding(FMargin(10.f, 4.f, 4.f, 4.f))
				[
					SNew(SHorizontalBox)

					+ SHorizontalBox::Slot()
					.FillWidth(1.f)
					.VAlign(VAlign_Center)
					[
						SAssignNew(InlineEditableText, SInlineEditableTextBlock)
						.Style(FAppStyle::Get(), TEXT("Graph.CommentBlock.TitleInlineEditableText"))
						.Text_Lambda([this]()
						{
							return (GraphNode != nullptr) ? GraphNode->GetNodeTitle(ENodeTitleType::EditableTitle) : FText::GetEmpty();
						})
						.OnTextCommitted(this, &SGraphNodeYSPlaybackGroup::OnNameTextCommited)
						.IsReadOnly(this, &SGraphNodeYSPlaybackGroup::IsNameReadOnly)
						.IsSelected(this, &SGraphNodeYSPlaybackGroup::IsSelectedExclusively)
					]

					// 화살표는 이 띠에서 끌어 낸다. 몸통 전체를 핀으로 덮으면 상자 안 범위 선택이 막힌다.
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Fill)
					[
						SNew(SBox)
						.WidthOverride(YSPlaybackGroupWidget::PinWidth)
						[
							SAssignNew(PinOverlay, SOverlay)
						]
					]
				]
			]

			+ SVerticalBox::Slot()
			.FillHeight(1.f)
			[
				SNew(SSpacer)
			]
		]
	];

	CreatePinWidgets();
}

void SGraphNodeYSPlaybackGroup::CreatePinWidgets()
{
	const UYSPlaybackGraphNode_Base* Node = CastChecked<UYSPlaybackGraphNode_Base>(GraphNode);

	// 상태 노드와 같다. 핀 위젯은 하나만 두고, 들어오는 연결도 이 핀에 놓는다.
	UEdGraphPin* PinToShow = Node->GetOutputPin();

	if (PinToShow == nullptr)
	{
		PinToShow = Node->GetInputPin();
	}

	if (PinToShow == nullptr || PinToShow->bHidden)
	{
		return;
	}

	AddPin(SNew(SYSPlaybackStatePin, PinToShow));
}

void SGraphNodeYSPlaybackGroup::AddPin(const TSharedRef<SGraphPin>& PinToAdd)
{
	PinToAdd->SetOwner(SharedThis(this));

	PinOverlay->AddSlot()
	.HAlign(HAlign_Fill)
	.VAlign(VAlign_Fill)
	[
		PinToAdd
	];

	if (PinToAdd->GetPinObj()->Direction == EGPD_Input)
	{
		InputPins.Add(PinToAdd);
		return;
	}

	OutputPins.Add(PinToAdd);
}

void SGraphNodeYSPlaybackGroup::MoveTo(const FVector2f& NewPosition, FNodeSet& NodeFilter, bool bMarkDirty)
{
	// 끌기 처음의 상자로 한 번만 고른다. 매번 고르면 상자가 지나가는 노드가 딸려 온다.
	if (DragNodesInside.IsSet() == false)
	{
		DragNodesInside = GatherNodesInside();
	}

	const TArray<TWeakObjectPtr<UEdGraphNode>> NodesInside = DragNodesInside.GetValue();

	// 패널은 놓을 때 처음 자리로 되돌렸다가 bMarkDirty 로 다시 옮겨 트랜잭션에 남긴다. 그 이동이 끌기의 끝이다.
	if (bMarkDirty)
	{
		DragNodesInside.Reset();
	}

	const FVector2f Delta = NewPosition - GetPosition2f();

	SGraphNode::MoveTo(NewPosition, NodeFilter, bMarkDirty);

	const TSharedPtr<SGraphPanel> Panel = GetOwnerPanel();

	if (Panel.IsValid() == false)
	{
		return;
	}

	for (const TWeakObjectPtr<UEdGraphNode>& WeakChild : NodesInside)
	{
		UEdGraphNode* Child = WeakChild.Get();

		if (Child == nullptr)
		{
			continue;
		}

		const TSharedPtr<SGraphNode> ChildWidget = Panel->GetNodeWidgetFromGuid(Child->NodeGuid);

		if (ChildWidget.IsValid() == false)
		{
			continue;
		}

		// 같이 선택된 노드는 패널이 따로 옮긴다. 이미 옮긴 노드는 다시 옮기지 않는다.
		if (NodeFilter.Contains(ChildWidget) || Panel->SelectionManager.IsNodeSelected(Child))
		{
			continue;
		}

		NodeFilter.Add(ChildWidget);

		Child->Modify(bMarkDirty);
		Child->SetPosition(Child->GetPosition() + Delta);
	}
}

TArray<TWeakObjectPtr<UEdGraphNode>> SGraphNodeYSPlaybackGroup::GatherNodesInside() const
{
	TArray<TWeakObjectPtr<UEdGraphNode>> NodesInside;

	const UYSPlaybackGraphNode_Group* GroupNode = Cast<UYSPlaybackGraphNode_Group>(GraphNode);

	if (GroupNode == nullptr || GroupNode->GetGraph() == nullptr)
	{
		return NodesInside;
	}

	if (FSlateApplication::Get().GetModifierKeys().IsShiftDown())
	{
		return NodesInside;
	}

	for (UEdGraphNode* Node : GroupNode->GetGraph()->Nodes)
	{
		if (Node == nullptr)
		{
			continue;
		}

		// 전환 노드는 양 끝 상태를 따라 자리를 다시 잡는다.
		if (Node->IsA<UYSPlaybackGraphNode_Transition>() || GroupNode->Contains(*Node) == false)
		{
			continue;
		}

		NodesInside.Add(Node);
	}

	return NodesInside;
}

void SGraphNodeYSPlaybackGroup::EndUserInteraction() const
{
	const UYSPlaybackGraphNode_Base* Node = Cast<UYSPlaybackGraphNode_Base>(GraphNode);

	if (Node == nullptr)
	{
		return;
	}

	// 자리가 그대로면 다시 굽지 않는다. 굽기는 에셋을 더럽힌다.
	const FIntPoint Position(Node->NodePosX, Node->NodePosY);

	if (Position == LastLayoutPosition)
	{
		return;
	}

	LastLayoutPosition = Position;
	Node->NotifyLayoutChanged();
}

FReply SGraphNodeYSPlaybackGroup::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	const bool bWasResizing = bUserIsDragging;
	const FVector2f SizeBefore = StoredUserSize;
	const FReply Reply = SGraphNodeResizable::OnMouseButtonUp(MyGeometry, MouseEvent);

	if (bWasResizing == false)
	{
		return Reply;
	}

	if (UserSize.Equals(SizeBefore))
	{
		return Reply;
	}

	const UYSPlaybackGraphNode_Base* Node = Cast<UYSPlaybackGraphNode_Base>(GraphNode);

	if (Node == nullptr)
	{
		return Reply;
	}

	// 상자 크기가 바뀌면 안에 든 노드도 바뀐다.
	Node->NotifyLayoutChanged();
	return Reply;
}

int32 SGraphNodeYSPlaybackGroup::GetSortDepth() const
{
	const UYSPlaybackGraphNode_Group* GroupNode = Cast<UYSPlaybackGraphNode_Group>(GraphNode);

	if (GroupNode == nullptr)
	{
		return YSPlaybackGroupWidget::BaseSortDepth;
	}

	return YSPlaybackGroupWidget::BaseSortDepth + GroupNode->GetNestingDepth();
}

bool SGraphNodeYSPlaybackGroup::CanBeSelected(const FVector2f& MousePositionInNode) const
{
	return FindMouseZone(MousePositionInNode) == CRWZ_TitleBar;
}

FVector2f SGraphNodeYSPlaybackGroup::GetDesiredSizeForMarquee2f() const
{
	return FVector2f(UserSize.X, GetTitleBarHeight());
}

FVector2D SGraphNodeYSPlaybackGroup::ComputeDesiredSize(float) const
{
	return FVector2D(UserSize);
}

float SGraphNodeYSPlaybackGroup::GetTitleBarHeight() const
{
	return TitleBar.IsValid() ? TitleBar->GetDesiredSize().Y : 0.f;
}

FVector2f SGraphNodeYSPlaybackGroup::GetNodeMinimumSize2f() const
{
	return FVector2f(200.f, 120.f);
}

FSlateColor SGraphNodeYSPlaybackGroup::GetBodyColor() const
{
	const TSharedPtr<SGraphPanel> OwnerPanel = OwnerGraphPanelPtr.Pin();
	const bool bSelected = OwnerPanel.IsValid() && OwnerPanel->SelectionManager.IsNodeSelected(GraphNode);

	return bSelected ? FLinearColor(0.30f, 0.45f, 0.65f, 0.30f) : FLinearColor(0.20f, 0.30f, 0.45f, 0.18f);
}

FSlateColor SGraphNodeYSPlaybackGroup::GetTitleColor() const
{
	return (GraphNode != nullptr) ? GraphNode->GetNodeTitleColor() : FLinearColor::Gray;
}

void SGraphNodeYSPlaybackGroup::OnNameTextCommited(const FText& InText, ETextCommit::Type CommitInfo)
{
	if (GraphNode == nullptr)
	{
		return;
	}

	const FScopedTransaction Transaction(LOCTEXT("RenameGroup", "묶음 이름 변경"));

	GraphNode->OnRenameNode(InText.ToString());
}

#undef LOCTEXT_NAMESPACE
