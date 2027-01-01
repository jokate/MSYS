// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/YSAnimInstance.h"


#include "AnimCharacterMovementLibrary.h"
#include "YSDeveloperSettings.h"
#include "KismetAnimationLibrary.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Character/YSCharacterBase.h"
#include "Character/Components/YSTargetingComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/KismetMathLibrary.h"

UYSAnimInstance* UYSAnimInstance::GetAnimInstance(AActor* Owner)
{
	if ( IsValid(Owner) == false )
		return nullptr;

	USkeletalMeshComponent* SkeletalMesh = Owner->FindComponentByClass<USkeletalMeshComponent>();

	if ( IsValid(SkeletalMesh) == false )
		return nullptr;

	return Cast<UYSAnimInstance>(SkeletalMesh->GetAnimInstance());
}

void UYSAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	AActor* OwnerActor = GetOwningActor();

	if ( IsValid(OwnerActor) == false )
		return;

	AYSCharacterBase* Character = Cast<AYSCharacterBase>(OwnerActor);

	if ( IsValid(Character) == false )
		return;

	CharacterPtr = Character;
	CharMovement = Character->GetCharacterMovement();
}

void UYSAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	EndRestartedNotifyStates();

	UCharacterMovementComponent* TempCharMove = CharMovement.Get();
	AYSCharacterBase* Character = CharacterPtr.Get();
	if ( IsValid(TempCharMove) == false || IsValid(Character) == false )
		return;

	FVector CurAccel = TempCharMove->GetCurrentAcceleration();
	const FVector Multiplicative = FVector(1.f, 1.f, 0.f);
	
	Acceleration2D = CurAccel * Multiplicative;
	bHasAcceleration = !Acceleration2D.IsNearlyZero();

	Velocity = TempCharMove->Velocity;
	LocalVelocity = Character->GetActorTransform().InverseTransformVectorNoScale(Velocity);
 
	Velocity2D = Velocity * Multiplicative;
	bHasVelocity = !Velocity.IsNearlyZero();
	bIsFalling = TempCharMove->IsFalling();

	DisplacementSinceLastUpdate = (Character->GetActorLocation() - CurrentWorldLocation).Size2D();
	CurrentWorldLocation = Character->GetActorLocation();
	DisplacementSpeed = DisplacementSinceLastUpdate * DeltaSeconds;

	UCapsuleComponent* Capsule = Character->GetCapsuleComponent();

	if ( IsValid(Capsule) )
	{
		FRotator Rotation = Capsule->GetComponentRotation();
		LocalVelocityDirectionAngle = UKismetAnimationLibrary::CalculateDirection(Velocity2D, Rotation);
		float AbsLocalVelocityDirection = FMath::Abs(LocalVelocityDirectionAngle);
		const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();

		if (AbsLocalVelocityDirection <= Settings->FrontwardMaxAngle )
		{
			VelocityDirection = EVelocityDirection::Frontward;
		}
		else if ( AbsLocalVelocityDirection >= Settings->BackwardMinAngle )
		{
			VelocityDirection = EVelocityDirection::Backward;
		}
		else if ( LocalVelocityDirectionAngle >= 0.f )
		{
			VelocityDirection = EVelocityDirection::Right;
		}
		else
		{
			VelocityDirection = EVelocityDirection::Left;
		}
	}

	FVector StopLocation = UAnimCharacterMovementLibrary::PredictGroundMovementStopLocation(Velocity,TempCharMove->bUseSeparateBrakingFriction, TempCharMove->BrakingFriction, TempCharMove->GroundFriction, TempCharMove->BrakingFrictionFactor, TempCharMove->BrakingDecelerationWalking);

	DistanceToTarget = UKismetMathLibrary::VSizeXY(StopLocation);

	UpdateAimOffset(Character, DeltaSeconds);
}

void UYSAnimInstance::NotifyMontageRestart(UAnimMontage* Montage)
{
	// 노티파이 처리 도중에도 불린다. 엔진이 목록을 도는 중에 고치면 ensure 가 나므로 여기서는 적어만 둔다.
	if ( IsValid(Montage) )
	{
		RestartedMontages.AddUnique(Montage);
	}
}

void UYSAnimInstance::EndRestartedNotifyStates()
{
	if ( RestartedMontages.IsEmpty() )
	{
		return;
	}

	struct FEndedNotify
	{
		UAnimNotifyState* NotifyState = nullptr;
		UAnimMontage* Montage = nullptr;
		FAnimNotifyEventReference Reference;
	};

	TArray<FEndedNotify> Ended;

	for ( int32 Index = ActiveAnimNotifyState.Num() - 1; Index >= 0; --Index )
	{
		UAnimNotifyState* NotifyState = ActiveAnimNotifyState[Index].NotifyStateClass;

		const TObjectPtr<UAnimMontage>* Montage = RestartedMontages.FindByPredicate([NotifyState](const UAnimMontage* Restarted)
		{
			return IsValid(Restarted) && Restarted->Notifies.ContainsByPredicate([NotifyState](const FAnimNotifyEvent& Event) { return Event.NotifyStateClass == NotifyState; });
		});

		if ( NotifyState == nullptr || Montage == nullptr )
		{
			continue;
		}

		Ended.Add({ NotifyState, Montage->Get(), ActiveAnimNotifyEventReference[Index] });
		ActiveAnimNotifyState.RemoveAt(Index);
		ActiveAnimNotifyEventReference.RemoveAt(Index);
	}

	RestartedMontages.Reset();

	// 노티파이 끝이 목록을 바꿀 수 있어 다 뺀 뒤에 부른다.
	for ( const FEndedNotify& Notify : Ended )
	{
		Notify.NotifyState->NotifyEnd(GetSkelMeshComponent(), Notify.Montage, Notify.Reference);
	}
}

void UYSAnimInstance::UpdateAimOffset(const AYSCharacterBase* Character, float DeltaSeconds)
{
	const FRotator AimDelta = (Character->GetBaseAimRotation() - Character->GetActorRotation()).GetNormalized();
	AimYaw   = AimDelta.Yaw;
	AimPitch = FMath::Clamp(AimDelta.Pitch, -90.f, 90.f);

	// 지면 조준(마우스 커서)은 카메라 피치가 조준 방향이 아니다. 크로스헤어 조준일 때만 상체를 기울인다.
	const UYSTargetingComponent* Targeting = UYSTargetingComponent::Get(Character);
	const bool bCrosshairAiming = IsValid(Targeting) && Targeting->IsCrosshairAiming();

	AimOffsetAlpha = FMath::FInterpTo(AimOffsetAlpha, bCrosshairAiming ? 1.f : 0.f, DeltaSeconds, AimOffsetAlphaInterpSpeed);
}
