// Fill out your copyright notice in the Description page of Project Settings.


#include "Playback/SGraphNodeYSPlaybackTransition.h"

#include "ConnectionDrawingPolicy.h"
#include "Playback/YSPlaybackGraphNode.h"
#include "Styling/AppStyle.h"
#include "Styling/StyleColors.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void SGraphNodeYSPlaybackTransition::Construct(const FArguments& InArgs, UYSPlaybackGraphNode_Transition* InNode)
{
	GraphNode = InNode;

	UpdateGraphNode();
}

void SGraphNodeYSPlaybackTransition::UpdateGraphNode()
{
	InputPins.Empty();
	OutputPins.Empty();

	RightNodeBox.Reset();
	LeftNodeBox.Reset();

	GetOrAddSlot(ENodeZone::Center)
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Center)
	[
		SNew(SOverlay)

		+ SOverlay::Slot()
		.Padding(2.f)
		[
			SNew(SImage)
			.Image(FAppStyle::GetBrush(TEXT("Graph.AnimTransitionNode.ColorSpill")))
			.ColorAndOpacity(this, &SGraphNodeYSPlaybackTransition::GetTransitionColor)
		]

		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(FMargin(8.f, 2.f))
		[
			SNew(SHorizontalBox)

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SImage)
				.Image(FAppStyle::GetBrush(TEXT("Graph.AnimTransitionNode.Icon")))
				.ColorAndOpacity(FStyleColors::Background)
			]

			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(FMargin(4.f, 0.f, 0.f, 0.f))
			[
				SNew(STextBlock)
				.Text(this, &SGraphNodeYSPlaybackTransition::GetTransitionTitle)
				.ColorAndOpacity(FStyleColors::Background)
				.TextStyle(FAppStyle::Get(), TEXT("Graph.Node.NodeTitleExtraLines"))
			]
		]
	];
}

FText SGraphNodeYSPlaybackTransition::GetTransitionTitle() const
{
	if (GraphNode == nullptr)
	{
		return FText::GetEmpty();
	}

	return GraphNode->GetNodeTitle(ENodeTitleType::ListView);
}

FSlateColor SGraphNodeYSPlaybackTransition::GetTransitionColor() const
{
	const UYSPlaybackGraphNode_Transition* TransitionNode = Cast<UYSPlaybackGraphNode_Transition>(GraphNode);

	if (TransitionNode == nullptr)
	{
		return FLinearColor(0.55f, 0.55f, 0.55f);
	}

	// 안 닿은 전환과 Task 출력이 어긋나 컴파일에서 빠지는 전환은 실수이므로 붉게 띄운다.
	if (TransitionNode->IsDangling() || TransitionNode->HasValidOutput() == false)
	{
		return FLinearColor(0.90f, 0.20f, 0.15f);
	}

	return (TransitionNode->TransitionConditions.Num() > 0)
		? FLinearColor(0.95f, 0.70f, 0.25f)
		: FLinearColor(0.75f, 0.75f, 0.75f);
}

namespace YSTransitionLabel
{
	// 선이 라벨을 관통하지 않게 선 옆으로 띄우는 거리.
	static constexpr double Lift = 24.0;

	static constexpr double Step = 12.0;
	static constexpr double Padding = 4.0;

	// 라벨이 도착 쪽으로 넘어가 다른 출발의 라벨과 섞이지 않게 선 길이의 이 비율까지만 민다.
	static constexpr double MaxAlong = 0.75;

	static constexpr int32 MaxRows = 4;

	static FGeometry MakeNodeGeometry(const UEdGraphNode& Node, const SNodePanel::SNode& Widget)
	{
		return FGeometry(FVector2D(Node.NodePosX, Node.NodePosY), FVector2D::ZeroVector, Widget.GetDesiredSize(), 1.f);
	}

	static FBox2D MakeBox(const FVector2D& Corner, const FVector2D& Size)
	{
		return FBox2D(Corner - FVector2D(Padding), Corner + Size + FVector2D(Padding));
	}

	static bool Overlaps(const FBox2D& Box, const TArray<FBox2D>& Obstacles)
	{
		for (const FBox2D& Obstacle : Obstacles)
		{
			if (Box.Intersect(Obstacle))
			{
				return true;
			}
		}

		return false;
	}

	static FVector2D PlaceAlongLine(const FGeometry& StartGeom, const FGeometry& EndGeom, const FVector2D& LabelSize, const TArray<FBox2D>& PlacedLabels)
	{
		// 선 그리기와 같은 앵커를 쓴다. 상자 중심끼리 이으면 선이 상자 안으로 파고든다.
		const FVector2D SeedPoint = (FGeometryHelper::CenterOf(StartGeom) + FGeometryHelper::CenterOf(EndGeom)) * 0.5;
		const FVector2D StartAnchor = FGeometryHelper::FindClosestPointOnGeom(StartGeom, SeedPoint);
		const FVector2D EndAnchor = FGeometryHelper::FindClosestPointOnGeom(EndGeom, SeedPoint);

		const FVector2D Delta = EndAnchor - StartAnchor;
		const double Length = Delta.Size();

		// 두 앵커가 붙어 있으면 방향을 지어 준다.
		FVector2D Direction(1.0, 0.0);

		if (Length > UE_KINDA_SMALL_NUMBER)
		{
			Direction = Delta / Length;
		}

		const FVector2D Normal(Direction.Y, -Direction.X);
		const FVector2D Origin = StartAnchor + (Normal * Lift) - (LabelSize * 0.5);

		TArray<FBox2D> Obstacles = PlacedLabels;
		Obstacles.Add(FBox2D(FVector2D(StartGeom.GetAbsolutePosition()), FVector2D(StartGeom.GetAbsolutePosition() + StartGeom.GetAbsoluteSize())));
		Obstacles.Add(FBox2D(FVector2D(EndGeom.GetAbsolutePosition()), FVector2D(EndGeom.GetAbsolutePosition() + EndGeom.GetAbsoluteSize())));

		// 선을 따라 빈자리가 없으면 선에서 한 줄씩 더 띄워 다시 찾는다. 짧은 선에 라벨이 여럿이면 옆으로 쌓인다.
		for (int32 Row = 0; Row < MaxRows; ++Row)
		{
			const FVector2D RowOrigin = Origin + (Normal * Row * (LabelSize.Y + Padding * 2.0));

			for (double Along = 0.0; Along <= Length * MaxAlong; Along += Step)
			{
				const FVector2D Corner = RowOrigin + (Direction * Along);

				if (Overlaps(MakeBox(Corner, LabelSize), Obstacles))
				{
					continue;
				}

				return Corner;
			}
		}

		// 그래도 없으면 가운데에 둔다.
		return Origin + (Direction * Length * 0.5);
	}
}

void SGraphNodeYSPlaybackTransition::PerformSecondPassLayout(const TMap<UObject*, TSharedRef<SNode>>& NodeToWidgetLookup) const
{
	UYSPlaybackGraphNode_Transition* TransitionNode = CastChecked<UYSPlaybackGraphNode_Transition>(GraphNode);

	UYSPlaybackGraphNode_Base* PrevNode = TransitionNode->GetSourceNode();
	UYSPlaybackGraphNode_Base* NextNode = TransitionNode->GetTargetNode();

	// 목적지가 종료·유지여도 선 옆에 얹혀야 하므로 상태로 한정하지 않는다.
	if (PrevNode == nullptr || NextNode == nullptr)
	{
		return;
	}

	const TSharedRef<SNode>* PrevWidget = NodeToWidgetLookup.Find(PrevNode);

	if (PrevWidget == nullptr)
	{
		return;
	}

	if (PrevNode == NextNode)
	{
		PositionAboveNode(*PrevNode, (*PrevWidget)->GetDesiredSize());
		return;
	}

	FVector2D Corner;

	if (FindLabelCorner(*PrevNode, NodeToWidgetLookup, Corner) == false)
	{
		return;
	}

	GraphNode->NodePosX = static_cast<int32>(Corner.X);
	GraphNode->NodePosY = static_cast<int32>(Corner.Y);
}

void SGraphNodeYSPlaybackTransition::PositionAboveNode(const UYSPlaybackGraphNode_Base& Node, const FVector2D& NodeSize) const
{
	const UEdGraphPin* OutputPin = Node.GetOutputPin();

	if (OutputPin == nullptr)
	{
		return;
	}

	// 같은 노드의 자기 루프가 여럿이면 핀 순서대로 위로 쌓는다.
	int32 MyIndex = 0;

	for (const UEdGraphPin* LinkedPin : OutputPin->LinkedTo)
	{
		if (LinkedPin == nullptr)
		{
			continue;
		}

		if (LinkedPin->GetOwningNode() == GraphNode)
		{
			break;
		}

		const UYSPlaybackGraphNode_Transition* Sibling = Cast<UYSPlaybackGraphNode_Transition>(LinkedPin->GetOwningNode());

		if (Sibling != nullptr && Sibling->GetTargetNode() == &Node)
		{
			++MyIndex;
		}
	}

	const FVector2D PillSize = GetDesiredSize();

	const double CenterX = Node.NodePosX + (NodeSize.X * 0.5) - (PillSize.X * 0.5);
	const double AboveY = Node.NodePosY - PillSize.Y - 28.0;

	GraphNode->NodePosX = static_cast<int32>(CenterX);
	GraphNode->NodePosY = static_cast<int32>(AboveY - MyIndex * (PillSize.Y + 6.0));
}

bool SGraphNodeYSPlaybackTransition::FindLabelCorner(UYSPlaybackGraphNode_Base& Source, const TMap<UObject*, TSharedRef<SNode>>& NodeToWidgetLookup, FVector2D& OutCorner) const
{
	const UEdGraphPin* OutputPin = Source.GetOutputPin();
	const TSharedRef<SNode>* SourceWidget = NodeToWidgetLookup.Find(&Source);

	if (OutputPin == nullptr || SourceWidget == nullptr)
	{
		return false;
	}

	const FGeometry SourceGeom = YSTransitionLabel::MakeNodeGeometry(Source, **SourceWidget);

	TArray<FBox2D> PlacedLabels;

	for (const UEdGraphPin* LinkedPin : OutputPin->LinkedTo)
	{
		if (LinkedPin == nullptr)
		{
			continue;
		}

		UYSPlaybackGraphNode_Transition* Sibling = Cast<UYSPlaybackGraphNode_Transition>(LinkedPin->GetOwningNode());

		if (Sibling == nullptr)
		{
			continue;
		}

		// 자기 루프는 노드 위에 따로 놓는다.
		UYSPlaybackGraphNode_Base* Target = Sibling->GetTargetNode();

		if (Target == nullptr || Target == &Source)
		{
			continue;
		}

		const TSharedRef<SNode>* TargetWidget = NodeToWidgetLookup.Find(Target);
		const TSharedRef<SNode>* LabelWidget = NodeToWidgetLookup.Find(Sibling);

		if (TargetWidget == nullptr || LabelWidget == nullptr)
		{
			continue;
		}

		const FVector2D LabelSize = (*LabelWidget)->GetDesiredSize();
		const FGeometry TargetGeom = YSTransitionLabel::MakeNodeGeometry(*Target, **TargetWidget);
		const FVector2D Corner = YSTransitionLabel::PlaceAlongLine(SourceGeom, TargetGeom, LabelSize, PlacedLabels);

		if (Sibling == GraphNode)
		{
			OutCorner = Corner;
			return true;
		}

		PlacedLabels.Add(YSTransitionLabel::MakeBox(Corner, LabelSize));
	}

	return false;
}

int32 SGraphNodeYSPlaybackTransition::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
                                              FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	// 겹칠 때 라벨이 상자 뒤로 숨지 않게 상태 노드보다 앞에 그린다.
	return SGraphNode::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 100, InWidgetStyle, bParentEnabled);
}
