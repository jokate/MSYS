// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "General/YSEnum.h"
#include "YSAnimInstance.generated.h"

class UCharacterMovementComponent;
class AYSCharacterBase;
UCLASS()
class MNYS_API UYSAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public :
	static UYSAnimInstance* GetAnimInstance(AActor* Owner);
	
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** 이 몽타주를 새로 튼다고 알린다. 앞 재생이 켜 둔 구간 노티파이를 다음 갱신에서 끝내, 새 재생이 시작부터 다시 부르게 한다. */
	void NotifyMontageRestart(UAnimMontage* Montage);
	
public :
	UPROPERTY(BlueprintReadOnly)
	TWeakObjectPtr<AYSCharacterBase> CharacterPtr;

	UPROPERTY(BlueprintReadOnly)
	TWeakObjectPtr<UCharacterMovementComponent> CharMovement;
	
	UPROPERTY(BLueprintReadOnly)
	FVector Acceleration2D;

	UPROPERTY(BlueprintReadOnly)
	FVector Velocity2D;

	UPROPERTY(BlueprintReadOnly)
	FVector Velocity;
	
	UPROPERTY(BlueprintReadOnly)
	FVector LocalVelocity;

	UPROPERTY(BlueprintReadOnly)
	FVector CurrentWorldLocation;

	UPROPERTY(BlueprintReadOnly)
	float DisplacementSinceLastUpdate = 0.f;

	UPROPERTY(BlueprintReadOnly)
	float DisplacementSpeed = 0.f;
	
	UPROPERTY(BlueprintReadOnly)
	float LocalVelocityDirectionAngle = 0.f;

	UPROPERTY(BlueprintReadOnly)
	bool bHasVelocity = false;

	UPROPERTY(BlueprintReadOnly)
	bool bHasAcceleration = false;
	
	UPROPERTY(BlueprintReadOnly)
	bool bIsFalling = false;
	
	UPROPERTY(BlueprintReadOnly)
	EVelocityDirection VelocityDirection;

	UPROPERTY(BlueprintReadWrite)
	float DistanceToTarget = 0.f;

	/** 액터 기준 조준 각도. 에임 오프셋의 Yaw/Pitch 입력으로 쓴다. */
	UPROPERTY(BlueprintReadOnly)
	float AimYaw = 0.f;

	UPROPERTY(BlueprintReadOnly)
	float AimPitch = 0.f;

	/** 크로스헤어 조준 중이면 1 로, 아니면 0 으로 보간된다. 에임 오프셋의 Alpha 로 쓴다. */
	UPROPERTY(BlueprintReadOnly)
	float AimOffsetAlpha = 0.f;

protected :
	UPROPERTY(EditDefaultsOnly, Category = "YS | Aim")
	float AimOffsetAlphaInterpSpeed = 10.f;

private :
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimMontage>> RestartedMontages;

private :
	void EndRestartedNotifyStates();
	void UpdateAimOffset(const AYSCharacterBase* Character, float DeltaSeconds);
};
