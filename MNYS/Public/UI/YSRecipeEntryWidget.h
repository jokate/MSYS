#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "Parts/YSCraftTypes.h"
#include "YSRecipeEntryWidget.generated.h"

class UImage;
class UTextBlock;
class UYSPartScreenWidget;

/** 제작 목록의 레시피 한 줄. 누르면 화면에 제작을 넘기기만 한다. 무엇을 보일지는 제작 · 파츠 서브시스템에서 읽는다. */
UCLASS(Abstract)
class MNYS_API UYSRecipeEntryWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public :
	void Setup(UYSPartScreenWidget* InScreen, FName InRecipeRow);
	void Refresh();

	FName GetRecipeRow() const { return RecipeRow; }

protected :
	virtual void NativeOnClicked() override;

	/** 겉모습. None 이면 지금 만들 수 있다 (Design 03 「제작 가능 레시피 강조」). 기본은 막힌 줄을 흐리게 한다. */
	UFUNCTION(BlueprintNativeEvent, Category = "YS | Craft")
	void OnBlockChanged(EYSCraftBlock Block);

private :
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Icon;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CostText;

	TWeakObjectPtr<UYSPartScreenWidget> Screen;
	FName RecipeRow;
};
