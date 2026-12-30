#pragma once

#include "CoreMinimal.h"
#include "Data/YSAbilityDataAsset.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Parts/YSCraftTypes.h"
#include "Parts/YSItemTypes.h"
#include "YSPartTypes.generated.h"

class UTexture2D;
class UYSGameplayAbility;

/** 파츠가 들어가는 칸 종류. 대원 한 명의 칸 배치는 개발자 설정 PartSlotLayout 이 정한다. */
UENUM(BlueprintType)
enum class EYSPartSlotKind : uint8
{
	Head,
	Body,
	Legs,
	Feet,
	Weapon,
	WeaponPart,
	Ultimate,
};

/** 파츠 등급 (GEMINI Q22). */
UENUM(BlueprintType)
enum class EYSPartGrade : uint8
{
	Common		UMETA(DisplayName = "일반"),
	Rare		UMETA(DisplayName = "희귀"),
	Legendary	UMETA(DisplayName = "전설"),
};

/** 파츠 표의 행 하나. 같은 행을 여러 개 주울 수 있다. 이름 · 아이콘은 부모가 갖는다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSPartDefinition : public FYSItemDefinition
{
	GENERATED_BODY()

public :
	/** 빈 인벤토리 칸에 Amount 개까지 넣는다. 칸이 모자라면 들어간 만큼만 받는다. */
	virtual int32 Collect(UGameInstance& GameInstance, FName Row, int32 Amount) const override;

	/** 쓰는 캐릭터가 출격 스쿼드에 있거나 공용이면 true. */
	virtual bool IsLootCandidate(const FYSLootContext& Context, FName Row) const override;

	virtual TOptional<EYSPartGrade> GetLootGrade() const override { return Grade; }

	virtual bool HasRoom(const UGameInstance& GameInstance) const override;

	/** 공용이거나 Character 의 것이면 true. Character 는 캐릭터 표의 행 이름이다. */
	bool IsUsableBy(FName Character) const { return OwnerCharacter.IsNone() || OwnerCharacter == Character; }

#if WITH_EDITOR
	/** 고른 효과가 요구하는 수치 칸을 맞춘다. */
	virtual void OnDataTableChanged(const UDataTable* InDataTable, const FName InRowName) override;

	/** 데이터 검사와 자동 테스트가 부른다. 수치가 0 이거나 지속 시간이 맞지 않는 효과를 잡는다. */
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Part", meta = (DisplayName = "칸 종류"))
	EYSPartSlotKind SlotKind = EYSPartSlotKind::Head;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Part", meta = (DisplayName = "등급"))
	EYSPartGrade Grade = EYSPartGrade::Common;

	// 캐릭터 표의 행 이름. 비우면 공용이다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Part", meta = (DisplayName = "쓰는 캐릭터"))
	FName OwnerCharacter;

	// 분해하면 받는 재료. 여러 종류를 여러 개 적는다. 비우면 분해해도 재료가 없다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Part", meta = (DisplayName = "분해 재료"))
	TArray<FYSMaterialAmount> DismantleMaterials;

	// 끼운 동안 거는 효과. 뺄 때 핸들로 지우므로 지속 시간이 무한이어야 한다. 배율은 4% 늘리면 1.04, 4% 줄이면 0.96 으로 적는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Part", meta = (DisplayName = "장착 효과"))
	TArray<FYSGameplayEffectHandler> Effects;

	// 끼운 동안 이벤트가 올 때 거는 효과. 다시 오면 겹치지 않고 시간을 새로 잰다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Part", meta = (DisplayName = "이벤트 효과"))
	TArray<FYSPassiveEffectRow> PassiveEffects;

	// 끼운 동안 이 입력에 묶인 어빌리티를 바꾼다. 빼면 원래 어빌리티로 돌아간다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Part", meta = (DisplayName = "입력별 어빌리티 교체"))
	TMap<FGameplayTag, TSoftClassPtr<UYSGameplayAbility>> AbilityOverrides;
};

/** 파츠 한 개. 빈 칸이면 PartRow 가 None 이다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSPartItem
{
	GENERATED_BODY()

public :
	UPROPERTY(BlueprintReadOnly, Category = "YS | Part")
	FName PartRow;

	bool IsEmpty() const { return PartRow.IsNone(); }
};

/** 대원 한 명이 낀 파츠. 칸 번호는 PartSlotLayout 번호와 같다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSMemberLoadout
{
	GENERATED_BODY()

public :
	UPROPERTY(BlueprintReadOnly, Category = "YS | Part")
	TArray<FYSPartItem> Slots;
};

/** 파츠 한 개가 있는 자리. Member 가 INDEX_NONE 이면 인벤토리 칸이다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSPartLocation
{
	GENERATED_BODY()

public :
	FYSPartLocation() = default;
	FYSPartLocation(int32 InMember, int32 InIndex) : Member(InMember), Index(InIndex) {}

	UPROPERTY(BlueprintReadWrite, Category = "YS | Part")
	int32 Member = INDEX_NONE;

	UPROPERTY(BlueprintReadWrite, Category = "YS | Part")
	int32 Index = INDEX_NONE;

	bool IsInventory() const { return Member == INDEX_NONE; }
	bool IsSet() const { return Index != INDEX_NONE; }
	bool operator==(const FYSPartLocation& Other) const { return Member == Other.Member && Index == Other.Index; }
};

/** 런 저장에 넣는 인벤토리 상태. */
USTRUCT()
struct MNYS_API FYSInventorySaveState
{
	GENERATED_BODY()

public :
	UPROPERTY()
	TArray<FYSPartItem> PartSlots;

	UPROPERTY()
	TArray<FYSMemberLoadout> Loadouts;

	UPROPERTY()
	TArray<FYSMaterialAmount> Materials;

	// 이번 런에서 주운 레시피. 같은 레시피를 두 번 주우면 두 번 적는다.
	UPROPERTY()
	TArray<FName> RunRecipes;

	UPROPERTY()
	int32 RunCurrency = 0;
};
