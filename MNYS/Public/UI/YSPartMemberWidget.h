#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YSPartMemberWidget.generated.h"

class UImage;
class UPanelWidget;
class UTextBlock;
class UYSPartScreenWidget;
class UYSPartSlotWidget;

/** 파츠 화면의 대원 한 명 열. 이름 · 초상과 장착 칸을 칸 배치 순서로 담는다. 초상에 놓은 파츠는 이 대원의 맞는 칸으로 보낸다. */
UCLASS(Abstract)
class MNYS_API UYSPartMemberWidget : public UUserWidget
{
	GENERATED_BODY()

public :
	/** 장착 칸을 만들어 OutSlots 에 더한다. 화면이 칸 전체를 한 목록으로 갖는다. */
	void Setup(UYSPartScreenWidget* InScreen, int32 InMember, TSubclassOf<UYSPartSlotWidget> SlotClass, TArray<TObjectPtr<UYSPartSlotWidget>>& OutSlots);

	/** 빠른 장착이 이 대원에게 가면 true. */
	void SetSelected(bool bSelected);

	/** 끄는 파츠가 초상 위에 있고 이 대원에게 갈 수 있으면 true. 같은 값이면 이벤트를 다시 내지 않는다. */
	void SetPortraitHint(bool bPlaceable);

	int32 GetMember() const { return Member; }

protected :
	virtual bool NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "YS | Part")
	void OnSelectedChanged(bool bSelected);

	/** 초상 테두리. 놓을 수 있으면 주황으로 밝힌다. */
	UFUNCTION(BlueprintImplementableEvent, Category = "YS | Part")
	void OnPortraitDropHint(bool bPlaceable);

private :
	// 칸에 놓다 실패한 놓기도 이 열로 올라온다. 초상 위에서 놓은 것만 받는다.
	bool IsOverPortrait(const FPointerEvent& InEvent) const;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> LoadoutPanel;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	// 놓을 자리다. 없으면 초상 놓기가 꺼진다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Portrait;

	TWeakObjectPtr<UYSPartScreenWidget> Screen;
	int32 Member = INDEX_NONE;
	bool bPortraitHint = false;
};
