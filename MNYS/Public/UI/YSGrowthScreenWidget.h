#pragma once

#include "CoreMinimal.h"
#include "UI/YSPopupWidget.h"
#include "YSGrowthScreenWidget.generated.h"

class UCommonButtonBase;
class UPanelWidget;
class UTextBlock;
class UWidgetSwitcher;
class UYSGrowthCardWidget;
class UYSGrowthMemberWidget;
class UYSGrowthSubsystem;

/** 증강 카드 선택 화면. 대원을 먼저 고르고, 그 대원의 카드를 고른다. 다 고르면 대원 선택으로 돌아가고, 고를 대원이 없으면 닫는다. */
UCLASS(Abstract)
class MNYS_API UYSGrowthScreenWidget : public UYSPopupWidget
{
	GENERATED_BODY()

public :
	/** 대원을 눌렀을 때. 그 대원의 카드로 들어간다. */
	void SelectMember(int32 Member);

	/** 카드를 눌렀을 때. 선택한 대원이 고른다. */
	void RequestPick(FName CardRow);

	/** 「이름 · 레벨 · 고를 횟수」. 대원 위젯도 쓴다. */
	FText DescribeMember(int32 Member) const;

protected :
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	// 카드를 보는 중이면 닫지 않고 대원 선택으로 돌아간다.
	virtual bool NativeOnHandleBackAction() override;

private :
	UYSGrowthSubsystem* GetGrowth() const;
	void Refresh();
	void RebuildMembers(const UYSGrowthSubsystem& Growth);
	void RebuildCards(const UYSGrowthSubsystem& Growth);
	int32 FindControlledMember() const;
	void HandleSkipClicked();

	// 0번은 대원 선택, 1번은 카드 선택.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidgetSwitcher> StepSwitcher;

	// 자식 순서가 대원 번호다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> MemberPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> CardPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> SkipButton;

	// 카드를 고르는 대원의 이름, 레벨, 남은 횟수.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MemberText;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Growth", meta = (DisplayName = "카드 위젯"))
	TSubclassOf<UYSGrowthCardWidget> CardClass;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Growth", meta = (DisplayName = "대원 위젯"))
	TSubclassOf<UYSGrowthMemberWidget> MemberClass;

	// 대원 선택 중이면 INDEX_NONE.
	int32 SelectedMember = INDEX_NONE;
	FDelegateHandle GrowthChangedHandle;
	FDelegateHandle SkipClickedHandle;
};
