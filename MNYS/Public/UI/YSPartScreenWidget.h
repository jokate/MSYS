#pragma once

#include "CoreMinimal.h"
#include "Parts/YSPartTypes.h"
#include "UI/YSPopupWidget.h"
#include "YSPartScreenWidget.generated.h"

class UDragDropOperation;
class UInputAction;
class UPanelWidget;
class UYSPartMemberWidget;
class UYSPartSlotWidget;
class UYSPartSubsystem;

/** 파츠 화면. 대원 열과 인벤토리를 보이고, 칸 위젯의 입력을 파츠 서브시스템으로 넘긴다. 닫기 · 뒤로 가기 · 멈춤 값은 팝업 공통이 맡는다. */
UCLASS(Abstract)
class MNYS_API UYSPartScreenWidget : public UYSPopupWidget
{
	GENERATED_BODY()

public :
	UYSPartSubsystem* GetParts() const;

	bool RequestMove(const FYSPartLocation& From, const FYSPartLocation& To);
	void QuickMove(const FYSPartLocation& From);

	/** 초상에 놓았을 때. 낀 파츠도 Member 의 맞는 칸으로 보낸다. 옮기면 true. */
	bool QuickMoveToMember(const FYSPartLocation& From, int32 Member);
	void ConfirmSlot(const FYSPartLocation& At);
	void SetFocusedSlot(const FYSPartLocation& At);
	void ClearFocusedSlot(const FYSPartLocation& At);

	void BeginDrag(const FYSPartLocation& From);

	UFUNCTION()
	void HandleDragEnded(UDragDropOperation* Operation);

	bool IsHeld(const FYSPartLocation& At) const { return Held == At; }
	bool IsMoving() const { return GetMoveSource().IsSet(); }

	/** 끌거나 집어 든 파츠를 At 에 놓을 수 있나. */
	bool CanDropOn(const FYSPartLocation& At) const;

	/** 끄는 파츠를 Member 의 초상에 놓을 수 있나. */
	bool CanDropOnMember(int32 Member) const;

protected :
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

private :
	void Rebuild();
	void RefreshSlots();
	void SelectMember(int32 Member);
	void ShiftMember(int32 Step);
	void HandleQuickMoveAction();
	void HandleDiscardAction();
	int32 FindControlledMember() const;
	const FYSPartLocation& GetMoveSource() const { return DragSource.IsSet() ? DragSource : Held; }

	// 대원 열(UYSPartMemberWidget)을 담는 판. 가로 박스를 쓴다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> MemberPanel;

	// 칸이 넘치면 줄을 바꾸도록 WrapBox 를 쓴다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> InventoryPanel;

	// 런 밖에서 열었을 때만 보이는 안내.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EmptyNotice;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Part", meta = (DisplayName = "칸 위젯"))
	TSubclassOf<UYSPartSlotWidget> SlotClass;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Part", meta = (DisplayName = "대원 열 위젯"))
	TSubclassOf<UYSPartMemberWidget> MemberClass;

	// 마우스 오른쪽 클릭과 같은 일.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Part | Input", meta = (DisplayName = "빠른 장착"))
	TObjectPtr<UInputAction> QuickMoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Part | Input", meta = (DisplayName = "버리기"))
	TObjectPtr<UInputAction> DiscardAction;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Part | Input", meta = (DisplayName = "앞 대원"))
	TObjectPtr<UInputAction> PrevMemberAction;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Part | Input", meta = (DisplayName = "다음 대원"))
	TObjectPtr<UInputAction> NextMemberAction;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UYSPartSlotWidget>> SlotWidgets;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UYSPartMemberWidget>> MemberWidgets;

	int32 SelectedMember = INDEX_NONE;
	FYSPartLocation Held;
	FYSPartLocation DragSource;
	FYSPartLocation FocusedSlot;
	FDelegateHandle PartsChangedHandle;
};
