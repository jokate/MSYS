#pragma once

#include "CoreMinimal.h"
#include "UI/YSPopupWidget.h"
#include "YSMenuWidget.generated.h"

class UCommonActivatableWidgetSwitcher;
class UInputAction;
class UYSMenuPageWidget;
class UYSMenuTabButton;
class UYSMenuTabListWidget;

USTRUCT()
struct FYSMenuTab
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "YS | Menu", meta = (DisplayName = "탭 ID"))
	FName TabId;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Menu", meta = (DisplayName = "이름"))
	FText Label;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Menu", meta = (DisplayName = "페이지"))
	TSubclassOf<UYSMenuPageWidget> PageClass;

	// 비우면 메뉴 안에서 탭으로만 간다. 넣으면 컨트롤러의 PopupActions 에도 같은 액션이 있어야 게임 중에 열린다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Menu", meta = (DisplayName = "바로 여는 키"))
	TObjectPtr<UInputAction> ShortcutAction;
};

/** 비전투 메뉴. 탭 줄과 페이지 스위처를 갖고, 페이지는 탭 목록으로만 안다. */
UCLASS(Abstract)
class MNYS_API UYSMenuWidget : public UYSPopupWidget
{
	GENERATED_BODY()

public :
	virtual void PrepareToOpen(const UInputAction* OpenAction) override;
	virtual void HandleShortcut(const UInputAction* Action) override;

protected :
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeOnActivated() override;
	virtual bool NativeOnHandleBackAction() override;
	virtual void GetShortcutActions(TArray<const UInputAction*>& OutActions) const override;

private :
	const FYSMenuTab* FindTab(const UInputAction* Action) const;
	void RefreshNotices();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UYSMenuTabListWidget> TabList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonActivatableWidgetSwitcher> PageSwitcher;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Menu", meta = (DisplayName = "탭", TitleProperty = "Label"))
	TArray<FYSMenuTab> Tabs;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Menu", meta = (DisplayName = "탭 버튼 위젯"))
	TSubclassOf<UYSMenuTabButton> TabButtonClass;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UYSMenuPageWidget>> Pages;

	FName OpenTabId;
};
