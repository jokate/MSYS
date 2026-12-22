#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "YSGrowthMemberWidget.generated.h"

class UTextBlock;
class UYSGrowthScreenWidget;

/** 증강 카드 화면의 대원 한 명. 누르면 화면이 이 대원의 카드를 보인다. 고를 카드가 없으면 눌리지 않는다. */
UCLASS(Abstract)
class MNYS_API UYSGrowthMemberWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public :
	void Setup(UYSGrowthScreenWidget* InScreen, int32 InMember, bool bHasPendingChoice);

protected :
	virtual void NativeOnClicked() override;

private :
	// 대원의 이름, 레벨, 남은 횟수.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MemberText;

	TWeakObjectPtr<UYSGrowthScreenWidget> Screen;
	int32 Member = INDEX_NONE;
};
