// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Character/Components/YSCameraManageComponent.h"
#include "General/YSStruct.h"
#include "UObject/Object.h"
#include "YSPlaybackAction.generated.h"

class UGameplayEffect;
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

// 버프 해제의 짝이다. 지속 시간이 끝나거나 버프 해제가 지울 때까지 남는다.
UCLASS(DisplayName = "GE 적용")
class MNYS_API UYSPlaybackAction_ApplyEffect : public UYSPlaybackAction
{
	GENERATED_BODY()

public :
	virtual void Execute(const TSharedPtr<FYSPlaybackContext>& Context) const override;

public :
	UPROPERTY(EditAnywhere, Category = "YS | ApplyEffect", meta = (DisplayName = "걸 GE"))
	TSubclassOf<UGameplayEffect> Effect;
};

// 주인을 위로 띄운다. 위 속도를 덮어쓰므로 떨어지던 중이면 다시 올라간다.
UCLASS(DisplayName = "띄우기")
class MNYS_API UYSPlaybackAction_Launch : public UYSPlaybackAction
{
	GENERATED_BODY()

public :
	virtual void Execute(const TSharedPtr<FYSPlaybackContext>& Context) const override;

public :
	UPROPERTY(EditAnywhere, Category = "YS | Launch", meta = (DisplayName = "위 속도 (cm/s)", ClampMin = "0"))
	float LiftSpeed = 400.f;
};

// 타겟 자리에 기준점을 고정한다. 타겟이 없으면 주인 앞이다.
UCLASS(DisplayName = "기준점 고정")
class MNYS_API UYSPlaybackAction_SetAnchor : public UYSPlaybackAction
{
	GENERATED_BODY()

public :
	virtual void Execute(const TSharedPtr<FYSPlaybackContext>& Context) const override;

public :
	UPROPERTY(EditAnywhere, Category = "YS | Anchor", meta = (DisplayName = "타겟까지 상한 (cm)", ClampMin = "0"))
	float MaxDistance = 800.f;

	UPROPERTY(EditAnywhere, Category = "YS | Anchor", meta = (DisplayName = "타겟이 없을 때 앞 거리 (cm)", ClampMin = "0"))
	float NoTargetDistance = 500.f;
};

// 어빌리티가 끝나면 스스로 뺀다.
UCLASS(DisplayName = "카메라 모드")
class MNYS_API UYSPlaybackAction_CameraMode : public UYSPlaybackAction
{
	GENERATED_BODY()

public :
	virtual void Execute(const TSharedPtr<FYSPlaybackContext>& Context) const override;

public :
	UPROPERTY(EditAnywhere, Category = "YS | Camera", meta = (DisplayName = "카메라 설정"))
	FYSCameraEffectParams Params;

	UPROPERTY(EditAnywhere, Category = "YS | Camera", meta = (DisplayName = "우선순위"))
	EYSCameraModePriority Priority = EYSCameraModePriority::Cinematic;
};
