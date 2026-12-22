#pragma once

#include "CoreMinimal.h"
#include "Growth/YSGrowthTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "YSGrowthSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE(FYSOnGrowthChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnMemberCardsChanged, int32 /*Member*/);

/** 런 동안 대원마다의 경험치 · 레벨 · 증강 카드를 맡는다. 누가 무엇을 골랐는지만 알고, 폰 · ASC 는 모른다. */
UCLASS()
class MNYS_API UYSGrowthSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public :
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 새 런이면 편성 인원, 런이 끝나면 0. 0 인 동안은 처치해도 경험치를 받지 않는다. */
	void ResetForRun(int32 MemberCount);

	const FYSGrowthSaveState& CaptureState() const { return State; }
	void RestoreState(const FYSGrowthSaveState& Saved, int32 MemberCount);

	UFUNCTION(BlueprintCallable, Category = "YS | Growth")
	void AddExperience(int32 Member, int32 Amount);

	/** 대원에게 제시한 카드 중 하나를 고른다. 그 대원에게만 듣는다. 제시하지 않은 카드면 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Growth")
	bool PickCard(int32 Member, FName CardRow);

	/** 카드를 받지 않고 이번 선택을 쓴다. 이 대원의 다음 뽑기 확률이 한 단계 오른다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Growth")
	bool SkipOffer(int32 Member);

	/** 대원이 고른 카드의 효과. 대원 스탯 컴포넌트가 읽는다. */
	void GetMemberEffects(int32 Member, TArray<TSubclassOf<UGameplayEffect>>& OutEffects) const;

	/** 런 밖이거나 없는 대원이면 nullptr. */
	const FYSMemberGrowth* GetMember(int32 Member) const { return State.Members.IsValidIndex(Member) ? &State.Members[Member] : nullptr; }

	bool HasPendingChoice(int32 Member) const;

	/** From 부터 Step 방향으로 돌아 고를 카드가 있는 첫 대원. From 도 본다. 없으면 INDEX_NONE. */
	int32 FindPendingMember(int32 From, int32 Step = 1) const;

	const FYSGrowthCardDefinition* FindCard(FName CardRow) const;
	static int32 GetRequiredExperience(int32 Level);

	/** 화면을 다시 그릴 때. 처치마다 내지 않고 레벨업 · 선택 · 이어 하기에 낸다. */
	FYSOnGrowthChanged OnGrowthChanged;

	/** 런이 이것을 받아 저장한다. */
	FYSOnGrowthChanged OnGrowthEdited;

	/** 대원 한 명이 카드를 골랐을 때. 대원 스탯 컴포넌트가 받아 성장 출처를 다시 건다. */
	FYSOnMemberCardsChanged OnMemberCardsChanged;

private :
	void HandleActorDefeated(AActor* Defeated);
	void HandleZoneCleared(int32 SlotIndex);

	void FinishChoice(FYSMemberGrowth& Growth);
	void RollOffer(FYSMemberGrowth& Growth) const;
	TMap<EYSCardGrade, TArray<FName>> BuildPool(const FYSMemberGrowth& Growth) const;
	EYSCardGrade RollGrade(int32 SkipCount, const TMap<EYSCardGrade, TArray<FName>>& Pool) const;
	void NotifyEdited();

	UPROPERTY()
	FYSGrowthSaveState State;

	FDelegateHandle ActorDefeatedHandle;
	FDelegateHandle ZoneClearedHandle;
};
