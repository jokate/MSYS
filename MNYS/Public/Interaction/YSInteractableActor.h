// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YSInteractableActor.generated.h"

class UYSInteractableComponent;

/** 플레이어가 다가가 누르는 액터의 부모. 닿는 거리 · 조건 · 행동은 상호작용 컴포넌트가 정한다. */
UCLASS(Abstract, Blueprintable)
class MNYS_API AYSInteractableActor : public AActor
{
	GENERATED_BODY()

public :
	AYSInteractableActor();

protected :
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "YS | Interaction", meta = (DisplayName = "상호작용"))
	TObjectPtr<UYSInteractableComponent> Interactable;
};
