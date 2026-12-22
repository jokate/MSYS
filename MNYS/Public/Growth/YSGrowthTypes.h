#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "YSGrowthTypes.generated.h"

class UGameplayEffect;

/** 증강 카드 등급. 낮은 등급부터 적는다. */
UENUM(BlueprintType)
enum class EYSCardGrade : uint8
{
	Common		UMETA(DisplayName = "일반"),
	Rare		UMETA(DisplayName = "희귀"),
	Epic		UMETA(DisplayName = "영웅"),
	Legendary	UMETA(DisplayName = "레전드"),
};

/** 증강 카드 표의 행. 오르고 내리는 스탯은 모두 Effect 의 Modifiers 에 적는다. */
USTRUCT(BlueprintType)
struct MNYS_API FYSGrowthCardDefinition : public FTableRowBase
{
	GENERATED_BODY()

public :
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Growth", meta = (DisplayName = "표시 이름"))
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Growth", meta = (DisplayName = "등급"))
	EYSCardGrade Grade = EYSCardGrade::Common;

	// 폰이 바뀔 때마다 다시 걸므로 지속 시간이 무한이어야 한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Growth", meta = (DisplayName = "효과"))
	TSoftClassPtr<UGameplayEffect> Effect;

	// 대원 한 명이 한 런에 고를 수 있는 횟수. 다 고른 카드는 그 대원의 뽑기에서 빠진다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Growth", meta = (DisplayName = "최대 중첩", ClampMin = "1"))
	int32 MaxPicks = 1;
};

/** 넘긴 횟수 하나의 등급별 가중치. */
USTRUCT()
struct MNYS_API FYSCardGradeOdds
{
	GENERATED_BODY()

public :
	UPROPERTY(EditAnywhere, Category = "YS | Growth", meta = (DisplayName = "등급별 가중치", ClampMin = "0"))
	TMap<EYSCardGrade, float> Weights;
};

/** 대원 한 명의 런 중 성장. */
USTRUCT()
struct MNYS_API FYSMemberGrowth
{
	GENERATED_BODY()

public :
	UPROPERTY()
	int32 Level = 1;

	UPROPERTY()
	int32 Experience = 0;

	// 레벨은 올랐고 아직 고르거나 넘기지 않은 횟수.
	UPROPERTY()
	int32 PendingChoices = 0;

	UPROPERTY()
	int32 SkipCount = 0;

	// 제시한 카드도 저장한다. 화면을 닫거나 게임을 껐다 켜서 다시 뽑을 수 없다.
	UPROPERTY()
	TArray<FName> OfferedCards;

	// 고른 순서. 같은 카드를 두 번 고르면 두 줄이다.
	UPROPERTY()
	TArray<FName> PickedCards;
};

/** 성장 서브시스템의 런 중 상태. 런 저장에 그대로 넣는다. */
USTRUCT()
struct MNYS_API FYSGrowthSaveState
{
	GENERATED_BODY()

public :
	// 번호가 런 편성 번호다. 파츠의 대원 번호와 같다.
	UPROPERTY()
	TArray<FYSMemberGrowth> Members;
};
