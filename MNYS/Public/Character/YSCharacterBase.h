// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GenericTeamAgentInterface.h"
#include "YSBattleActor.h"
#include "Data/YSDataStruct.h"
#include "GameFramework/Character.h"
#include "YSCharacterBase.generated.h"

class UYSCharacterMovementComponent;
class UYSMotionWarpingComponent;
class UYSAbilitySystemComponent;
class UCameraComponent;
class USpringArmComponent;
class UYSTaggedMontageAsset;

UCLASS()
class MNYS_API AYSCharacterBase : public ACharacter, public IAbilitySystemInterface, public IGenericTeamAgentInterface, public IYSBattleActor
{
	GENERATED_BODY()

public:
	AYSCharacterBase(const FObjectInitializer& ObjectInitializer);
	virtual float GetHpRatio() const override;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PostInitializeComponents() override;
	virtual bool IsDead() const override;
public:
	virtual void Tick(float DeltaTime) override;

	virtual UYSCharacterMovementComponent* GetYSCharacterMovement();

	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	virtual void SetGenericTeamId(const FGenericTeamId& TeamID) override;
	virtual FGenericTeamId GetGenericTeamId() const override { return GenericTeamId; }
	
	const FYSCharacterInfo* GetCharacterInfo() const;

	// Hp 가 0 이 된 프레임에 Event.OnDead 보다 먼저 불린다. 사망 이후 멈출 것을 여기서 멈춘다.
	virtual void HandleDeath();

protected:
	// 0 이면 지우지 않는다. 사망 몽타주와 상관없이 이 시간이 지나면 지운다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Combat", meta = (DisplayName = "시체 제거 시간", ClampMin = "0.0", Units = "s"))
	float CorpseLifeTime = 0.f;

private:
	void RemoveCorpse();

	FTimerHandle CorpseTimerHandle;

public :
	UPROPERTY(BlueprintReadWrite, Category = "MotionWarping", EditDefaultsOnly )
	TObjectPtr<UYSMotionWarpingComponent> MotionWarpingComponent;

	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "AbilitySystemComponent")
	TObjectPtr<UYSAbilitySystemComponent> AbilitySystemComponent;
	
	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "Weapon")
	TObjectPtr<USkeletalMeshComponent> WeaponMeshComponent;
	
	UPROPERTY(BlueprintReadOnly, EditDefaultsOnly, Category = "AnimationAsset")
	TObjectPtr<UYSTaggedMontageAsset> TaggedMontageAsset;
	
	UPROPERTY(EditDefaultsOnly, meta = (RowType = "/Script/MNYS.YSCharacterInfo"))
	FDataTableRowHandle CharacterInfo;
	
	UPROPERTY()
	FGenericTeamId GenericTeamId;
};
