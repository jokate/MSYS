#pragma once

#include "CoreMinimal.h"
#include "CommonTabListWidgetBase.h"
#include "YSMenuTabListWidget.generated.h"

class UPanelWidget;

/** 탭 버튼을 줄에 놓는다. 앞 · 다음 탭 키와 선택은 CommonUI 가 맡는다. */
UCLASS(Abstract)
class MNYS_API UYSMenuTabListWidget : public UCommonTabListWidgetBase
{
	GENERATED_BODY()

protected :
	virtual void HandleTabCreation_Implementation(FName TabNameID, UCommonButtonBase* TabButton) override;
	virtual void HandleTabRemoval_Implementation(FName TabNameID, UCommonButtonBase* TabButton) override;

private :
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> TabPanel;
};
