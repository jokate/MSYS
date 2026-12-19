// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "StructUtils/InstancedStruct.h"
#include "YSInteractableComponent.generated.h"

class AYSPlayerController;

/** 플레이어가 다가가 누르는 대상. 구의 반경이 닿는 거리이고, 무엇을 할지는 행동 칸이, 지금 할 수 있는지는 조건 목록이 정한다. */
UCLASS(ClassGroup = "YS", meta = (BlueprintSpawnableComponent))
class MNYS_API UYSInteractableComponent : public USphereComponent
{
	GENERATED_BODY()

public :
	UYSInteractableComponent();

	void Interact(AYSPlayerController& Controller) const;

	/** 지금 누르면 할 일의 안내. 행동이 상태에 맞게 고른다. 거짓인 조건이 있으면 그 조건의 막혔을 때 안내다. */
	FText GetPrompt(const AYSPlayerController& Controller) const;

private :
	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "프롬프트"))
	FText Prompt;

	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "행동", BaseStruct = "/Script/MNYS.YSInteractionAction", ExcludeBaseStruct))
	FInstancedStruct Action;

	// 모두 참이어야 누를 수 있다. 비우면 언제든 누른다.
	UPROPERTY(EditAnywhere, Category = "YS | Interaction", meta = (DisplayName = "조건", BaseStruct = "/Script/MNYS.YSInteractionCondition", ExcludeBaseStruct))
	TArray<FInstancedStruct> Conditions;

	/** 거짓인 첫 조건. 모두 참이면 nullptr. */
	const struct FYSInteractionCondition* FindUnmetCondition(const AYSPlayerController& Controller) const;
};
