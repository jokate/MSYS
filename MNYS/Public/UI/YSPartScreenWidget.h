#pragma once

#include "CoreMinimal.h"
#include "Parts/YSPartTypes.h"
#include "UI/YSMenuPageWidget.h"
#include "YSPartScreenWidget.generated.h"

class UDragDropOperation;
class UInputAction;
class UPanelWidget;
class UYSPartMemberWidget;
class UYSPartSlotWidget;
class UYSInventorySubsystem;
class UYSCraftSubsystem;

/** 장비 탭. 대원 열과 인벤토리를 보이고, 칸 위젯의 입력을 인벤토리 서브시스템으로 넘긴다. */
UCLASS(Abstract)
class MNYS_API UYSPartScreenWidget : public UYSMenuPageWidget
{
	GENERATED_BODY()

public :
	UYSInventorySubsystem* GetInventory() const;
	UYSCraftSubsystem* GetCraft() const;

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
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private :
	/** 장비창 오른쪽 끝에서 오른쪽을 눌렀을 때. 인벤토리 첫 칸. */
	UFUNCTION()
	UWidget* GetInventoryEntry(EUINavigation InNavigation);

	/** 인벤토리 왼쪽 끝에서 왼쪽을 눌렀을 때. 고른 대원의 첫 칸. */
	UFUNCTION()
	UWidget* GetLoadoutEntry(EUINavigation InNavigation);

	void Rebuild();
	void RefreshSlots();
	void SelectMember(int32 Member);
	void SelectNextMember();
	void HandleQuickMoveAction();
	void HandleDiscardAction();
	void HandleDismantleAction();
	bool IsDismantleKey(const FKey& Key) const;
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

	// 버리기와 다른 키다. 확인 창 없이 바로 분해하므로 길게 눌러야 한다.
	// UI 액션 바인딩의 강제 홀드(bForceHold)가 듣지 않아 이 화면이 키 누름 · 뗌으로 시간을 잰다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Part | Input", meta = (DisplayName = "분해"))
	TObjectPtr<UInputAction> DismantleAction;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Part | Input", meta = (DisplayName = "분해 길게 누르기 (초)", ClampMin = "0.0"))
	float DismantleHoldTime = 0.4f;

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
	FDelegateHandle InventoryChangedHandle;

	// 분해 키를 누른 실제 시각. 누르지 않았거나 이미 분해했으면 음수. 팝업이 게임을 멈춰도 재도록 실제 시간을 쓴다.
	double DismantlePressedTime = -1.0;
};
