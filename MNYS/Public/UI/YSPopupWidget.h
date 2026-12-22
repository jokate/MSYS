#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "StructUtils/InstancedStruct.h"
#include "YSPopupWidget.generated.h"

class AYSPlayerController;
class IInputProcessor;
class UInputAction;
struct FYSInteractionCondition;

/** 팝업 스택에 쌓이는 창의 공통. 뒤로 가기 · 닫기 키 · 메뉴 입력 · 멈춤 값을 갖는다. 창의 내용은 파생이 맡는다. */
UCLASS(Abstract)
class MNYS_API UYSPopupWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public :
	UYSPopupWidget(const FObjectInitializer& ObjectInitializer);

	bool PausesGame() const { return bPauseGame; }

	/** 여는 조건 중 거짓인 첫 조건. 모두 참이면 nullptr. 열기 전이라 클래스 기본 객체에서 부른다. */
	const FYSInteractionCondition* FindUnmetOpenCondition(const AYSPlayerController& Controller) const;

	/** 스택에 올라가기 전에 부른다. OpenAction 은 이 팝업을 연 입력이다. */
	virtual void PrepareToOpen(const UInputAction* OpenAction) {}

	/** 열린 동안 GetShortcutActions 의 키를 눌렀을 때. 기본은 닫는다. */
	virtual void HandleShortcut(const UInputAction* Action) { DeactivateWidget(); }

protected :
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeDestruct() override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

	/** 열린 동안 Slate 보다 먼저 받을 액션. 빈 액션은 건너뛴다. */
	virtual void GetShortcutActions(TArray<const UInputAction*>& OutActions) const { OutActions.Add(CloseAction); }

	// 여는 키와 같은 액션을 넣으면 한 키로 열고 닫는다. 열린 동안은 게임 입력이 막혀 컨트롤러가 받지 못한다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Popup", meta = (DisplayName = "닫기"))
	TObjectPtr<UInputAction> CloseAction;

	// 맨 위에 보이는 동안 게임을 멈춘다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Popup", meta = (DisplayName = "열면 멈춤"))
	bool bPauseGame = true;

	// 모두 참이어야 열린다. 비우면 언제든 연다. 상호작용 조건을 같이 쓴다 — 대상은 없다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Popup", meta = (DisplayName = "여는 조건", BaseStruct = "/Script/MNYS.YSInteractionCondition", ExcludeBaseStruct))
	TArray<FInstancedStruct> OpenConditions;

private :
	// 단축키는 Slate 입력 전처리기로 받는다. Tab 은 Slate 가 포커스 이동으로 먼저 가져가 UI 액션 바인딩까지 오지 않는다.
	void StartShortcutKeyProcessor();
	void StopShortcutKeyProcessor();

	TSharedPtr<IInputProcessor> ShortcutKeyProcessor;
};
