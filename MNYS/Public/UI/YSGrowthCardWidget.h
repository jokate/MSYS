#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "YSGrowthCardWidget.generated.h"

class UTextBlock;
class UYSGrowthScreenWidget;
class UYSGrowthSubsystem;

/** 증강 카드 한 장. 누르면 화면에 알린다. 누가 고르는지는 화면이 안다. */
UCLASS(Abstract)
class MNYS_API UYSGrowthCardWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public :
	void Setup(UYSGrowthScreenWidget* InScreen, const UYSGrowthSubsystem& Growth, FName InCardRow);

protected :
	virtual void NativeOnClicked() override;

private :
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	// 등급과 스탯 변화. 숫자는 카드 GE 에서 읽는다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DetailText;

	TWeakObjectPtr<UYSGrowthScreenWidget> Screen;
	FName CardRow;
};
