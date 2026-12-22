#pragma once

#include "CoreMinimal.h"
#include "UI/YSMenuPageWidget.h"
#include "YSCraftPageWidget.generated.h"

class UPanelWidget;
class UYSCraftSubsystem;
class UYSPartSubsystem;
class UYSRecipeEntryWidget;

/** 제작 탭. 아는 레시피를 보이고, 누른 줄을 제작 서브시스템으로 넘긴다. */
UCLASS(Abstract)
class MNYS_API UYSCraftPageWidget : public UYSMenuPageWidget
{
	GENERATED_BODY()

public :
	UYSPartSubsystem* GetParts() const;
	UYSCraftSubsystem* GetCraft() const;

	/** 레시피 줄을 눌렀을 때. 만들면 true. */
	bool RequestCraft(FName RecipeRow);

protected :
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

private :
	void RebuildRecipes();
	void RefreshCraft();

	// 제작 목록(UYSRecipeEntryWidget)을 담는 판. 세로 박스를 쓴다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> RecipePanel;

	// 아는 레시피가 없을 때만 보이는 안내.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EmptyNotice;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Craft", meta = (DisplayName = "레시피 줄 위젯"))
	TSubclassOf<UYSRecipeEntryWidget> RecipeClass;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UYSRecipeEntryWidget>> RecipeWidgets;

	FDelegateHandle PartsChangedHandle;
	FDelegateHandle CraftChangedHandle;
};
