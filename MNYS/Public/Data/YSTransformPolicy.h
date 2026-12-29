// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "UObject/Object.h"
#include "YSTransformPolicy.generated.h"


struct MNYS_API FYSTransformPolicyContext
{
	FYSTransformPolicyContext() = default;
	explicit FYSTransformPolicyContext(AActor* InOwner, AActor* InTarget = nullptr, const FHitResult* InHitResult = nullptr)
		: OwnerActor(InOwner), TargetActor(InTarget), HitResult(InHitResult) {}

	AActor* OwnerActor = nullptr;
	AActor* TargetActor = nullptr;
	const FHitResult* HitResult = nullptr;

	// GetFinalTransform 이 위치 정책을 먼저 풀어 채운다. 회전 정책에서만 유효하다.
	FVector ResolvedLocation = FVector::ZeroVector;

	// 어빌리티가 고정해 둔 자리. 없으면 null 이다.
	const FTransform* Anchor = nullptr;
};

USTRUCT(BlueprintType, DisplayName = "기본 위치")
struct MNYS_API FYSLocationPolicyBase
{
	GENERATED_BODY()
	virtual ~FYSLocationPolicyBase() = default;
	virtual FVector GetLocation(const FYSTransformPolicyContext& Context) const
	{
		return Context.OwnerActor->GetActorLocation();
	}
	
};

USTRUCT(DisplayName = "소켓 위치")
struct MNYS_API FYSLocationPolicy_Socket : public FYSLocationPolicyBase
{
	GENERATED_BODY()
	
	virtual FVector GetLocation(const FYSTransformPolicyContext& Context) const override;
	
protected : 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Socket", meta = (DisplayName = "소켓 이름"))
	FName SocketName;
};


USTRUCT(DisplayName = "상대 오프셋")
struct MNYS_API FYSLocationPolicy_RelativeOffset : public FYSLocationPolicyBase
{
	GENERATED_BODY()
	
	virtual FVector GetLocation(const FYSTransformPolicyContext& Context) const override;

protected :
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Offset", meta = (DisplayName = "상대 오프셋"))
	FVector RelativeOffset = FVector::ZeroVector;
};

USTRUCT(DisplayName = "랜덤 위치")
struct MNYS_API FYSLocationPolicy_RandomOffset : public FYSLocationPolicyBase
{
	GENERATED_BODY()
	
	virtual FVector GetLocation(const FYSTransformPolicyContext& Context) const override;
	
protected : 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Random", meta = (DisplayName = "랜덤 범위"))
	FVector RandomOffsetRange = FVector::ZeroVector;
};

USTRUCT(DisplayName = "타겟팅 위치")
struct MNYS_API FYSLocationPolicy_Targeting : public FYSLocationPolicyBase
{
	GENERATED_BODY()
	
	virtual FVector GetLocation(const FYSTransformPolicyContext& Context) const override;
};

USTRUCT(DisplayName = "히트된 위치")
struct MNYS_API FYSLocationPolicy_HitResult : public FYSLocationPolicyBase
{
	GENERATED_BODY()
	
	virtual FVector GetLocation(const FYSTransformPolicyContext& Context) const override;
};

USTRUCT(DisplayName = "타겟 앞")
struct MNYS_API FYSLocationPolicy_TargetFront : public FYSLocationPolicyBase
{
	GENERATED_BODY()

	virtual FVector GetLocation(const FYSTransformPolicyContext& Context) const override;

protected :
	// 타겟 몸통 바깥에서 잰다. 타겟이 없으면 주인 앞으로 이만큼이다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Target", meta = (DisplayName = "거리 (cm)", ClampMin = "0"))
	float Distance = 120.f;

	// 0 이면 타겟에서 주인을 보는 쪽이다. 두 체를 낼 때 좌우로 벌린다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Target", meta = (DisplayName = "옆으로 도는 각도"))
	float AngleOffset = 0.f;
};

USTRUCT(DisplayName = "기준점")
struct MNYS_API FYSLocationPolicy_Anchor : public FYSLocationPolicyBase
{
	GENERATED_BODY()

	virtual FVector GetLocation(const FYSTransformPolicyContext& Context) const override
	{
		return Context.Anchor != nullptr ? Context.Anchor->GetLocation() : Super::GetLocation(Context);
	}
};


USTRUCT(BlueprintType, DisplayName = "기본 회전")
struct MNYS_API FYSRotationPolicyBase
{
	GENERATED_BODY()
	virtual ~FYSRotationPolicyBase() = default;

	virtual FRotator GetRotation(const FYSTransformPolicyContext& Context) const
	{
		return Context.OwnerActor->GetActorRotation();
	}
};

USTRUCT(DisplayName = "소켓 회전")
struct MNYS_API FYSRotationPolicy_Socket : public FYSRotationPolicyBase
{
	GENERATED_BODY()
	
	virtual FRotator GetRotation(const FYSTransformPolicyContext& Context) const override;
	
public : 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Socket", meta = (DisplayName = "소켓 이름"))
	FName SocketName;
};

USTRUCT(DisplayName = "컨트롤 로테이션")
struct MNYS_API FYSRotationPolicy_Control : public FYSRotationPolicyBase
{
	GENERATED_BODY()
	
	virtual FRotator GetRotation(const FYSTransformPolicyContext& Context) const override;
};

USTRUCT(DisplayName = "락온 타겟 회전")
struct MNYS_API FYSRotationPolicy_LockOnTarget : public FYSRotationPolicyBase
{
	GENERATED_BODY()
	
	virtual FRotator GetRotation(const FYSTransformPolicyContext& Context) const override;
};

USTRUCT(DisplayName = "플레이백 타겟 회전")
struct MNYS_API FYSRotationPolicy_PlaybackTarget : public FYSRotationPolicyBase
{
	GENERATED_BODY()

	virtual FRotator GetRotation(const FYSTransformPolicyContext& Context) const override;

protected :
	// 끄면 시전자 중심에서 잰 방향이라, 총구처럼 중심에서 벗어난 자리에서는 타겟과 나란히 날아간다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Target", meta = (DisplayName = "스폰 위치에서 겨눔"))
	bool bAimFromSpawnLocation = false;
};

USTRUCT(DisplayName = "상대 오프셋")
struct MNYS_API FYSRotationPolicy_RelativeOffset : public FYSRotationPolicyBase
{
	GENERATED_BODY()
	
	virtual FRotator GetRotation(const FYSTransformPolicyContext& Context) const override;
	
protected : 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Offset", meta = (DisplayName = "상대 오프셋"))
	FRotator RelativeOffset = FRotator::ZeroRotator;
};

USTRUCT(DisplayName = "타겟팅 회전")
struct MNYS_API FYSRotationPolicy_Targeting : public FYSRotationPolicyBase
{
	GENERATED_BODY()
	
	virtual FRotator GetRotation(const FYSTransformPolicyContext& Context) const override;
};


USTRUCT(DisplayName = "조준점을 향하는 회전")
struct MNYS_API FYSRotationPolicy_TargetingAimPoint : public FYSRotationPolicyBase
{
	GENERATED_BODY()

	virtual FRotator GetRotation(const FYSTransformPolicyContext& Context) const override;
};


USTRUCT(BlueprintType, DisplayName = "트랜스폼 정책")
struct MNYS_API FYSTransformPolicy
{
	GENERATED_BODY()
	
public : 
	FTransform GetFinalTransform(const FYSTransformPolicyContext& Context) const;
	
public : 
	UPROPERTY(EditAnywhere, meta = (DisplayName = "로케이션 정책", BaseStruct = "/Script/MNYS.YSLocationPolicyBase"))
	FInstancedStruct LocationPolicy;

	UPROPERTY(EditAnywhere, meta = (DisplayName = "로테이션 정책", BaseStruct = "/Script/MNYS.YSRotationPolicyBase"))
	FInstancedStruct RotationPolicy;
};
