// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "InputActionValue.h"
#include "YSCharacterBase.h"
#include "General/YSEnum.h"
#include "YSCharacterPlayer.generated.h"

class UCameraComponent;
class UInputMappingContext;
class USpringArmComponent;
class UYSInputConfig;
class UYSInputStateMachineComponent;

UCLASS()
class MNYS_API AYSCharacterPlayer : public AYSCharacterBase
{
	GENERATED_BODY()

public:
	AYSCharacterPlayer(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	virtual void Tick(float DeltaTime) override;

	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	
	void ProcessInput(FGameplayTag InputTag, EYSInputPhase InputPhase);

	void Look(const FInputActionValue& Value);
	void Move(const FInputActionValue& Value);
	void OnMovementComplete();
	virtual void PossessedBy(AController* NewController) override;
	void SetMovementBlocked(bool bBlocked);

	FORCEINLINE USpringArmComponent* GetCameraBoom()  const { return CameraBoom; }
	FORCEINLINE UCameraComponent*    GetFollowCamera() const { return FollowCamera; }
	FORCEINLINE const UYSInputConfig* GetInputConfig() const { return InputConfig; }
	
private : 
	void ProcessMovementInput(const FVector2D& InputDir);

protected : 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Camera, meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Camera, meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = InputControl)
	TObjectPtr<UYSInputStateMachineComponent> InputStateMachineComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = InputControl)
	TObjectPtr<UYSInputConfig> InputConfig;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = InputControl)
	TObjectPtr<UInputMappingContext> PlayerInputMappingContext;
	
private :
	UPROPERTY()
	TSet<FGameplayTag> LastDirectionTags;
};

