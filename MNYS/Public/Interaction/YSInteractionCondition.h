// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "YSInteractionCondition.generated.h"

class AActor;
class AYSPlayerController;

/** 상호작용을 지금 할 수 있나. 상호작용 컴포넌트의 조건 목록에 넣고, 하나라도 거짓이면 누를 수 없다. 새 조건은 이 구조체를 하나 더 만든다. */
USTRUCT()
struct MNYS_API FYSInteractionCondition
{
	GENERATED_BODY()

public :
	virtual ~FYSInteractionCondition() = default;
	virtual bool IsMet(const AYSPlayerController& Controller, const AActor* Target) const { return true; }

	// 조건이 거짓일 때 띄우는 안내. 비우면 안내 자체를 숨긴다.
	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "막혔을 때 안내"))
	FText BlockedPrompt;
};

/** 대상 거점이 놓인 구역의 적을 모두 처치했다. 적이 처음부터 없던 구역도 참이다. 거점 액터에만 쓴다. */
USTRUCT(meta = (DisplayName = "구역 적 전멸"))
struct MNYS_API FYSInteractionCondition_ZoneCleared : public FYSInteractionCondition
{
	GENERATED_BODY()

public :
	virtual bool IsMet(const AYSPlayerController& Controller, const AActor* Target) const override;
};

/** 대상 거점을 아직 처리하지 않았다. 한 번 쓰면 끝나는 거점에 넣는다. */
USTRUCT(meta = (DisplayName = "처리 전 거점"))
struct MNYS_API FYSInteractionCondition_OutpostNotCompleted : public FYSInteractionCondition
{
	GENERATED_BODY()

public :
	virtual bool IsMet(const AYSPlayerController& Controller, const AActor* Target) const override;
};

/** 조종 중인 폰이 적이 남은 구역의 자리 상자 안에 있지 않다. 구역 밖 · 정화한 구역 · 본부는 참이다. 대상은 보지 않는다. */
USTRUCT(meta = (DisplayName = "비전투"))
struct MNYS_API FYSInteractionCondition_OutOfCombat : public FYSInteractionCondition
{
	GENERATED_BODY()

public :
	virtual bool IsMet(const AYSPlayerController& Controller, const AActor* Target) const override;
};

/** 고르지 않은 증강 카드가 있다. 대상은 보지 않는다. */
USTRUCT(meta = (DisplayName = "고를 증강 카드 있음"))
struct MNYS_API FYSInteractionCondition_GrowthPending : public FYSInteractionCondition
{
	GENERATED_BODY()

public :
	virtual bool IsMet(const AYSPlayerController& Controller, const AActor* Target) const override;
};

/** Conditions 중 거짓인 첫 조건. 모두 참이면 nullptr. 상호작용 대상과 팝업이 같이 쓴다. */
MNYS_API const FYSInteractionCondition* FindUnmetInteractionCondition(TConstArrayView<FInstancedStruct> Conditions, const AYSPlayerController& Controller, const AActor* Target);
