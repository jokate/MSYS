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

	/** 삼백의 참격 버프 중에 낸 공격을 분신 한 체가 바로 재현한다. */
	void ExecuteTripleEcho(const FYSSavedTechnique& Technique);

	/** 분신이 스폰 초기화에서 부른다. */
	bool TakeEchoRequest(FYSEchoRequest& OutRequest);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void HandleAbilityHit(UYSGameplayAbility* Ability, const TArray<FHitResult>& HitResults);

	UYSAbilitySystemComponent* GetOwnerASC() const;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "YS | Save", meta = (DisplayName = "맞힌 공격이 없을 때 쓸 기술"))
	FYSSavedTechnique DefaultTechnique;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (DisplayName = "삼백의 참격 분신 스폰 설정"))
	FYSSpawnActorConfig TripleEchoSpawnConfig;

private :
	FYSSavedTechnique PendingTechnique;
	FYSSavedTechnique LastHitTechnique;

	// SpawnEcho 가 스폰을 부르는 동안에만 차 있다.
	TOptional<FYSEchoRequest> SpawningRequest;
};
