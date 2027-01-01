// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <General/YSMacros.h>

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "General/YSEnum.h"
#include "YSCharacterMovementComponent.generated.h"

class UAnimMontage;
class UCurveFloat;
class UYSCombatProfile;
class UYSCombatTargetComponent;
struct FYSTurnBand;
struct FYSTurnSourceRule;


UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MNYS_API UYSCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UYSCharacterMovementComponent();
	static UYSCharacterMovementComponent* Get(AActor* InActor);

protected:
	virtual void BeginPlay() override;

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;

	virtual bool HandlePendingLaunch() override;
	
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	/** 요청자가 하나라도 남아 있으면 중력 0. 마지막 요청자가 풀면 끄기 전 값으로 돌린다. */
	void SuspendGravity(const UObject* Requester);
	void ResumeGravity(const UObject* Requester);

	/** 요청자가 하나라도 남아 있으면 캡슐이 Pawn 채널을 무시한다. 마지막 요청자가 풀 때 다른 캐릭터 캡슐과 겹쳐 있으면 겹침이 풀릴 때까지 무시를 이어 간다. */
	void BeginPawnPassThrough(const UObject* Requester);
	void EndPawnPassThrough(const UObject* Requester);

	/** 요청자가 하나라도 남아 있으면 걷는 동안에도 몸이 이동 방향 대신 전투 타겟을 본다. 타겟이 없으면 카메라 방향을 본다. */
	void BeginFaceCombatTarget(const UObject* Requester);
	void EndFaceCombatTarget(const UObject* Requester);

	void SetMovementBlocked(bool bBlocked) 
	{ 
		if (bBlocked)
		{
			++MovementBlockSemaphore;
		}
		else
		{
			--MovementBlockSemaphore;
			if (MovementBlockSemaphore < 0)
			{
				UE_LOG(LogTemp, Warning, TEXT("MovementBlockSemaphore is negative! Check SetMovementBlocked calls."));
				MovementBlockSemaphore = 0;
			}
		}
	}

	bool IsMovementBlocked() const { return MovementBlockSemaphore > 0; }
	
	YS_ACCESSOR(FVector, LocalSpaceVelocity);
	YS_GETTER(FVector, LocalSpaceLastInputDirection);
	void RecordInputDirection(const FVector& WorldDirection);

	/** 마지막 입력 방향 (월드, 수평). 누르고 있으면 누른 방향 그대로, 뗐으면 몸 기준으로 남은 방향이다. */
	FVector GetLastInputDirection() const;

	/** 몸 yaw 를 목표로 돌린다 (모든 회전이 여기로 온다). 출처 규칙과 막힘은 플레이어의 전투 타겟 컴포넌트에 묻는다. 규칙이 없으면 즉시 돌고, 마감이 있을 때만 AttackTurnDuration 에 걸쳐 돈다.
	    FinishWithin 이 0 이상이면 그 시간(초) 안에 다 돈다. 모자라면 한 번에 돈다. */
	void RequestFaceYaw(float TargetYaw, EYSFaceYawSource Source, float FinishWithin = -1.f);

	bool IsTurning() const { return bInterpTurning || ActiveTurnMontage.IsValid(); }

	/** 공격 몽타주가 멈출 때 부른다. 출처별 회전 규칙이 없는 몸(몬스터)이 공격 시작 회전을 하던 중이면 그 자리에서 멈춘다. */
	void StopAttackTurn();

	void SetAttackTurnDuration(float InDuration) { AttackTurnDuration = InDuration; }

protected :
	virtual void PhysicsRotation(float DeltaTime) override;

private :
	const UYSCombatTargetComponent* ResolveCombatTarget() const;
	bool IsTurnBlocked() const;
	bool IsMovingForTurn() const;

	void StartTurn(const UYSCombatProfile& Profile, const FYSTurnSourceRule& Rule, float TargetYaw, EYSFaceYawSource Source, float FinishWithin);
	bool TryPlayTurnMontage(const UYSCombatProfile& Profile, const FYSTurnBand& Band, float DeltaYaw, float TargetYaw);
	/** 지금 방향에서 목표까지 보간을 건다. 마감까지 남은 시간이 모자라면 한 번에 돈다. */
	void BeginInterpTurn(float TargetYaw, float Duration, float FinishWithin, UCurveFloat* Curve);
	void TickTurn(float DeltaTime);
	void CancelTurn();
	void SetFaceYaw(float Yaw);
	bool TickFaceCombatTarget(float DeltaTime);
	bool ShouldAlwaysFaceTarget(const UYSCombatTargetComponent& CombatTarget) const;
	void DeferTurn(float TargetYaw, EYSFaceYawSource Source);
	void KeepInterruptedTurn(EYSFaceYawSource Source);
	void HandleTurnMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	bool IsOverlappingPawnCapsule() const;
	void RestorePawnResponse();

	struct FPendingFaceYaw
	{
		float Yaw = 0.f;
		EYSFaceYawSource Source = EYSFaceYawSource::TargetSwitch;
	};

	// 막혀 있는 동안 들어온 마지막 요청 1칸.
	TOptional<FPendingFaceYaw> PendingFaceYaw;

	float ResolvePendingYaw(const FPendingFaceYaw& Pending) const;

	bool bInterpTurning = false;
	float TurnStartYaw = 0.f;
	float TurnDeltaYaw = 0.f;
	float TurnElapsed = 0.f;
	float TurnDuration = 0.f;

	// 진행 중인 턴의 목표 · 출처 · 규칙. 막혀서 끊기면 이 값으로 다시 대기한다.
	float TurnTargetYaw = 0.f;
	EYSFaceYawSource TurnSource = EYSFaceYawSource::TargetSwitch;
	bool bTurnRespectsBlock = false;

	UPROPERTY()
	TObjectPtr<UCurveFloat> TurnCurve;

	TWeakObjectPtr<UAnimMontage> ActiveTurnMontage;
	FName ActiveTurnWarpTargetName;

protected :
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	FVector LocalSpaceVelocity = FVector::ZeroVector;

	// 마지막 비-Zero 입력 방향 (로컬 스페이스, 정규화). 입력이 없어도 직전 값 유지.
	FVector LocalSpaceLastInputDirection = FVector::ForwardVector;

	FVector LastInputWorldDirection = FVector::ZeroVector;
	uint64 LastInputFrame = 0;
	
	// 낙하하는 동안 거는 입력 상태. 이동이 만드는 상태라 이 컴포넌트가 걸고 뗀다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Input", meta = (DisplayName = "낙하 입력 상태", GetOptions = "MNYS.YSDeveloperSettings.GetInputStateOptions"))
	FName FallingInputState = TEXT("Falling");

	// 출처별 회전 규칙이 없는 몸(몬스터)이 공격을 시작할 때 이 시간에 걸쳐 타깃 쪽으로 돈다. 판정이 먼저 열리면 그 전에 끝낸다. 0 이면 한 번에 돈다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Turn", meta = (DisplayName = "공격 시작 회전 시간 (초)", ClampMin = "0"))
	float AttackTurnDuration = 0.f;

private :
	int32 MovementBlockSemaphore = 0;

	TArray<TWeakObjectPtr<const UObject>> GravitySuspenders;
	float SuspendedGravityScale = 1.f;

	TArray<TWeakObjectPtr<const UObject>> PawnPassThroughRequesters;
	// 통과를 켜기 전 응답. 값이 있으면 통과 중(복원 대기 포함)이다.
	TOptional<TEnumAsByte<ECollisionResponse>> SavedPawnResponse;
	bool bPawnRestorePending = false;

	TArray<TWeakObjectPtr<const UObject>> FaceCombatTargetRequesters;

	FActiveGameplayEffectHandle FallingStateHandle;
};
