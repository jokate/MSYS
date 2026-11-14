// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "General/YSStruct.h"
#include "UObject/Object.h"
#include "YSPlaybackAction.generated.h"

class UYSGameplayAbility;

UCLASS(Abstract, EditInlineNew, DefaultToInstanced, CollapseCategories)
class MNYS_API UYSPlaybackAction : public UObject
{
	GENERATED_BODY()

public :
	virtual void Execute(const TSharedPtr<FYSPlaybackContext>& Context) const {}

	/** 경로를 고를 때 조건과 함께 본다. 거짓이면 그 경로를 건너뛴다. 아무것도 바꾸지 않는다. */
	virtual bool CanExecute(const TSharedPtr<FYSPlaybackContext>& Context) const { return true; }
};

// 판정 순서를 바꾸지 않고 켜진 어빌리티의 경로에서 다른 어빌리티로 넘긴다. 넘길 수 없으면 경로가 통과하지 않는다.
UCLASS(DisplayName = "다른 어빌리티로 넘기기")
class MNYS_API UYSPlaybackAction_HandOffAbility : public UYSPlaybackAction
{
	GENERATED_BODY()

public :
	virtual bool CanExecute(const TSharedPtr<FYSPlaybackContext>& Context) const override;
	virtual void Execute(const TSharedPtr<FYSPlaybackContext>& Context) const override;

public :
	UPROPERTY(EditAnywhere, Category = "YS | HandOff", meta = (DisplayName = "넘길 어빌리티"))
	TSubclassOf<UYSGameplayAbility> AbilityClass;
};

UCLASS(DisplayName = "게임플레이 이벤트 발행")
class MNYS_API UYSPlaybackAction_SendGameplayEvent : public UYSPlaybackAction
{
	GENERATED_BODY()

public :
	virtual void Execute(const TSharedPtr<FYSPlaybackContext>& Context) const override;

public :
	UPROPERTY(EditAnywhere, Category = "YS | Event", meta = (DisplayName = "발행할 이벤트"))
	FGameplayEventSendData EventData;
};

UCLASS(DisplayName = "타겟: 첫 히트 대상")
class MNYS_API UYSPlaybackAction_FirstHitTarget : public UYSPlaybackAction
{
	GENERATED_BODY()

public :
	virtual void Execute(const TSharedPtr<FYSPlaybackContext>& Context) const override;
};

UCLASS(DisplayName = "타겟: 저스트 회피 공격자")
class MNYS_API UYSPlaybackAction_JustAvoidTarget : public UYSPlaybackAction
{
	GENERATED_BODY()

public :
	virtual void Execute(const TSharedPtr<FYSPlaybackContext>& Context) const override;
};

// 공격 시점에 전투 타겟을 다시 평가해 컨텍스트 타겟으로 쓴다. 후보가 없으면 비운다 — 회전 · 워프 보정을 하지 않는다.
UCLASS(DisplayName = "타겟: 현재 전투 타겟")
class MNYS_API UYSPlaybackAction_CombatTarget : public UYSPlaybackAction
{
	GENERATED_BODY()

public :
	virtual void Execute(const TSharedPtr<FYSPlaybackContext>& Context) const override;
};

UCLASS(DisplayName = "버프 해제")
class MNYS_API UYSPlaybackAction_ReleaseBuff : public UYSPlaybackAction
{
	GENERATED_BODY()

public :
	virtual void Execute(const TSharedPtr<FYSPlaybackContext>& Context) const override;

public :
	UPROPERTY(EditAnywhere, Category = "YS | ReleaseBuff")
	FGameplayTagContainer BuffTags;
};