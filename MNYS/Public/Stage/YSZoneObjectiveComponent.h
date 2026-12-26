// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "YSZoneObjectiveComponent.generated.h"

struct FYSZoneObjectiveState;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FYSOnZoneObjectiveRestored);

/**
 * 구역을 깨려면 끝내야 하는 일 하나. 구역 레벨에 놓은 액터에 하나 붙이고, 일이 끝나면 Complete 를 부른다.
 * 런에는 붙은 액터의 이름으로 남는다. 거점처럼 플레이 중에 스폰한 액터는 이름이 매번 달라 구역이 세지 않는다.
 * 적에게는 붙이지 않는다. 놓인 적은 구역이 따로 세어 두 번 세어진다.
 */
UCLASS(ClassGroup = "YS", meta = (BlueprintSpawnableComponent))
class MNYS_API UYSZoneObjectiveComponent : public UActorComponent
{
	GENERATED_BODY()

public :
	UYSZoneObjectiveComponent();

	/** 목표를 시작한다. 클리어에 필요한 목표면 플레이어가 구역 안에 들어온 때부터 구역을 깰 때까지 나가지 못한다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Stage")
	void Begin();

	/** 목표를 끝낸다. 두 번 불러도 한 번만 센다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Stage")
	void Complete();

	/** 구역을 나갔다 와도 이어 갈 숫자. 뜻은 목표가 정한다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Stage")
	void SetProgress(int32 Value);

	UFUNCTION(BlueprintPure, Category = "YS | Stage")
	int32 GetProgress() const { return Progress; }

	UFUNCTION(BlueprintPure, Category = "YS | Stage")
	bool IsCompleted() const { return bCompleted; }

	/** 이미 깬 구역에 다시 떴다. 적을 내는 목표는 이때 쉬어야 한다. */
	UFUNCTION(BlueprintPure, Category = "YS | Stage")
	bool IsZoneCleared() const { return bZoneCleared; }

	/** 구역 레벨은 떴지만 지난 상태를 아직 돌려받지 않았다. 구역 밖이면 늘 거짓이다. */
	UFUNCTION(BlueprintPure, Category = "YS | Stage")
	bool IsZoneStatePending() const;

	/** 플레이어가 이 목표가 놓인 구역의 상자 안에 있다. 구역 밖이면 늘 거짓이다. */
	bool IsPlayerInZone() const;

	/** 구역 상자와 내비메시 안으로 당긴 바닥 위치. 구역 레벨의 액터가 아니거나 이미 안이면 그대로다. */
	FVector ClampToZone(const FVector& Ground, float Radius) const;

	bool IsBegun() const { return bBegun; }
	bool IsRequired() const { return bRequired; }
	FName GetObjectiveName() const;

	/** 구역이 떴을 때 게임 모드가 런에 남은 상태를 돌려준다. 완료를 다시 알리지 않는다. */
	void Restore(const FYSZoneObjectiveState& Saved, bool bInZoneCleared);

	// 구역이 떠서 지난 상태를 돌려받은 직후. 구역 밖에 놓은 액터에는 오지 않는다.
	UPROPERTY(BlueprintAssignable, Category = "YS | Stage", meta = (DisplayName = "On Restored"))
	FYSOnZoneObjectiveRestored OnRestored;

private :
	void NotifyChanged() const;

	// 끄면 구역 클리어가 이 목표를 기다리지 않는다.
	UPROPERTY(EditAnywhere, Category = "YS | Stage", meta = (DisplayName = "클리어에 필요"))
	bool bRequired = true;

	int32 Progress = 0;
	bool bBegun = false;
	bool bCompleted = false;
	bool bZoneCleared = false;
};
