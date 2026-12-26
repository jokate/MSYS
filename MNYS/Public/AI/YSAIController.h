// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "YSAIController.generated.h"

class UYSAIPerceptionComponent;
class UStateTreeAIComponent;

UCLASS()
class MNYS_API AYSAIController : public AAIController
{
	GENERATED_BODY()

public:
	static AYSAIController* Get(AActor* InActor);
	AYSAIController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

protected:
	virtual void BeginPlay() override;


public:
	virtual void Tick(float DeltaTime) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual FGenericTeamId GetGenericTeamId() const override;
	void StartLogic() const;
	void StopLogic() const;

	void RememberWaitPoint(const FVector& Point) { WaitPoint = Point; }

	/** 지난 대기 점을 다시 써도 되면 OutPoint 에 담아 true. 점이 지금 타깃 기준 링에서 유지 거리 넘게 벗어났거나 동료 점이 MateSpacing 안이면 false. */
	bool FindKeptWaitPoint(float MateSpacing, FVector& OutPoint) const;

private:
	void ApplySpeciesFlowOverride(const APawn* InPawn) const;

public : 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Perception")
	TObjectPtr<UYSAIPerceptionComponent> MainPerceptionComponent;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | State Tree")
	TObjectPtr<UStateTreeAIComponent> StateTreeComponent;

	// 대기 링 밖으로 이만큼까지는 점을 바꾸지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | WaitPoint", meta = (DisplayName = "대기 점 유지 거리", ClampMin = "0", Units = "cm"))
	float WaitPointKeepDistance = 300.f;

	// 플레이어가 대기 링 안쪽으로 이만큼 더 다가오면 점을 버린다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | WaitPoint", meta = (DisplayName = "대기 점 안쪽 여유", ClampMin = "0", Units = "cm"))
	float WaitPointInnerMargin = 75.f;

private :
	TOptional<FVector> WaitPoint;
};
