#pragma once

#include "CoreMinimal.h"
#include "Parts/YSCraftTypes.h"
#include "Parts/YSPartTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "YSCraftSubsystem.generated.h"

class UYSPartSubsystem;
struct FYSRunReceipt;

DECLARE_MULTICAST_DELEGATE(FYSOnCraftChanged);

/**
 * 런 동안의 재료와 주운 레시피를 맡고, 분해 · 제작 · 귀환 환산을 한다.
 * 파츠를 빼고 넣는 일은 파츠 서브시스템에 맡긴다. 파츠 서브시스템은 재료 · 레시피를 모른다.
 */
UCLASS()
class MNYS_API UYSCraftSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public :
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 재료와 주운 레시피를 비운다. 새 런 · 런 끝에 부른다. */
	void ResetForRun();

	FYSCraftSaveState CaptureState() const;
	void RestoreState(const FYSCraftSaveState& State);

	UFUNCTION(BlueprintPure, Category = "YS | Craft")
	int32 GetMaterial(FName Material) const { return Materials.FindRef(Material); }

	const TMap<FName, int32>& GetMaterials() const { return Materials; }

	/** 줍기 · 보상이 쓴다. 재료 표에 없는 행이거나 0 이하면 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Craft")
	bool AddMaterial(FName Material, int32 Amount);

	/** 레시피를 줍는다. 표에 없는 행이면 false. 이미 알아도 적는다. 귀환 때 환산한다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Craft")
	bool AddRunRecipe(FName RecipeRow);

	/** 해금한 레시피(처음부터 열린 해금 포함) · 이번 런에서 주운 레시피. */
	bool IsRecipeKnown(FName RecipeRow) const;

	/** 아는 레시피를 레시피 표 순서로. */
	void GetKnownRecipes(TArray<FName>& OutRecipes) const;

	/** At 의 파츠를 분해하면 받는 재료. 빈 칸이면 nullptr. 받는 재료가 없는 파츠면 빈 배열. */
	const TArray<FYSMaterialAmount>* GetDismantleYield(const FYSPartLocation& At) const;

	/** 확인 없이 바로 분해한다 (Design 03). 낀 파츠도 분해한다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Craft")
	bool Dismantle(const FYSPartLocation& At);

	EYSCraftBlock GetCraftBlock(FName RecipeRow) const;

	/** 재료를 내고 파츠를 인벤토리에 넣는다. 막혔으면 아무것도 바꾸지 않고 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Craft")
	bool Craft(FName RecipeRow);

	/**
	 * 런이 끝날 때 영수증을 채운다. 남은 재료와 이미 연 레시피는 재화로 바꾸고, 새 레시피는 해금할 목록에 넣는다.
	 * 환산 규칙은 이 함수 한 곳에 있다. 값은 재료 표 · 레시피 표 행에 있다.
	 */
	void FillReturnReceipt(FYSRunReceipt& Receipt) const;

	const FYSRecipeDefinition* FindRecipe(FName RecipeRow) const;
	const FYSMaterialDefinition* FindMaterial(FName Material) const;

	/** 화면을 다시 그릴 때. 새 런 · 이어 하기 · 플레이어 편집 모두 낸다. */
	FYSOnCraftChanged OnCraftChanged;

	/** 플레이어가 줍기 · 분해 · 제작을 했을 때만. 런이 이것을 받아 저장한다. */
	FYSOnCraftChanged OnCraftEdited;

private :
	UYSPartSubsystem* GetParts() const;
	bool HasMaterials(const TArray<FYSMaterialAmount>& Amounts) const;

	/** Sign 이 1 이면 더하고 -1 이면 뺀다. 0 이 된 재료는 지운다. */
	void ApplyMaterials(const TArray<FYSMaterialAmount>& Amounts, int32 Sign);
	void NotifyEdited();

	TMap<FName, int32> Materials;
	TArray<FName> RunRecipes;
};
