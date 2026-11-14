// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SGraphNodeResizable.h"

class SOverlay;
class UYSPlaybackGraphNode_Group;

// 묶음 상자. 제목 띠만 잡혀서 몸통 위에서는 범위 선택이 된다.
// 상자를 끌면 안의 노드가 같이 움직인다. Shift 를 누르고 끌기 시작하면 상자만 움직인다.
class SGraphNodeYSPlaybackGroup : public SGraphNodeResizable
{
public:
	SLATE_BEGIN_ARGS(SGraphNodeYSPlaybackGroup) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UYSPlaybackGraphNode_Group* InNode);

	//~ SGraphNode
	virtual void UpdateGraphNode() override;
	virtual void CreatePinWidgets() override;
	virtual void AddPin(const TSharedRef<SGraphPin>& PinToAdd) override;
	virtual void MoveTo(const FVector2f& NewPosition, FNodeSet& NodeFilter, bool bMarkDirty = true) override;
	virtual void EndUserInteraction() const override;
	virtual int32 GetSortDepth() const override;
	virtual bool CanBeSelected(const FVector2f& MousePositionInNode) const override;
	virtual FVector2f GetDesiredSizeForMarquee2f() const override;
	virtual void GetNodeInfoPopups(FNodeInfoContext* Context, TArray<FGraphInformationPopupInfo>& Popups) const override {}
	//~ End

	//~ SWidget
	virtual FVector2D ComputeDesiredSize(float) const override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	//~ End

protected:
	//~ SGraphNodeResizable
	virtual float GetTitleBarHeight() const override;
	virtual FVector2f GetNodeMinimumSize2f() const override;
	//~ End

private:
	// 옮기기 전 상자 안에 든 노드. Shift 를 누르고 있으면 비운다.
	TArray<TWeakObjectPtr<UEdGraphNode>> GatherNodesInside() const;

	FSlateColor GetBodyColor() const;
	FSlateColor GetTitleColor() const;

	void OnNameTextCommited(const FText& InText, ETextCommit::Type CommitInfo);

	TSharedPtr<SWidget> TitleBar;
	TSharedPtr<SOverlay> PinOverlay;

	// 끄는 동안 같이 옮길 노드. 끌기를 시작할 때 한 번 고르고, 트랜잭션에 남기는 이동에서 비운다.
	TOptional<TArray<TWeakObjectPtr<UEdGraphNode>>> DragNodesInside;

	// 끌기를 놓을 때 비교한다. 클릭만 해도 끌기 끝이 불린다.
	mutable FIntPoint LastLayoutPosition = FIntPoint::ZeroValue;
};
