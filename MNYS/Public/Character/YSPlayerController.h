// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ScriptInterface.h"
#include "YSPlayerController.generated.h"

class UYSTargetingComponent;
class UYSCameraManageComponent;
class UYSCombatTargetComponent;
class UYSCombatHUDComponent;
class IYSInteractableObject;
class UInputMappingContext;
class UInputAction;
class UYSPopupWidget;
UCLASS()
class MNYS_API AYSPlayerController : public APlayerController
{
	GENERATED_BODY()

public :
	AYSPlayerController(const FObjectInitializer& ObjectInitializer);
	virtual void SetupInputComponent() override;

	/** 편성에 없으면 넣고 있으면 뺀다. 상한을 넘거나 캐릭터 표에 없는 행이면 바꾸지 않는다. */
	void ToggleSortieRosterMember(FName CharacterRow);

	/** 캐릭터 표에 있고, 해금됐고, 편성에 없고, 자리가 남았다. */
	bool CanAddToSortieRoster(FName CharacterRow) const;

	const TArray<FName>& GetSortieRoster() const { return SortieRoster; }

	void OpenPopup(TSubclassOf<UYSPopupWidget> PopupClass, const UInputAction* OpenAction);

	/** 화면을 검게 덮고, 덮인 순간 뷰 타깃을 바꾼 뒤 다시 밝힌다. FadeTime 은 어두워지는 시간이자 밝아지는 시간이다. */
	void FadeToViewTarget(AActor* NewTarget, float FadeTime, FSimpleDelegate OnSwitched = FSimpleDelegate());
	
protected :
	virtual void PlayerTick(float DeltaTime) override;

	void Interact();

	/**
	 * 지금 손이 닿는 대상. 폰과 겹친 대상을 가까운 순으로 낸다.
	 * 첫째가 G 로 실행될 대상이고 안내도 첫째를 쓴다 — 둘이 다른 대상을 가리키면 안 된다.
	 */
	void GetInteractTargets(TArray<TScriptInterface<IYSInteractableObject>>& OutTargets) const;

	// 다시 골라 안내가 바뀌었을 때만 HUD 에 내린다.
	void UpdateInteractPrompt();

	virtual void AddYawInput(float Val) override;
	
public :
	UPROPERTY(EditDefaultsOnly, Category="Input|Input Mappings")
	TObjectPtr<UInputMappingContext> UIInputMappingContext;
	
	UPROPERTY(EditDefaultsOnly, Category="Input|Input Mappings", meta = (DisplayName = "상호작용 입력"))
	TObjectPtr<UInputAction> InteractAction;

	// 누르면 여는 팝업. 팝업을 더하는 데 코드는 필요 없다. 닫기는 팝업 공통이 맡는다 — 열린 동안 게임 입력이 막힌다.
	UPROPERTY(EditDefaultsOnly, Category="Input|Input Mappings", meta = (DisplayName = "팝업 열기 입력"))
	TMap<TObjectPtr<UInputAction>, TSubclassOf<UYSPopupWidget>> PopupActions;

	UPROPERTY(EditDefaultsOnly, Category="YS | Lock On")
	TObjectPtr<UYSCameraManageComponent> LockOnComponent;

	// 폰이 아니라 컨트롤러에 둔다. 스쿼드 태그 교대로 폰이 바뀌어도 인디케이터 인스턴스와 조준 상태가 유지돼야 한다.
	UPROPERTY(EditDefaultsOnly, Category="YS | Comp")
	TObjectPtr<UYSTargetingComponent> TargetingComponent;

	// 공격 대상 선택. 같은 이유로 컨트롤러에 둔다. 락온 카메라는 이것을 구독한다.
	UPROPERTY(EditDefaultsOnly, Category="YS | Comp")
	TObjectPtr<UYSCombatTargetComponent> CombatTargetComponent;

	// 전투 HUD. 같은 이유로 컨트롤러에 둔다.
	UPROPERTY(EditDefaultsOnly, Category="YS | Comp")
	TObjectPtr<UYSCombatHUDComponent> CombatHUDComponent;

protected : 
	UPROPERTY(EditDefaultsOnly)
	float LockOnBreakThreshold = 3.0f; 

private :
	// 본부에서 고른 대원(캐릭터 표 행 이름). 출격 때 런으로 넘기고, 맵이 바뀌면 컨트롤러와 함께 사라진다.
	UPROPERTY()
	TArray<FName> SortieRoster;

	TWeakObjectPtr<const UObject> ShownPromptTarget;
	FText ShownPrompt;
	FText ShownPromptKey;
	FTimerHandle ViewFadeTimerHandle;
};
