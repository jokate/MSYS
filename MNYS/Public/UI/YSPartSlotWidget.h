#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "Parts/YSPartTypes.h"
#include "YSPartSlotWidget.generated.h"

class UImage;
class UTextBlock;
class UYSPartScreenWidget;

/** 인벤토리 칸 · 장착 칸 하나. 끌어 놓기 · 오른쪽 클릭 · 패드 확인을 화면에 넘기기만 한다. 무엇을 보일지는 인벤토리 서브시스템에서 읽는다. */
UCLASS(Abstract)
class MNYS_API UYSPartSlotWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public :
	void Setup(UYSPartScreenWidget* InScreen, const FYSPartLocation& InLocation);
	void Refresh();

	const FYSPartLocation& GetLocation() const { return Location; }

protected :
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnClicked() override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

	/** 칸의 겉모습. bHeld 는 패드로 집어 든 칸, bMoving 은 무엇이든 옮기는 중, bPlaceable 은 옮기는 파츠를 여기 놓을 수 있음. */
	UFUNCTION(BlueprintImplementableEvent, Category = "YS | Part")
	void OnStateChanged(bool bHeld, bool bMoving, bool bPlaceable);

private :
	FText GetKindLabel() const;

	// 아이콘이 없는 파츠는 이 그림을 숨기고 이름 글자만 보인다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Icon;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	// 장착 칸의 칸 종류. 빈 칸에도 보여 무엇을 끼우는 칸인지 알린다. 인벤토리 칸은 비운다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> KindText;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Part", meta = (DisplayName = "칸 종류 이름"))
	TMap<EYSPartSlotKind, FText> KindNames;

	TWeakObjectPtr<UYSPartScreenWidget> Screen;
	FYSPartLocation Location;
};
