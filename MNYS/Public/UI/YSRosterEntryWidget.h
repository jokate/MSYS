#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "YSRosterEntryWidget.generated.h"

class UTextBlock;
class UYSRosterScreenWidget;

/** 편성 화면의 캐릭터 카드 한 장. 누르면 화면이 이 캐릭터를 보인다. */
UCLASS(Abstract)
class MNYS_API UYSRosterEntryWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public :
	void Setup(UYSRosterScreenWidget* InScreen, FName InCharacterRow, const FText& DisplayName, bool bUnlocked);
	void SetInRoster(bool bInRoster);
	FName GetCharacterRow() const { return CharacterRow; }

protected :
	virtual void NativeOnClicked() override;

private :
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	// 편성에 들었을 때만 보인다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> RosterMark;

	// 해금 전에만 보인다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> LockMark;

	TWeakObjectPtr<UYSRosterScreenWidget> Screen;
	FName CharacterRow;
};
