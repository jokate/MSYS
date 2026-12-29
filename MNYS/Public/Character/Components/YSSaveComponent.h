// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "General/YSStruct.h"
#include "YSSaveComponent.generated.h"

/* 혼의 세이브. 마지막으로 맞힌 공격을 기억하고, 분신을 내는 일을 한곳에서 맡는다. */

class AYSSaveEcho;
struct FHitResult;
class UYSAbilitySystemComponent;
class UYSGameplayAbility;

USTRUCT(BlueprintType)
struct FYSSavedTechnique
{
	GENERATED_BODY()

public :
	FYSSavedTechnique() = default;
	FYSSavedTechnique(TSubclassOf<UYSGameplayAbility> InAbilityClass, int32 InPlaybackIndex)
		: AbilityClass(InAbilityClass), PlaybackIndex(InPlaybackIndex)
	{
	}

	UPROPERTY(EditAnywhere, Category = "YS | Save", meta = (DisplayName = "어빌리티"))
	TSubclassOf<UYSGameplayAbility> AbilityClass;

	UPROPERTY(EditAnywhere, Category = "YS | Save", meta = (DisplayName = "플레이백 노드"))
	int32 PlaybackIndex = INDEX_NONE;

	bool IsValid() const;
	void Reset();
};

/** 분신 한 체가 무엇으로 누구를 때리나. */
USTRUCT()
struct FYSEchoRequest
{
	GENERATED_BODY()

public :
	FYSEchoRequest() = default;
	FYSEchoRequest(const FYSSavedTechnique& InTechnique, AActor* InTarget)
		: Technique(InTechnique), Target(InTarget)
	{
	}

	UPROPERTY()
	FYSSavedTechnique Technique;

	UPROPERTY()
	TWeakObjectPtr<AActor> Target;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MNYS_API UYSSaveComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static UYSSaveComponent* Get(AActor* Owner);
	UYSSaveComponent();

	/** 공격이 자기를 알린다. 맞아야 마지막 공격이 된다. */
	void MarkSavable(const FYSSavedTechnique& Technique);

	/** 마지막으로 맞힌 공격. 없으면 기본 기술이다. */
	const FYSSavedTechnique& GetTechnique() const;

	/** 분신 한 체를 바로 낸다. 타겟이 없으면 주인 앞에 나온다. */
	AYSSaveEcho* SpawnEcho(const FYSSavedTechnique& Technique, AActor* Target, const FYSSpawnActorConfig& Config);

	/** 주변 적마다 분신 한 체를 예약한다. 동시에 나오는 수는 MaxOverdriveEchoes 를 넘지 않는다. */
	void ReleaseToNearby(const FYSSavedTechnique& Technique);

	/** 분신이 스폰 초기화에서 부른다. */
	bool TakeEchoRequest(FYSEchoRequest& OutRequest);

	/** 분신이 풀로 돌아갈 때 부른다. */
	void NotifyEchoReturned(AYSSaveEcho* Echo);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void HandleAbilityHit(UYSGameplayAbility* Ability, const TArray<FHitResult>& HitResults);

	UFUNCTION()
	void HandleTagStateChanged(const FGameplayTag& Tag, bool bTagExists);

	void PumpEchoQueue();

	UYSAbilitySystemComponent* GetOwnerASC() const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "YS | Save", meta = (DisplayName = "맞힌 공격이 없을 때 쓸 기술"))
	FYSSavedTechnique DefaultTechnique;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Save", meta = (DisplayName = "오버드라이브 분신 스폰 설정"))
	FYSSpawnActorConfig OverdriveSpawnConfig;

	// 분신 하나는 스켈레탈 메시와 어빌리티 컴포넌트를 하나씩 쓴다. 적이 늘어도 이 수에서 멈춘다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Save", meta = (DisplayName = "오버드라이브 동시 분신 상한", ClampMin = "1"))
	int32 MaxOverdriveEchoes = 6;

private :
	FYSSavedTechnique PendingTechnique;
	FYSSavedTechnique LastHitTechnique;

	// SpawnEcho 가 스폰을 부르는 동안에만 차 있다.
	TOptional<FYSEchoRequest> SpawningRequest;

	// 적 하나에 한 칸이다. 순서대로 나온다.
	TArray<FYSEchoRequest> EchoQueue;
	TArray<TWeakObjectPtr<AYSSaveEcho>> ActiveOverdriveEchoes;
};
