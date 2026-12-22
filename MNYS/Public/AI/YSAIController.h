// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "YSAIController.generated.h"

class UYSAIPerceptionComponent;
class UStateTreeAIComponent;

USTRUCT()
struct MNYS_API FYSWaitPointMemory
{
	GENERATED_BODY()

	FVector Point = FVector::ZeroVector;
	// 점을 고를 때 타깃 위치. 타깃이 여기서 멀어지면 다시 고른다.
	FVector Anchor = FVector::ZeroVector;
	bool bValid = false;
};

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

	/** 판단 흐름이 대기 점에 닿았는지. 대기 점이 없는 흐름은 바꾸지 않으므로 늘 도착으로 본다. */
	void SetArrived(bool bInArrived) { bArrived = bInArrived; }
	bool IsArrived() const { return bArrived; }

	/** 지난 점을 다시 알린 것이면 타깃 위치를 새로 적지 않는다. 적으면 타깃이 조금씩 멀어질 때 영영 다시 고르지 않는다. */
	void RememberWaitPoint(const FVector& Point);

	/** 지난 대기 점을 다시 써도 되면 OutPoint 에 담아 true. 타깃이 유지 거리 넘게 움직였거나 동료 점이 가까우면 false. */
	bool FindKeptWaitPoint(FVector& OutPoint) const;

private:
	void ApplySpeciesFlowOverride(const APawn* InPawn) const;

public : 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Perception")
	TObjectPtr<UYSAIPerceptionComponent> MainPerceptionComponent;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | State Tree")
	TObjectPtr<UStateTreeAIComponent> StateTreeComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | WaitPoint", meta = (DisplayName = "대기 점 유지 거리", ClampMin = "0", Units = "cm"))
	float WaitPointKeepDistance = 300.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | WaitPoint", meta = (DisplayName = "대기 점 동료 간격", ClampMin = "0", Units = "cm"))
	float WaitPointMateSpacing = 150.f;

private :
	FYSWaitPointMemory WaitPointMemory;
	bool bArrived = true;
};
