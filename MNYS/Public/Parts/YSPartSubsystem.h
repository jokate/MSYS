#pragma once

#include "CoreMinimal.h"
#include "Parts/YSPartTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "YSPartSubsystem.generated.h"

class UGameplayEffect;

DECLARE_MULTICAST_DELEGATE(FYSOnPartsChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnMemberPartsChanged, int32 /*Member*/);

/** 런 동안 주운 파츠와 대원마다 낀 파츠를 맡는다. 무엇을 끼웠는지만 알고, 폰 · ASC 는 모른다. */
UCLASS()
class MNYS_API UYSPartSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public :
	/** 인벤토리와 칸을 비운다. 새 런이면 편성 인원, 런이 끝나면 0. */
	UFUNCTION(BlueprintCallable, Category = "YS | Part")
	void ResetForRun(int32 MemberCount);

	FYSPartSaveState CaptureState() const;
	void RestoreState(const FYSPartSaveState& State, int32 MemberCount);

	/** 빈 인벤토리 칸에 넣는다. 칸이 없거나 표에 없는 행이면 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Part")
	bool AddToInventory(FName PartRow);

	/** 두 자리의 파츠를 맞바꾼다. 끌어 놓기 · 오른쪽 클릭 · 패드가 모두 이것을 부른다. 놓을 수 없으면 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Part")
	bool MovePart(const FYSPartLocation& From, const FYSPartLocation& To);

	/** From 의 파츠를 To 와 맞바꿀 수 있나. MovePart 와 화면의 놓을 칸 표시가 같은 규칙을 쓴다. */
	bool CanMove(const FYSPartLocation& From, const FYSPartLocation& To) const;

	/** From 의 파츠가 Member 에게 갈 칸. 낀 파츠도 본다. 빈 칸 먼저, 없으면 첫 맞는 칸. 없으면 IsSet 이 false. */
	FYSPartLocation FindMemberSlot(const FYSPartLocation& From, int32 Member) const;

	/** 빠른 장착이 갈 자리. 인벤토리 파츠면 Member 의 맞는 칸(빈 칸 먼저), 낀 파츠면 첫 빈 인벤토리 칸. 없으면 IsSet 이 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Part")
	FYSPartLocation FindQuickTarget(const FYSPartLocation& From, int32 Member) const;

	UFUNCTION(BlueprintCallable, Category = "YS | Part")
	bool DiscardPart(const FYSPartLocation& At);

	/** At 의 파츠를 빼내고 행을 돌려준다. 버리기 · 분해가 같이 쓴다. 빈 칸이면 false. */
	bool TakePart(const FYSPartLocation& At, FName& OutPartRow);

	/** 빈 인벤토리 칸 수. 제작이 넣기 전에 본다. */
	int32 GetFreeInventorySlotCount() const;

	/** 대원이 낀 파츠의 장착 효과. 대원 스탯 컴포넌트가 읽는다. */
	void GetMemberEffects(int32 Member, TArray<TSubclassOf<UGameplayEffect>>& OutEffects) const;

	/** 칸이 이 파츠를 받을 수 있나. 빈 파츠는 어느 칸이든 받는다. */
	bool CanPlace(const FYSPartItem& Item, const FYSPartLocation& At) const;

	const FYSPartItem* GetItem(const FYSPartLocation& At) const;
	const FYSPartDefinition* FindDefinition(FName PartRow) const;
	const TArray<FYSPartItem>& GetInventory() const { return Inventory; }
	int32 GetMemberCount() const { return Loadouts.Num(); }

	/** 화면을 다시 그릴 때. 새 런 · 이어 하기 · 플레이어 편집 모두 낸다. */
	FYSOnPartsChanged OnPartsChanged;

	/** 플레이어가 줍기 · 옮기기 · 버리기 · 분해 · 제작을 했을 때만. 런이 이것을 받아 저장한다. */
	FYSOnPartsChanged OnPartsEdited;

	/** 대원 한 명의 칸이 바뀌었을 때. 대원 스탯 컴포넌트가 받아 파츠 출처를 다시 건다. */
	FYSOnMemberPartsChanged OnMemberPartsChanged;

private :
	FYSPartItem* GetMutableItem(const FYSPartLocation& At);
	bool PlaceInInventory(FName PartRow);
	void NotifyEdited();

	UPROPERTY()
	TArray<FYSPartItem> Inventory;

	UPROPERTY()
	TArray<FYSMemberLoadout> Loadouts;
};
