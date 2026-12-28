#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "YSMaterialTextWidget.generated.h"

class UTextBlock;
class UYSInventorySubsystem;

/** 「보급품 120 · 쇠 4 · 천 2」. 가진 런 재화와 재료를 스스로 읽는다. 장비 탭과 제작 탭에 같이 놓는다. */
UCLASS(Abstract)
class MNYS_API UYSMaterialTextWidget : public UUserWidget
{
	GENERATED_BODY()

protected :
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private :
	UYSInventorySubsystem* GetInventory() const;
	void Refresh();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MaterialText;

	FDelegateHandle InventoryChangedHandle;
};
