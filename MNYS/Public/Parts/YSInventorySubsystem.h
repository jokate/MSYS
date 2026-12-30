#pragma once

#include "CoreMinimal.h"
#include "Parts/YSPartTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "YSInventorySubsystem.generated.h"

class UYSGameplayAbility;

DECLARE_MULTICAST_DELEGATE(FYSOnInventoryChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnMemberPartsChanged, int32 /*Member*/);

/**
 * 런 동안 가진 것을 모두 맡는다. 파츠 칸 · 대원이 낀 파츠 · 재료 · 주운 레시피 · 런 재화.
 * 무엇을 몇 개 가졌는지만 알고, 폰 · ASC · 제작 규칙은 모른다.
 */
UCLASS()
class MNYS_API UYSInventorySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public :
	/** 모두 비운다. 새 런이면 편성 순서대로 캐릭터 표의 행, 런이 끝나면 빈 배열. */
	UFUNCTION(BlueprintCallable, Category = "YS | Part")
	void ResetForRun(const TArray<FName>& Characters);

	FYSInventorySaveState CaptureState() const;
	void RestoreState(const FYSInventorySaveState& State, const TArray<FName>& Characters);

	/** 빈 인벤토리 칸에 넣는다. 칸이 없거나 표에 없는 행이면 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Part")
	bool AddToInventory(FName PartRow);

	UFUNCTION(BlueprintPure, Category = "YS | Craft")
	int32 GetMaterial(FName Material) const { return Materials.FindRef(Material); }

	const TMap<FName, int32>& GetMaterials() const { return Materials; }

	/** 줍기 · 보상이 쓴다. 재료 표에 없는 행이거나 0 이하면 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Craft")
	bool AddMaterial(FName Material, int32 Amount);

	void AddMaterials(const TArray<FYSMaterialAmount>& Amounts);
	bool HasMaterials(const TArray<FYSMaterialAmount>& Amounts) const;

	/** 하나라도 모자라면 아무것도 빼지 않고 false. */
	bool SpendMaterials(const TArray<FYSMaterialAmount>& Amounts);

	UFUNCTION(BlueprintPure, Category = "YS | Shop")
	int32 GetRunCurrency() const { return RunCurrency; }

	/** 0 이하면 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Shop")
	bool AddRunCurrency(int32 Amount);

	/** 모자라면 빼지 않고 false. */
	bool SpendRunCurrency(int32 Amount);

	/** 레시피를 줍는다. 표에 없는 행이면 false. 이미 알아도 적는다. 귀환 때 환산한다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Craft")
	bool AddRunRecipe(FName RecipeRow);

	/** 이번 런에서 주운 레시피. 두 번 주웠으면 두 번 있다. */
	const TArray<FName>& GetRunRecipes() const { return RunRecipes; }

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
	void GetMemberEffects(int32 Member, TArray<FYSGameplayEffectHandler>& OutEffects) const;

	/** 대원이 낀 파츠가 이벤트마다 거는 효과. 같은 파츠를 두 칸에 끼웠으면 두 번 있다. */
	void GetMemberPassives(int32 Member, TArray<FYSPassiveEffectRow>& OutPassives) const;

	/** 대원이 낀 파츠가 입력마다 바꾸는 어빌리티. 같은 입력을 둘이 바꾸면 뒤 칸이 이긴다. */
	void GetMemberAbilityOverrides(int32 Member, TMap<FGameplayTag, TSubclassOf<UYSGameplayAbility>>& OutOverrides) const;

	/** 칸 종류가 맞고 그 대원이 쓸 수 있는 파츠인가. 빈 파츠는 어느 칸이든 받는다. */
	bool CanPlace(const FYSPartItem& Item, const FYSPartLocation& At) const;

	const FYSPartItem* GetItem(const FYSPartLocation& At) const;
	const FYSPartDefinition* FindDefinition(FName PartRow) const;
	const FYSMaterialDefinition* FindMaterial(FName Material) const;
	const FYSRecipeDefinition* FindRecipe(FName RecipeRow) const;
	const TArray<FYSPartItem>& GetPartSlots() const { return PartSlots; }
	int32 GetMemberCount() const { return Loadouts.Num(); }

	/** 화면을 다시 그릴 때. 새 런 · 이어 하기 · 플레이어 편집 모두 낸다. */
	FYSOnInventoryChanged OnInventoryChanged;

	/** 플레이어가 줍기 · 옮기기 · 버리기 · 분해 · 제작을 했을 때만. 런이 이것을 받아 저장한다. */
	FYSOnInventoryChanged OnInventoryEdited;

	/** 대원 한 명의 칸이 바뀌었을 때. 대원 스탯 컴포넌트가 받아 파츠 출처를 다시 건다. */
	FYSOnMemberPartsChanged OnMemberPartsChanged;

private :
	FYSPartItem* GetMutableItem(const FYSPartLocation& At);
	bool PlaceInInventory(FName PartRow);
	void NotifyEdited();

	UPROPERTY()
	TArray<FYSPartItem> PartSlots;

	UPROPERTY()
	TArray<FYSMemberLoadout> Loadouts;

	// 대원의 캐릭터 표 행. 번호가 Loadouts 와 같다. 런이 편성에서 넘기므로 저장하지 않는다.
	TArray<FName> MemberCharacters;

	TMap<FName, int32> Materials;
	TArray<FName> RunRecipes;
	int32 RunCurrency = 0;
};
