#pragma once

#include "CoreMinimal.h"
#include "UI/YSPopupWidget.h"
#include "YSRosterScreenWidget.generated.h"

class AYSRosterPreviewActor;
class UCommonButtonBase;
class UPanelWidget;
class UTextBlock;
class UYSRosterEntryWidget;
class UYSStatRadarWidget;

/** 출격 편성 화면. 카드를 누르면 모델을 보이고, 편성에 넣거나 빼고, 출격한다. */
UCLASS(Abstract)
class MNYS_API UYSRosterScreenWidget : public UYSPopupWidget
{
	GENERATED_BODY()

public :
	UYSRosterScreenWidget(const FObjectInitializer& ObjectInitializer);

	void ShowCharacter(FName CharacterRow);

protected :
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

private :
	void BuildEntries();
	void Refresh();
	void HandleToggleClicked();
	void HandleSortieClicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> EntryPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DescriptionText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UYSStatRadarWidget> StatRadar;

	// 「편성 1 / 3」
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RosterText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> ToggleButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ToggleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCommonButtonBase> SortieButton;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Roster", meta = (DisplayName = "캐릭터 카드 위젯"))
	TSubclassOf<UYSRosterEntryWidget> EntryClass;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Roster", meta = (DisplayName = "넣기 글"))
	FText AddLabel;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Roster", meta = (DisplayName = "빼기 글"))
	FText RemoveLabel;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Roster", meta = (DisplayName = "페이드 시간", ClampMin = "0", Units = "s"))
	float FadeTime = 0.25f;

	TWeakObjectPtr<AYSRosterPreviewActor> Preview;
	FName ShownRow;
	FDelegateHandle ToggleClickedHandle;
	FDelegateHandle SortieClickedHandle;
};
