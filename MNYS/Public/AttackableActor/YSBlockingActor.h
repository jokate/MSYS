// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YSBlockingActor.generated.h"

class UStaticMeshComponent;

/** 주인에게 붙어 정면 호 안에서 오는 피해를 막는 액터. 방패 · 결계처럼 막는 것은 BP 자식으로 모양과 각만 바꾼다. */
UCLASS()
class MNYS_API AYSBlockingActor : public AActor
{
	GENERATED_BODY()

public:
	AYSBlockingActor();

	// From 에서 오는 피해를 막는가. 막는 쪽은 이 액터의 정면이다.
	bool BlocksFrom(const FVector& From) const;

	// Target 에 붙은 막는 액터 가운데 From 을 막는 첫 액터.
	static AYSBlockingActor* FindBlocker(const AActor* Target, const FVector& From);

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "YS | Block")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Block", meta = (DisplayName = "막는 정면 각 (도)", ClampMin = "0", ClampMax = "360"))
	float BlockAngle = 120.f;
};
