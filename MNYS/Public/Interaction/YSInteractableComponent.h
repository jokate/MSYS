// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "Interface/YSInteractableObject.h"
#include "StructUtils/InstancedStruct.h"
#include "YSInteractableComponent.generated.h"

class AYSPlayerController;
class UNiagaraSystem;
class UStaticMesh;

/**
 * 플레이어가 다가가 누르는 대상. 구의 반경이 닿는 거리이고, 무엇을 할지는 행동 칸이, 지금 할 수 있는지는 조건 목록이 정한다.
 * 행동 칸은 이 대상만의 값이다. 아이템 줍기처럼 남은 상태가 있는 행동은 그 상태를 행동 칸 안에 든다.
 */
UCLASS(ClassGroup = "YS", meta = (BlueprintSpawnableComponent))
class MNYS_API UYSInteractableComponent : public USphereComponent, public IYSInteractableObject
{
	GENERATED_BODY()

public :
	UYSInteractableComponent();

	virtual bool CanInteract(const AYSPlayerController& Controller) const override;

	/** 행동이 상태에 맞게 고른다. 거짓인 조건이 있으면 그 조건의 막혔을 때 안내다. */
	virtual FText GetPrompt(const AYSPlayerController& Controller) const override;

	virtual bool Interact(AYSPlayerController& Controller) override;

	/** 행동이 함께 하기를 원하면 그 행동의 구조체 종류. 같은 종류 행동을 가진 대상끼리 함께 한다. */
	virtual const UScriptStruct* GetBatchKey() const override;

	virtual FVector GetInteractLocation() const override { return GetComponentLocation(); }

private :
	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "프롬프트"))
	FText Prompt;

	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "행동", BaseStruct = "/Script/MNYS.YSInteractionAction", ExcludeBaseStruct))
	FInstancedStruct Action;

	// 모두 참이어야 누를 수 있다. 비우면 언제든 누른다.
	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "조건", BaseStruct = "/Script/MNYS.YSInteractionCondition", ExcludeBaseStruct))
	TArray<FInstancedStruct> Conditions;

	// 행동이 해낸 뒤 바꿀 메시 컴포넌트. 컴포넌트 태그로 찾는다. 비우거나 못 찾으면 메시를 바꾸지 않는다.
	UPROPERTY(EditAnywhere, Category = "YS | Interaction | 한 뒤 연출", meta = (DisplayName = "바꿀 메시의 컴포넌트 태그"))
	FName ExecutedMeshTag;

	UPROPERTY(EditAnywhere, Category = "YS | Interaction | 한 뒤 연출", meta = (DisplayName = "한 뒤 메시"))
	TObjectPtr<UStaticMesh> ExecutedMesh;

	UPROPERTY(EditAnywhere, Category = "YS | Interaction | 한 뒤 연출", meta = (DisplayName = "한 뒤 이펙트"))
	TObjectPtr<UNiagaraSystem> ExecutedEffect;

	UPROPERTY(EditAnywhere, Category = "YS | Interaction | 한 뒤 연출", meta = (DisplayName = "이펙트 위치", ToolTip = "대상 루트 기준."))
	FVector ExecutedEffectOffset = FVector::ZeroVector;

	/** 거짓인 첫 조건. 모두 참이면 nullptr. */
	const struct FYSInteractionCondition* FindUnmetCondition(const AYSPlayerController& Controller) const;

	/** 「한 뒤 메시」 · 「한 뒤 이펙트」를 튼다. 빈 칸은 건너뛴다. */
	void PlayExecutedFeedback() const;
};
