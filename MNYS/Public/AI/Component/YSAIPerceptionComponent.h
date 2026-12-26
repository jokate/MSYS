// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "General/YSEnum.h"
#include "General/YSStruct.h"
#include "Perception/AIPerceptionComponent.h"
#include "YSAIPerceptionComponent.generated.h"


// 퍼셉션마다 의도하는 위치 · 방식이 달라, 감지된 액터를 여기서 한 목록으로 묶어 찾게 한다.

struct FYSTargetingActorCollections;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MNYS_API UYSAIPerceptionComponent : public UAIPerceptionComponent
{
	GENERATED_BODY()

public:
	UYSAIPerceptionComponent();

	// AI 의 폰 · 컨트롤러 어느 쪽을 받아도 된다. 퍼셉션이나 목록이 없으면 nullptr.
	static UYSAIPerceptionComponent* Find(const AActor* Actor);
	static TSharedPtr<FYSTargetingActorCollections> GetTargetingCollection(const AActor* Actor);
	static AActor* GetBestTarget(const AActor* Actor);
	static bool MatchesAffiliation(const FActorPerceptionInfo& Info, EYSPerceptionAffiliation Affiliation);

	// 대상을 시야로 볼 수 있는 대상에 넣는다. 폰 자동 등록은 DefaultGame.ini 에서 껐으므로 몬스터가 봐야 하는 폰은 이걸 불러야 한다.
	static void AddSource(AActor* Source);

	// 죽거나 필드에서 빠진 대상을 퍼셉션 시스템에서 빼고, 모든 AI 가 즉시 잊게 하고, 쥔 타겟이면 비운다.
	static void RemoveSource(AActor* Source);

	// From 에 대한 기억을 나이 · 마지막 위치 그대로 To 의 것으로 옮기고, 타겟으로 쥐었으면 To 로 바꿔 쥔다.
	static void HandOverTarget(const AActor* From, AActor* To);

	/** Monster 가 Target 을 방금 보고 놓친 것으로 기억하게 한다. 감각의 MaxAge 가 지나거나 실제로 보면 평소대로 돌아간다. */
	static void NoticeTarget(const AActor* Monster, AActor* Target);

	// 살아 있는 적 중 하나라도 Target 을 기억하나. 놓친 뒤에는 감각의 MaxAge 만큼 더 기억한다. 부를 때마다 AI 컨트롤러를 모두 돌므로 틱에서 부르지 않는다.
	static bool IsAnyoneEngagedWith(const AActor* Target);

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;


protected:
	UFUNCTION()
	void OnPerceptionUpdated_Callback(AActor* Actor, FAIStimulus Stimulus);
	
	UFUNCTION()
	void OnActorForgotten(AActor* Actor);
	
public : 
	
	const TSharedPtr<FYSTargetingActorCollections>& GetTargetingActorCollections() const
	{
		return TargetingActorCollections;
	}
	
	void SetTargetActorCollections(const TSharedPtr<FYSTargetingActorCollections>& InTargetingActorCollections)
	{
		TargetingActorCollections = InTargetingActorCollections;
	}

	// 아래 셋은 Sight 로 지금 보는 BestTarget 을 기준으로 잰다. 보지 않으면 false.
	bool GetBackTurnAngle(float& OutAngle) const;
	bool GetLingerSeconds(float& OutSeconds) const;
	bool GetOtherFightSeconds(float& OutSeconds) const;

private :
	bool IsEngagedWith(const AActor& Target) const;
	void HandOverMemory(const AActor& From, AActor& To);
	void UpdateOpeningTrack();
	void ClearOpeningTrack();
	APawn* GetControlledPawn() const;
	const AActor* GetTrackedTarget() const;

public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Opening", meta = (DisplayName = "머묾 거리 (cm)", ClampMin = "0"))
	float LingerDistance = 200.f;

	// 플레이어 정면이나 이동 방향이 나를 향한 범위.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Opening", meta = (DisplayName = "상대받음 반각 (도)", ClampMin = "0", ClampMax = "180"))
	float EngagedHalfAngle = 50.f;

private :
	TSharedPtr<FYSTargetingActorCollections> TargetingActorCollections;

	TWeakObjectPtr<AActor> TrackedTarget;
	float LingerStartTime = -1.f;
	float LastEngagedTime = -1.f;
};
