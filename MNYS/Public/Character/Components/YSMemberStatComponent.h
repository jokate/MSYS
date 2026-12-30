#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "Components/ActorComponent.h"
#include "YSMemberStatComponent.generated.h"

class UYSAbilitySystemComponent;
struct FYSGameplayEffectHandler;

/** 대원 스탯에 더해지는 효과의 출처. 출처가 늘면 여기에 하나, GatherEffects 에 case 하나, Bind · Unbind 에 한 줄씩 더한다. */
UENUM()
enum class EYSStatSource : uint8
{
	Run,
	Parts,
	Growth,
	Count UMETA(Hidden),
};
ENUM_RANGE_BY_COUNT(EYSStatSource, EYSStatSource::Count);

/**
 * 대원 폰 하나에 걸리는 스탯 효과를 출처별로 모아 건다.
 * 무엇을 걸지는 출처 서브시스템이 갖고, 이 컴포넌트는 지금 폰에 건 핸들만 갖는다.
 * 폰은 스테이지마다 새로 생기므로 이 컴포넌트도 매번 처음부터 모은다.
 */
UCLASS(ClassGroup = (YS), meta = (BlueprintSpawnableComponent))
class MNYS_API UYSMemberStatComponent : public UActorComponent
{
	GENERATED_BODY()

public :
	UYSMemberStatComponent();

	/** 스쿼드가 대원 폰을 세울 때 부른다. 스탯 초기화 뒤, 체력 비율을 넣기 전이다. */
	void InitializeForMember(int32 InMemberIndex);

	/**
	 * 출처 하나의 효과를 이 목록으로 바꿔 건다. 그 출처가 앞서 건 효과는 모두 뺀다. 무한 지속 GE 만 건다.
	 * 지금은 RefreshSource 가 출처에서 읽어 와 이것을 부른다. 출처가 직접 넣는 모양으로 바꿀 때도 이 입구를 그대로 쓴다.
	 */
	void SetSourceEffects(EYSStatSource Source, const TArray<FYSGameplayEffectHandler>& Effects, bool bRefreshDerived = true);

	int32 GetMemberIndex() const { return MemberIndex; }

	/** 출처 하나가 지금 이 폰에 건 효과 수. 스탯 창과 시험 로그가 쓴다. */
	int32 GetAppliedCount(EYSStatSource Source) const;

protected :
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private :
	void BindSources();
	void UnbindSources();

	// 출처에서 지금 목록을 읽어 SetSourceEffects 로 넘긴다.
	void RefreshSource(EYSStatSource Source, bool bRefreshDerived);
	void GatherEffects(EYSStatSource Source, TArray<FYSGameplayEffectHandler>& OutEffects) const;

	void HandleRunEffectsChanged();
	void HandleMemberPartsChanged(int32 ChangedMember);
	void HandleMemberCardsChanged(int32 ChangedMember);

	/** 낀 파츠가 바꾸는 어빌리티와 이벤트마다 거는 효과를 ASC 에 넘긴다. */
	void RefreshPartAbilities();

	UYSAbilitySystemComponent* GetASC() const;

	int32 MemberIndex = INDEX_NONE;

	TMap<EYSStatSource, TArray<FActiveGameplayEffectHandle>> AppliedHandles;

	FDelegateHandle RunEffectsHandle;
	FDelegateHandle PartsHandle;
	FDelegateHandle CardsHandle;
};
