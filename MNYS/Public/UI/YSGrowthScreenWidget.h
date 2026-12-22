#pragma once

#include "CoreMinimal.h"
#include "UI/YSPopupWidget.h"
#include "YSGrowthScreenWidget.generated.h"

class UCommonButtonBase;
class UInputAction;
class UPanelWidget;
class UTextBlock;
class UYSGrowthCardWidget;
class UYSGrowthSubsystem;

/** 증강 카드 선택 화면. 레벨이 오른 대원 한 명의 카드를 보인다. 다 고르면 다음 대원으로 넘어가고, 고를 대원이 없으면 닫는다. */
UCLASS(Abstract)
class MNYS_API UYSGrowthScreenWidget : public UYSPopupWidget
{
	GENERATED_BODY()

public :
	/** 카드를 눌렀을 때. 지금 보이는 대원이 고른다. */
	void RequestPick(FName CardRow);

protected :
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

private :
	UYSGrowthSubsystem* GetGrowth() const;
	void Refresh();
	void RefreshMember(const UYSGrowthSubsystem& Growth);
	void ShiftMember(int32 Step);
	int32 FindControlledMember() const;
	void HandleSkipClicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> CardPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> SkipButton;

	// 누르면 고를 카드가 있는 다음 대원으로 넘어간다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> MemberButton;

	// 고르는 대원의 이름, 레벨, 남은 횟수.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MemberText;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Growth", meta = (DisplayName = "카드 위젯"))
	TSubclassOf<UYSGrowthCardWidget> CardClass;

	// 파츠 화면의 앞 · 다음 대원과 같은 액션을 넣는다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Growth | Input", meta = (DisplayName = "앞 대원"))
	TObjectPtr<UInputAction> PrevMemberAction;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Growth | Input", meta = (DisplayName = "다음 대원"))
	TObjectPtr<UInputAction> NextMemberAction;

	int32 SelectedMember = 0;
	FDelegateHandle GrowthChangedHandle;
	FDelegateHandle SkipClickedHandle;
	FDelegateHandle MemberClickedHandle;
};
