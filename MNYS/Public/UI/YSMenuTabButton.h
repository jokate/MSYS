#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "YSMenuTabButton.generated.h"

class UTextBlock;
class UWidget;

/** 메뉴 탭 줄의 버튼 하나. */
UCLASS(Abstract)
class MNYS_API UYSMenuTabButton : public UCommonButtonBase
{
	GENERATED_BODY()

public :
	void SetLabel(const FText& Label);
	void SetNotice(bool bShow);

private :
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LabelText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> NoticeMark;
};
