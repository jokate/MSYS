// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Components/YSCharacterMovementComponent.h"

#include "YSAbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/YSCharacterBase.h"
#include "Character/YSPlayerController.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Components/CapsuleComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Data/YSCombatProfile.h"
#include "Data/YSTransformPolicy.h"
#include "General/YSGameplayTag.h"
#include "Input/StateMachine/YSInputStateMachineComponent.h"
#include "MotionWarp/UYSMotionWarpingComponent.h"

namespace
{
	// 판정이 열리기 이만큼 전에 회전을 끝낸다.
	constexpr float TurnHitLeadTime = 0.03f;

	// 마감까지 남은 시간이 이보다 짧으면 보간하지 않고 한 번에 돈다.
	constexpr float TurnMinInterpDuration = 0.05f;

	// 타겟 없이 쏠 때 카메라 방향으로 다 도는 마감. 마감을 넘겨야 턴 몽타주가 공격 몽타주를 끊지 않는다.
	constexpr float AimTurnDeadline = 0.12f;
}

UYSCharacterMovementComponent::UYSCharacterMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

}

UYSCharacterMovementComponent* UYSCharacterMovementComponent::Get(AActor* InActor)
{
	AYSCharacterBase* CharBase = Cast<AYSCharacterBase>(InActor);

	if ( IsValid(CharBase) == false )
		return nullptr;

	return CharBase->GetYSCharacterMovement();
}


void UYSCharacterMovementComponent::BeginPlay()
{
	Super::BeginPlay();

	
}

void UYSCharacterMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                                  FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const FTransform& OwnerTransform = UpdatedComponent->GetComponentTransform();

	LocalSpaceVelocity = Velocity.IsNearlyZero()
		? FVector::ZeroVector
		: OwnerTransform.InverseTransformVectorNoScale(Velocity);

	// 애님 루트 모션 중엔 엔진이 PhysicsRotation 을 부르지 않는다. 어빌리티 중에도 보간이 돌도록 Tick 에서 민다.
	TickTurn(DeltaTime);

	if ( PendingFaceYaw.IsSet() && IsTurning() == false && IsTurnBlocked() == false )
	{
		const FPendingFaceYaw Pending = PendingFaceYaw.GetValue();
		PendingFaceYaw.Reset();
		RequestFaceYaw(ResolvePendingYaw(Pending), Pending.Source);
	}

	if ( bPawnRestorePending && IsOverlappingPawnCapsule() == false )
	{
		RestorePawnResponse();
	}
}

void UYSCharacterMovementComponent::RecordInputDirection(const FVector& WorldDirection)
{
	if ( IsValid(UpdatedComponent) == false || WorldDirection.IsNearlyZero() )
	{
		return;
	}

	LocalSpaceLastInputDirection = UpdatedComponent->GetComponentTransform().InverseTransformVectorNoScale(WorldDirection).GetSafeNormal();
	LastInputWorldDirection = WorldDirection;
	LastInputFrame = GFrameCounter;
}

FVector UYSCharacterMovementComponent::GetLastInputDirection() const
{
	if ( IsValid(UpdatedComponent) == false )
	{
		return FVector::ZeroVector;
	}

	// 몸은 한 틱에 수십 도까지 돈다. 누르고 있는 방향을 로컬에서 되돌리면 그만큼 틀어진다.
	const bool bHeld = LastInputFrame > 0 && GFrameCounter - LastInputFrame <= 1;
	const FVector Direction = bHeld ? LastInputWorldDirection
		: UpdatedComponent->GetComponentTransform().TransformVectorNoScale(LocalSpaceLastInputDirection);

	return Direction.GetSafeNormal2D();
}

void UYSCharacterMovementComponent::PhysicsRotation(float DeltaTime)
{
	// 보간 턴이 몸 yaw 를 쥐고 있다. orient-to-movement 가 끼면 매 틱 되돌린다.
	if ( bInterpTurning )
	{
		return;
	}

	if ( TickFaceCombatTarget(DeltaTime) )
	{
		return;
	}

	Super::PhysicsRotation(DeltaTime);
}

void UYSCharacterMovementComponent::BeginFaceCombatTarget(const UObject* Requester)
{
	FaceCombatTargetRequesters.AddUnique(TWeakObjectPtr<const UObject>(Requester));

	const UYSCombatTargetComponent* CombatTarget = ResolveCombatTarget();

	// 타겟이 있으면 공격 노드가 이미 그쪽으로 돌린다. 없을 때만 첫 발 전에 카메라 방향으로 돌린다.
	if ( IsValid(CombatTarget) && IsValid(CombatTarget->GetCurrentTarget()) == false )
	{
		RequestFaceYaw(CharacterOwner->GetControlRotation().Yaw, EYSFaceYawSource::AttackStart, AimTurnDeadline);
	}
}

void UYSCharacterMovementComponent::EndFaceCombatTarget(const UObject* Requester)
{
	FaceCombatTargetRequesters.Remove(TWeakObjectPtr<const UObject>(Requester));
}

bool UYSCharacterMovementComponent::TickFaceCombatTarget(float DeltaTime)
{
	const UYSCombatTargetComponent* CombatTarget = ResolveCombatTarget();

	if ( IsValid(CombatTarget) == false )
	{
		return false;
	}

	if ( FaceCombatTargetRequesters.Num() == 0 && ShouldAlwaysFaceTarget(*CombatTarget) == false )
	{
		return false;
	}

	float DesiredYaw = CharacterOwner->GetControlRotation().Yaw;

	if ( const AActor* Target = CombatTarget->GetCurrentTarget() )
	{
		const FVector ToTarget = ( Target->GetActorLocation() - UpdatedComponent->GetComponentLocation() ).GetSafeNormal2D();

		if ( ToTarget.IsNearlyZero() )
		{
			return false;
		}

		DesiredYaw = ToTarget.Rotation().Yaw;
	}

	const float CurrentYaw = UpdatedComponent->GetComponentRotation().Yaw;
	SetFaceYaw(FMath::FixedTurn(CurrentYaw, DesiredYaw, GetDeltaRotation(DeltaTime).Yaw));
	return true;
}

bool UYSCharacterMovementComponent::ShouldAlwaysFaceTarget(const UYSCombatTargetComponent& CombatTarget) const
{
	const UYSCombatProfile* Profile = CombatTarget.GetActiveProfile();

	if ( IsValid(Profile) == false || Profile->bAlwaysFaceTarget == false )
	{
		return false;
	}

	// 공격 · 회피 중 회전은 그쪽 노티파이와 루트 모션이 정한다.
	return IsValid(CombatTarget.GetCurrentTarget()) && IsTurnBlocked() == false;
}

void UYSCharacterMovementComponent::SuspendGravity(const UObject* Requester)
{
	if ( GravitySuspenders.Contains(TWeakObjectPtr<const UObject>(Requester)) )
	{
		return;
	}

	if ( GravitySuspenders.Num() == 0 )
	{
		SuspendedGravityScale = GravityScale;
		GravityScale = 0.f;
	}

	GravitySuspenders.Add(TWeakObjectPtr<const UObject>(Requester));
}

void UYSCharacterMovementComponent::ResumeGravity(const UObject* Requester)
{
	if ( GravitySuspenders.Remove(TWeakObjectPtr<const UObject>(Requester)) == 0 )
	{
		return;
	}

	if ( GravitySuspenders.Num() == 0 )
	{
		GravityScale = SuspendedGravityScale;
	}
}

void UYSCharacterMovementComponent::BeginPawnPassThrough(const UObject* Requester)
{
	if ( IsValid(UpdatedPrimitive) == false || PawnPassThroughRequesters.Contains(TWeakObjectPtr<const UObject>(Requester)) )
	{
		return;
	}

	PawnPassThroughRequesters.Add(TWeakObjectPtr<const UObject>(Requester));
	bPawnRestorePending = false;

	if ( SavedPawnResponse.IsSet() )
	{
		return;
	}

	SavedPawnResponse = UpdatedPrimitive->GetCollisionResponseToChannel(ECC_Pawn);
	UpdatedPrimitive->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

void UYSCharacterMovementComponent::EndPawnPassThrough(const UObject* Requester)
{
	if ( PawnPassThroughRequesters.Remove(TWeakObjectPtr<const UObject>(Requester)) == 0 || PawnPassThroughRequesters.Num() > 0 )
	{
		return;
	}

	// 겹친 채로 다시 막으면 캡슐끼리 밀어내며 튄다.
	if ( IsOverlappingPawnCapsule() )
	{
		bPawnRestorePending = true;
		return;
	}

	RestorePawnResponse();
}

bool UYSCharacterMovementComponent::IsOverlappingPawnCapsule() const
{
	const UWorld* World = GetWorld();

	if ( IsValid(UpdatedPrimitive) == false || World == nullptr )
	{
		return false;
	}

	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(YSPawnPassThrough), false, GetOwner());
	World->OverlapMultiByObjectType(Overlaps, UpdatedPrimitive->GetComponentLocation(), UpdatedPrimitive->GetComponentQuat(),
		FCollisionObjectQueryParams(ECC_Pawn), UpdatedPrimitive->GetCollisionShape(), Params);

	// 메시도 Pawn 오브젝트라 걸린다. 이동을 막는 것은 루트 캡슐뿐이다.
	for ( const FOverlapResult& Overlap : Overlaps )
	{
		const AActor* Other = Overlap.GetActor();

		if ( IsValid(Other) && Overlap.GetComponent() == Other->GetRootComponent() )
		{
			return true;
		}
	}

	return false;
}

void UYSCharacterMovementComponent::RestorePawnResponse()
{
	const TOptional<TEnumAsByte<ECollisionResponse>> Saved = SavedPawnResponse;
	SavedPawnResponse.Reset();
	bPawnRestorePending = false;

	if ( Saved.IsSet() == false || IsValid(UpdatedPrimitive) == false )
	{
		return;
	}

	UpdatedPrimitive->SetCollisionResponseToChannel(ECC_Pawn, Saved.GetValue());
}

void UYSCharacterMovementComponent::RequestFaceYaw(float TargetYaw, EYSFaceYawSource Source, float FinishWithin)
{
	if ( HasValidData() == false )
	{
		return;
	}

	const UYSCombatTargetComponent* CombatTarget = ResolveCombatTarget();
	const UYSCombatProfile* Profile = IsValid(CombatTarget) ? CombatTarget->GetActiveProfile() : nullptr;
	const FYSTurnSourceRule* Rule = IsValid(Profile) ? CombatTarget->FindTurnRule(CharacterOwner, Source) : nullptr;

	if ( Rule != nullptr && Rule->bRespectBlockedTags && CombatTarget->IsTurnBlocked(CharacterOwner) )
	{
		PendingFaceYaw = FPendingFaceYaw{ TargetYaw, Source };
		return;
	}

	KeepInterruptedTurn(Source);

	if ( Rule == nullptr )
	{
		CancelTurn();
		TurnSource = Source;
		bTurnRespectsBlock = false;
		BeginInterpTurn(TargetYaw, FinishWithin >= 0.f ? AttackTurnDuration : 0.f, FinishWithin, nullptr);
		return;
	}

	StartTurn(*Profile, *Rule, TargetYaw, Source, FinishWithin);
}

void UYSCharacterMovementComponent::KeepInterruptedTurn(EYSFaceYawSource Source)
{
	// 다른 출처가 끊는 회전은 남은 몫을 대기로 넘긴다. 막힘이 풀리면 마저 돈다.
	if ( IsTurning() && TurnSource != Source && bTurnRespectsBlock )
	{
		DeferTurn(TurnTargetYaw, TurnSource);
	}

	if ( PendingFaceYaw.IsSet() && PendingFaceYaw->Source == Source )
	{
		PendingFaceYaw.Reset();
	}
}

const UYSCombatTargetComponent* UYSCharacterMovementComponent::ResolveCombatTarget() const
{
	// 플레이어만 전투 타겟 컴포넌트를 갖는다. 몬스터는 nullptr 이고 출처별 회전 규칙이 없다.
	const AYSPlayerController* PC = CharacterOwner ? Cast<AYSPlayerController>(CharacterOwner->GetController()) : nullptr;
	return IsValid(PC) ? PC->CombatTargetComponent.Get() : nullptr;
}

bool UYSCharacterMovementComponent::IsTurnBlocked() const
{
	const UYSCombatTargetComponent* CombatTarget = ResolveCombatTarget();
	return IsValid(CombatTarget) && CombatTarget->IsTurnBlocked(CharacterOwner);
}

bool UYSCharacterMovementComponent::IsMovingForTurn() const
{
	return GetCurrentAcceleration().IsNearlyZero() == false || Velocity.SizeSquared2D() > UE_KINDA_SMALL_NUMBER;
}

void UYSCharacterMovementComponent::StartTurn(const UYSCombatProfile& Profile, const FYSTurnSourceRule& Rule, float TargetYaw, EYSFaceYawSource Source, float FinishWithin)
{
	CancelTurn();

	const float CurrentYaw = UpdatedComponent->GetComponentRotation().Yaw;
	const float DeltaYaw = FRotator::NormalizeAxis(TargetYaw - CurrentYaw);
	const FYSTurnBand* Band = Profile.FindTurnBand(FMath::Abs(DeltaYaw));

	if ( Band == nullptr )
	{
		SetFaceYaw(TargetYaw);
		return;
	}

	TurnTargetYaw = TargetYaw;
	TurnSource = Source;
	bTurnRespectsBlock = Rule.bRespectBlockedTags;

	// 마감이 있으면 턴 몽타주를 틀지 않는다. 공격 몽타주 위에 얹으면 공격이 끊긴다.
	const bool bMontageAllowed = FinishWithin < 0.f && Rule.bAllowTurnMontage && ( Profile.bTurnMontageWhileMoving || IsMovingForTurn() == false );

	if ( bMontageAllowed && TryPlayTurnMontage(Profile, *Band, DeltaYaw, TargetYaw) )
	{
		return;
	}

	float Duration = Band->Duration / FMath::Max(Band->PlayRate, UE_KINDA_SMALL_NUMBER);

	if ( Rule.MaxDuration > 0.f )
	{
		Duration = FMath::Min(Duration, Rule.MaxDuration);
	}

	BeginInterpTurn(TargetYaw, Duration, FinishWithin, Band->Curve);
}

void UYSCharacterMovementComponent::BeginInterpTurn(float TargetYaw, float Duration, float FinishWithin, UCurveFloat* Curve)
{
	const bool bHasDeadline = FinishWithin >= 0.f;

	if ( bHasDeadline )
	{
		Duration = FMath::Min(Duration, FinishWithin - TurnHitLeadTime);
	}

	if ( Duration <= UE_KINDA_SMALL_NUMBER || ( bHasDeadline && Duration < TurnMinInterpDuration ) )
	{
		SetFaceYaw(TargetYaw);
		return;
	}

	bInterpTurning = true;
	TurnTargetYaw = TargetYaw;
	TurnStartYaw = UpdatedComponent->GetComponentRotation().Yaw;
	TurnDeltaYaw = FRotator::NormalizeAxis(TargetYaw - TurnStartYaw);
	TurnElapsed = 0.f;
	TurnDuration = Duration;
	TurnCurve = Curve;
}

bool UYSCharacterMovementComponent::TryPlayTurnMontage(const UYSCombatProfile& Profile, const FYSTurnBand& Band, float DeltaYaw, float TargetYaw)
{
	// 양의 yaw 가 오른쪽 회전이다.
	UAnimMontage* Montage = ( DeltaYaw < 0.f ) ? Band.MontageLeft.Get() : Band.MontageRight.Get();
	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;
	UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;

	if ( IsValid(Montage) == false || IsValid(AnimInstance) == false )
	{
		return false;
	}

	// 몽타주 루트 yaw 가 구간 대표각(90 · 180)이라, 중간 각은 워핑이 목표 yaw 까지 늘린다.
	UYSMotionWarpingComponent* MotionWarping = UYSMotionWarpingComponent::GetMotionWarpingComponent(GetOwner());

	if ( IsValid(MotionWarping) && Profile.TurnWarpTargetName.IsNone() == false )
	{
		MotionWarping->AddOrUpdateWarpTargetFromLocationAndRotation(Profile.TurnWarpTargetName,
			UpdatedComponent->GetComponentLocation(), FRotator(0.f, TargetYaw, 0.f));
		ActiveTurnWarpTargetName = Profile.TurnWarpTargetName;
	}

	if ( AnimInstance->Montage_Play(Montage, Band.PlayRate) <= 0.f )
	{
		if ( IsValid(MotionWarping) && ActiveTurnWarpTargetName.IsNone() == false )
		{
			MotionWarping->RemoveWarpTarget(ActiveTurnWarpTargetName);
		}
		ActiveTurnWarpTargetName = NAME_None;
		return false;
	}

	ActiveTurnMontage = Montage;

	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &UYSCharacterMovementComponent::HandleTurnMontageEnded);
	AnimInstance->Montage_SetEndDelegate(EndDelegate, Montage);
	return true;
}

void UYSCharacterMovementComponent::TickTurn(float DeltaTime)
{
	if ( bInterpTurning == false )
	{
		return;
	}

	// 보간 중에 공격 · 회피가 시작되면 멈추고, 끝난 뒤 남은 회전을 다시 한다.
	if ( bTurnRespectsBlock && IsTurnBlocked() )
	{
		bInterpTurning = false;
		DeferTurn(TurnTargetYaw, TurnSource);
		return;
	}

	TurnElapsed += DeltaTime;

	const float Alpha = FMath::Clamp(TurnElapsed / TurnDuration, 0.f, 1.f);
	const float Eased = TurnCurve ? TurnCurve->GetFloatValue(Alpha) : FMath::SmoothStep(0.f, 1.f, Alpha);

	SetFaceYaw(TurnStartYaw + TurnDeltaYaw * Eased);

	if ( Alpha >= 1.f )
	{
		bInterpTurning = false;
		TurnCurve = nullptr;
	}
}

void UYSCharacterMovementComponent::StopAttackTurn()
{
	if ( bInterpTurning && TurnSource == EYSFaceYawSource::AttackStart && IsValid(ResolveCombatTarget()) == false )
	{
		CancelTurn();
	}
}

void UYSCharacterMovementComponent::CancelTurn()
{
	bInterpTurning = false;
	TurnCurve = nullptr;

	UAnimMontage* Montage = ActiveTurnMontage.Get();

	if ( Montage == nullptr )
	{
		return;
	}

	// 먼저 비워야 종료 콜백이 "끊겼다" 로 다시 대기시키지 않는다.
	ActiveTurnMontage.Reset();

	if ( UYSMotionWarpingComponent* MotionWarping = UYSMotionWarpingComponent::GetMotionWarpingComponent(GetOwner()) )
	{
		MotionWarping->RemoveWarpTarget(ActiveTurnWarpTargetName);
	}
	ActiveTurnWarpTargetName = NAME_None;

	USkeletalMeshComponent* Mesh = CharacterOwner ? CharacterOwner->GetMesh() : nullptr;

	if ( UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr )
	{
		AnimInstance->Montage_Stop(Montage->GetDefaultBlendOutTime(), Montage);
	}
}

void UYSCharacterMovementComponent::SetFaceYaw(float Yaw)
{
	// yaw 만 돌린다. 락온 정책의 높이 차 pitch 는 몸에 싣지 않는다.
	FRotator Rotation = UpdatedComponent->GetComponentRotation();
	Rotation.Yaw = Yaw;
	MoveUpdatedComponent(FVector::ZeroVector, Rotation.Quaternion(), false);
}

void UYSCharacterMovementComponent::DeferTurn(float TargetYaw, EYSFaceYawSource Source)
{
	// 대기 중에 들어온 더 새 요청이 있으면 그쪽이 이긴다.
	if ( PendingFaceYaw.IsSet() == false )
	{
		PendingFaceYaw = FPendingFaceYaw{ TargetYaw, Source };
	}
}

float UYSCharacterMovementComponent::ResolvePendingYaw(const FPendingFaceYaw& Pending) const
{
	if ( Pending.Source != EYSFaceYawSource::TargetSwitch )
	{
		return Pending.Yaw;
	}

	// 회피 · 공격이 자리를 옮기므로 요청 때 각도가 아니라 지금 타겟 방향을 본다.
	return FYSRotationPolicy_LockOnTarget().GetRotation(FYSTransformPolicyContext(GetOwner())).Yaw;
}

void UYSCharacterMovementComponent::HandleTurnMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if ( Montage == nullptr || Montage != ActiveTurnMontage.Get() )
	{
		return;
	}

	ActiveTurnMontage.Reset();

	if ( UYSMotionWarpingComponent* MotionWarping = UYSMotionWarpingComponent::GetMotionWarpingComponent(GetOwner()) )
	{
		MotionWarping->RemoveWarpTarget(ActiveTurnWarpTargetName);
	}
	ActiveTurnWarpTargetName = NAME_None;

	// 막는 상태(공격 · 회피)가 끊었으면 남은 회전을 그 뒤로 미룬다. 그 밖의 몽타주가 끊었으면 그쪽이 이긴다.
	if ( bInterrupted && bTurnRespectsBlock && IsTurnBlocked() )
	{
		DeferTurn(TurnTargetYaw, TurnSource);
	}
}

bool UYSCharacterMovementComponent::HandlePendingLaunch()
{
	if (!PendingLaunchVelocity.IsZero() && HasValidData())
	{
		Velocity = PendingLaunchVelocity;
		
		// 런칭 자체는 사실 Falling이 맞긴한데, Z축으로 힘준 경우에만 Falling 처리.
		if ( PendingLaunchVelocity.Z > 0.f )
		{
			SetMovementMode(MOVE_Falling);	
		}
		
		PendingLaunchVelocity = FVector::ZeroVector;
		bForceNextFloorCheck = true;
		return true;
	}

	return false;
}

void UYSCharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
	
	if ( MovementMode == MOVE_Falling && FallingStateHandle.IsValid() == false )
	{
		UYSInputStateMachineComponent* InputStateMachine = UYSInputStateMachineComponent::Get(GetOwner());
		if ( IsValid(InputStateMachine) )
		{
			FallingStateHandle = InputStateMachine->ApplyStateEffect(FallingInputState);
		}
	}
	
	if ( PreviousMovementMode == MOVE_Falling )
	{
		UYSAbilitySystemComponent* ASC = UYSAbilitySystemComponent::Get(GetOwner());
		
		if ( IsValid(ASC) )
		{
			if ( FallingStateHandle.IsValid() )
			{
				ASC->RemoveActiveGameplayEffect(FallingStateHandle);
				FallingStateHandle.Invalidate();
			}

			ASC->ClearAirUsage();

			FGameplayEventData EventData;
			ASC->HandleGameplayEvent(YSTags::Event_OnLand, &EventData);
		}
	}
}

