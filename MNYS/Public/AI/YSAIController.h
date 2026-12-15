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

private:
	void ApplySpeciesFlowOverride(const APawn* InPawn) const;

public : 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Perception")
	TObjectPtr<UYSAIPerceptionComponent> MainPerceptionComponent;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | State Tree")
	TObjectPtr<UStateTreeAIComponent> StateTreeComponent;
};
