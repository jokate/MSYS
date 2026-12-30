// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Combat/YSGroggyRules.h"
#include "Combat/YSSwitchAbusePolicy.h"
#include "Data/YSDataStruct.h"
#include "General/YSStruct.h"
#include "Engine/DeveloperSettings.h"
#include "Growth/YSGrowthTypes.h"
#include "Input/Combo/YSComboData.h"
#include "Input/StateMachine/YSInputStates.h"
#include "Parts/YSPartTypes.h"
#include "StructUtils/InstancedStruct.h"
#include "YSDeveloperSettings.generated.h"

class UMaterialInterface;
class UYSCombatProfile;

/**
 *
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "YS Developer Settings"))
class MNYS_API UYSDeveloperSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public :
	UYSDeveloperSettings();

	virtual void PostInitProperties() override;

	static const FYSCommandSequence* GetCommandSequence(const FName& RowName);
	static const FYSDamageInfo* GetDamageInfo(const FName& RowName);

	static TArray<const FYSCommandSequence*> GetAllCommandSequences();

	// 에디터 전용 : 데미지 레지스트리에 등록된 모든 Row 이름을 반환합니다. (FName 프로퍼티의 meta=GetOptions 드롭다운 소스)
	UFUNCTION()
	static TArray<FName> GetDamageRowOptions();

	// 입력 상태 정의 표의 행 이름 (FName 프로퍼티의 meta=GetOptions 드롭다운 소스).
	UFUNCTION()
	static TArray<FName> GetInputStateOptions();

	/** 행 구조가 FYSInputStateDefinition 이 아니면 nullptr. */
	const UDataTable* GetInputStateTable() const;
	const FYSInputStateDefinition* FindInputStateDefinition(FName State) const;
	const FYSInputWindowRule* FindInputWindowRule(FName State) const;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Input", meta = (DisplayName = "입력 상태 정의 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSInputStateDefinition"))
	TSoftObjectPtr<UDataTable> InputStateTable;
	
public : 
	UPROPERTY(EditAnywhere, Config, Category = "JustAvoidGameplayEffect")
	TSubclassOf<class UGameplayEffect> JustAvoidGameplayEffect;
	
	UPROPERTY(EditAnywhere, Config, Category = "YS | StatInitEffect")
	TSubclassOf<class UGameplayEffect> StatInitEffect;
	
	UPROPERTY(EditAnywhere, Config, Category = "YS | StatDeriveEffect")
	TSubclassOf<class UGameplayEffect> StatDeriveEffect;

	float GetLevelHpScale(const UWorld* World) const;

	// 표에 없는 레벨은 1 — 체력을 바꾸지 않는다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Level", meta = (DisplayName = "레벨별 체력 배율"))
	TMap<TSoftObjectPtr<UWorld>, float> LevelHpScales;

	/** 행 구조가 FYSStageDefinition 이 아니면 nullptr. */
	const UDataTable* GetStageTable() const;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "스테이지 정의 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSStageDefinition"))
	TSoftObjectPtr<UDataTable> StageTable;

	/** 행 구조가 FYSPartDefinition 이 아니면 nullptr. */
	const UDataTable* GetPartTable() const;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Part", meta = (DisplayName = "파츠 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSPartDefinition"))
	TSoftObjectPtr<UDataTable> PartTable;

	// 대원 한 명의 칸. 순서가 칸 번호다. 빠른 장착은 이 순서로 빈 칸을 찾는다. 칸을 늘리고 줄이는 일은 여기서 끝난다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Part", meta = (DisplayName = "파츠 칸 배치"))
	TArray<EYSPartSlotKind> PartSlotLayout;

	// 밸런싱 항목이다 (07_RUN_GROWTH §0.3).
	UPROPERTY(EditAnywhere, Config, Category = "YS | Part", meta = (DisplayName = "인벤토리 칸 수", ClampMin = "1"))
	int32 PartInventoryCapacity = 12;

	/** 행 구조가 FYSMaterialDefinition 이 아니면 nullptr. */
	const UDataTable* GetMaterialTable() const;

	// 재료 종류를 늘리는 일은 이 표에 행 하나로 끝난다. 귀환 환산 값도 행마다 있다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Craft", meta = (DisplayName = "재료 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSMaterialDefinition"))
	TSoftObjectPtr<UDataTable> MaterialTable;

	/** 행 구조가 FYSRecipeDefinition 이 아니면 nullptr. */
	const UDataTable* GetRecipeTable() const;

	// 행 이름이 레시피 ID 이자 해금 ID 다. 본부에서 사는 레시피는 해금 표에도 같은 이름의 행을 둔다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Craft", meta = (DisplayName = "레시피 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSRecipeDefinition"))
	TSoftObjectPtr<UDataTable> RecipeTable;

	/** 행 구조가 FYSRunCurrencyDefinition 이 아니면 nullptr. */
	const UDataTable* GetRunCurrencyTable() const;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Loot", meta = (DisplayName = "런 재화 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSRunCurrencyDefinition"))
	TSoftObjectPtr<UDataTable> RunCurrencyTable;

	/** 행 구조가 FYSLootDefinition 이 아니면 nullptr. */
	const UDataTable* GetLootTable() const;

	// 행 하나 = 한 번 굴릴 묶음. 구역 정화 상자와 상점 매물이 행 이름으로 고른다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Loot", meta = (DisplayName = "뽑기 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSLootDefinition"))
	TSoftObjectPtr<UDataTable> LootTable;

	// 비어 있으면 정화한 구역에 상자를 놓지 못한다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Loot", meta = (DisplayName = "전리품 상자"))
	TSoftClassPtr<class AYSLootChest> LootChestClass;

	/** 행 구조가 FYSGrowthCardDefinition 이 아니면 nullptr. */
	const UDataTable* GetGrowthCardTable() const;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Growth", meta = (DisplayName = "증강 카드 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSGrowthCardDefinition"))
	TSoftObjectPtr<UDataTable> GrowthCardTable;

	// 레벨 L 에서 다음 레벨까지 = 첫 레벨업 경험치 + 증가량 × (L - 1).
	UPROPERTY(EditAnywhere, Config, Category = "YS | Growth", meta = (DisplayName = "첫 레벨업 경험치", ClampMin = "1"))
	int32 FirstLevelExperience = 200;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Growth", meta = (DisplayName = "레벨당 경험치 증가량", ClampMin = "0"))
	int32 LevelExperienceStep = 40;

	// 필드 대원이 받는 양을 1 로 본 후방 대원의 몫. 1 이면 모두 같고 0 이면 필드만 받는다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Growth", meta = (DisplayName = "후방 경험치 비율", ClampMin = "0", ClampMax = "1"))
	float BenchExperienceShare = 0.5f;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Growth", meta = (DisplayName = "한 번에 보이는 카드 수", ClampMin = "1"))
	int32 CardOfferCount = 3;

	// 번호가 이어서 넘긴 횟수다. 줄 수 - 1 이 누적 상한이다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Growth", meta = (DisplayName = "넘긴 횟수별 등급 확률"))
	TArray<FYSCardGradeOdds> CardGradeOdds;

	/** 행 구조가 FYSCharacterInfo 가 아니면 nullptr. */
	const UDataTable* GetCharacterTable() const;

	// 편성은 이 표의 행 이름으로 고른다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Run", meta = (DisplayName = "캐릭터 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSCharacterInfo"))
	TSoftObjectPtr<UDataTable> CharacterTable;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Run", meta = (DisplayName = "편성 인원 상한", ClampMin = "1"))
	int32 MaxSortieRosterSize = 3;

	/** 행 구조가 FYSUnlockDefinition 이 아니면 nullptr. */
	const UDataTable* GetUnlockTable() const;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Unlock", meta = (DisplayName = "해금 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSUnlockDefinition"))
	TSoftObjectPtr<UDataTable> UnlockTable;

	// 게임 인스턴스가 뜰 때 이미 열려 있는 해금 ID.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Unlock", meta = (DisplayName = "처음부터 열린 해금"))
	TArray<FName> StartingUnlocks;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Unlock", meta = (DisplayName = "메타 저장 슬롯 이름"))
	FString MetaSaveSlotName = TEXT("MetaSaveSlot");

	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "런 저장 슬롯 이름"))
	FString RunSaveSlotName = TEXT("RunSaveSlot");

	// 비어 있으면 런이 끝나도 그 맵에 머문다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Run", meta = (DisplayName = "본부 맵"))
	TSoftObjectPtr<UWorld> HQMap;

	// 런 끝 알림 뒤 본부 맵을 열기까지(초). 0 이면 바로 연다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Run", meta = (DisplayName = "런 끝 뒤 본부 복귀 대기", ClampMin = "0"))
	float RunEndReturnDelay = 3.f;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Run", meta = (DisplayName = "심층 진입 부활 체력 비율", ClampMin = "0.01", ClampMax = "1"))
	float AdvanceReviveHpRatio = 0.5f;

	// 표의 행이 이보다 적으면 있는 행만 쓴다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "런당 스테이지 수", ClampMin = "1"))
	int32 RunStageCount = 3;

	// 플레이어와 구역 자리 상자 사이 거리(cm).
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "구역 띄우는 거리", ClampMin = "0"))
	float ZoneLoadDistance = 3000.f;

	// 띄우는 거리보다 커야 경계에서 띄우고 내리기를 반복하지 않는다(cm).
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "구역 내리는 거리", ClampMin = "0"))
	float ZoneUnloadDistance = 4500.f;

	// 구역 하나의 위치를 이만큼 다시 뽑아도 거리나 지형이 안 맞으면 그 구역은 놓지 않는다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "구역 위치 다시 뽑기 횟수", ClampMin = "1"))
	int32 ZonePlacementTries = 300;

	// 지형 윗면에서 구역 레벨 원점까지(cm). 구역 레벨은 바닥 윗면이 원점 위 50 이라 5 만큼 떠서 지형과 면이 겹치지 않는다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "구역 원점 높이"))
	float ZoneGroundOffset = -45.f;

	// 비어 있으면 벽이 보이지 않는다. 막는 것은 그대로다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "구역 경계 머티리얼"))
	TSoftObjectPtr<UMaterialInterface> ZoneBoundaryMaterial;

	// 구역 자리 높이에서 위로(cm). 뛰어서 넘지 못할 만큼 높아야 한다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "구역 경계 높이", ClampMin = "100"))
	float ZoneBoundaryHeight = 1500.f;

	/** 행 구조가 FYSOutpostDefinition 이 아니면 nullptr. */
	const UDataTable* GetOutpostTable() const;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "거점 종류 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSOutpostDefinition"))
	TSoftObjectPtr<UDataTable> OutpostTable;

	// 수평 거리(cm). 구역이 달라도 잰다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "거점 간 최소 거리", ClampMin = "0"))
	float OutpostMinDistance = 1500.f;

	// 거점 하나의 위치를 이만큼 다시 뽑아도 최소 거리를 못 지키면 그 거점은 깔지 않는다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "거점 위치 다시 뽑기 횟수", ClampMin = "1"))
	int32 OutpostPlacementTries = 30;

	// 구역과 거점을 놓을 때 위아래로 이만큼 바닥을 찾는다(cm).
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "구역 · 거점 바닥 찾기 높이", ClampMin = "0"))
	float OutpostGroundTraceHeight = 5000.f;

	// 처치는 다음 틱에 바로 다시 본다. 거리처럼 알림이 없는 조건만 이 간격으로 본다(초).
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "스폰 조건 확인 간격", ClampMin = "0.05"))
	float SpawnConditionCheckInterval = 0.25f;

	// 스폰 범위에 내비메시가 없을 때만 위아래로 이만큼 바닥을 찾는다(cm).
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "스폰 바닥 찾기 높이", ClampMin = "0"))
	float SpawnGroundTraceHeight = 2000.f;

	// 플레이어나 먼저 나온 몬스터와 겹치면 이만큼 자리를 다시 뽑는다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "스폰 자리 다시 뽑기 횟수", ClampMin = "1"))
	int32 SpawnPlacementTries = 8;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "스폰 자리와 플레이어 최소 거리 (cm)", ClampMin = "0"))
	float SpawnMinPlayerDistance = 300.f;

	// 비우면 바닥 표시 없이 전조 시간만 기다린다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "스폰 전조"))
	TSubclassOf<class AYSTelegraphActor> SpawnTelegraphClass;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "스폰 전조 시간 (초)", ClampMin = "0"))
	float SpawnTelegraphTime = 0.8f;

	// 몬스터 캡슐 반지름에 곱한다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "스폰 전조 크기 배율", ClampMin = "0"))
	float SpawnTelegraphScale = 2.f;

	// 이 시간이 끝나야 콜리전이 켜지고 움직인다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "스폰 디졸브 시간 (초)", ClampMin = "0"))
	float SpawnDissolveTime = 0.6f;

	// 비어 있으면 정화 판정만 하고 큐는 내지 않는다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Stage", meta = (DisplayName = "「상황 종료」 큐", Categories = "GameplayCue"))
	FGameplayTag ZoneClearedCue;

#pragma region Combat
	bool ShouldOpenSwitchWindow(EYSSwitchTrigger Trigger) const;

	/** 상태별 덮어쓰기 중 ASC 가 처음 맞는 행의 정책, 없으면 기본 정책. nullptr 이면 제어하지 않는다. */
	const FYSSwitchAbusePolicy* ResolveSwitchAbusePolicy(const class UAbilitySystemComponent* ASC) const;

	const struct FYSSwitchEntryForm* FindSwitchEntryForm(FName RowName) const;

	/** 이 입력을 받는 형의 행 이름. InputTag 가 비었으면 무입력 형. 없으면 NAME_None. */
	FName FindSwitchEntryFormName(const FGameplayTag& InputTag) const;

	// 캐릭터 정의에 전투 프로필이 없을 때 쓴다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "기본 전투 프로필"))
	TSoftObjectPtr<UYSCombatProfile> DefaultCombatProfile;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "스위치 창을 여는 트리거"))
	EYSSwitchWindowTriggerRule SwitchWindowTriggerRule = EYSSwitchWindowTriggerRule::TargetSwitchOnly;

	// 입력 상태 Switch 로 바꾸는 GE (UYSInputStateGEComponent). 지속 시간이 곧 창 길이다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "스위치 창 GE"))
	TSubclassOf<class UGameplayEffect> SwitchWindowEffect;

	/** 스위치 창 GE 의 고정 지속(창 상한). 고정값으로 읽을 수 없으면 0. */
	float GetSwitchWindowDuration() const;

	/** 스위치 창 GE 가 바꾸는 입력 상태. GE 가 없으면 NAME_None. */
	FName GetSwitchWindowState() const;

	// 타겟 선택 창을 연 때부터 다시 열 수 있을 때까지. 0 이면 끔.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "타겟 선택 쿨 (초)", ClampMin = "0"))
	float TargetSelectCooldown = 6.f;

	/** 이 트리거로 연 창의 조기 닫기 조건. 없으면 창 GE 지속(상한)으로만 닫힌다. */
	const struct FYSSwitchWindowCloseCondition* FindSwitchWindowCloseCondition(EYSSwitchTrigger Trigger) const;

	// 트리거마다 창을 상한보다 먼저 닫을 조건. 항목이 없는 트리거는 상한까지 열린다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "스위치 창 조기 닫기 조건", BaseStruct = "/Script/MNYS.YSSwitchWindowCloseCondition", ExcludeBaseStruct))
	TMap<EYSSwitchTrigger, FInstancedStruct> SwitchWindowCloseConditions;

	// 이 입력에 묶인 어빌리티가 모두 쿨타임이면 그 트리거로는 창을 열지 않는다 (남용 기록 · 비용도 그대로). 항목이 없는 트리거는 늘 연다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "스위치 창이 받는 입력 (트리거별)"))
	TMap<EYSSwitchTrigger, FGameplayTagContainer> SwitchWindowInputs;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "스위치 남용 제어", BaseStruct = "/Script/MNYS.YSSwitchAbusePolicy", ExcludeBaseStruct))
	FInstancedStruct SwitchAbusePolicy;

	// 위에서부터 처음 맞는 행이 기본 정책을 대신한다. 비어 있으면 어떤 상태에서도 기본 정책이다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "스위치 남용 제어 — 상태별 덮어쓰기"))
	TArray<FYSSwitchAbusePolicyOverride> SwitchAbusePolicyOverrides;

	// 트리거별이면 타겟 선택으로 연 창의 쿨이 태그 스위치 어택을 막지 않는다 (반대도 같다).
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "스위치 남용 기록 범위"))
	EYSSwitchAbuseScope SwitchAbuseScope = EYSSwitchAbuseScope::PerTrigger;

	// 행 = 진입기 형 (FYSSwitchEntryForm). 세 형이 진입기 모션 1개를 같이 쓰고 이 표만 다르다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "스위치 어택 진입기 형 표", RequiredAssetDataTags = "RowStructure=/Script/MNYS.YSSwitchEntryForm"))
	TSoftObjectPtr<UDataTable> SwitchEntryFormTable;

	// 등급의 임팩트 행. 없거나 None 이면 nullptr — 임팩트 없음.
	const FYSImpactProfile* GetImpactProfile(EYSImpactGrade Grade) const;

	// 스위치 창이 열린 순간(타겟 바꿈)의 임팩트 등급. 트리거가 표에 없으면 None.
	EYSImpactGrade GetSwitchWindowImpact(EYSSwitchTrigger Trigger) const;

	// 표에 없는 등급은 코드 기본값.
	const FYSStaggerRule& GetStaggerRule(EYSStaggerGrade Grade) const;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "경직 등급 규칙 (등급별)"))
	TMap<EYSStaggerGrade, FYSStaggerRule> StaggerRules;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "타겟 높이 · 방향 구간 경계"))
	FYSTargetBandRules TargetBandRules;

	// 피해 행의 임팩트 칸이 여기의 등급을 고른다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "[용어 제안] 임팩트 행 (등급별)"))
	TMap<EYSImpactGrade, FYSImpactProfile> ImpactProfiles;

	// 스위치 창이 열린 순간(타겟 선택 · 태그 교대) 걸 임팩트 등급. 표에 없는 트리거는 임팩트 없음.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "[용어 제안] 타겟 바꿈 임팩트 (트리거별)"))
	TMap<EYSSwitchTrigger, EYSImpactGrade> SwitchWindowImpact;

	// 패시브 상대평가를 가진 공격자가 자기보다 HP 비율이 높은 대상을 칠 때 곱한다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "상대평가 피해 배율", ClampMin = "0"))
	float RelativeEvaluationBonus = 1.15f;

	// 입력 창이 닫히는 신호가 오지 않아도 이 시간이 지나면 무입력 형으로 나간다. 스위치 창 GE 길이와 맞춘다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "진입기 입력 창 상한 (초)", ClampMin = "0"))
	float SwitchEntryInputWindowLimit = 0.5f;

	// 공격 예고 구간이 이보다 짧으면 경고 로그를 낸다. 0 이면 검사하지 않는다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Combat", meta = (DisplayName = "공격 예고 최소 시간 (초)", ClampMin = "0"))
	float AttackTelegraphMinDuration = 0.45f;
#pragma endregion

#pragma region Squad
	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "태그 쿨타임 (초)", ClampMin = "0"))
	float TagCooldown = 8.f;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "태그 게이지 최대", ClampMin = "0"))
	float MaxTagGauge = 3.f;

	// 아래 수급량은 스쿼드가 2인 이상일 때만 들어오고, 필드 대원의 TagGaugeRate 를 곱한다. 적중 세 가지는 맞은 적마다 센다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "게이지 수급: 공격 적중", ClampMin = "0"))
	float TagGaugeGainOnHit = 0.02f;

	// 캐릭터 어빌리티 데이터의 스킬 목록에 든 어빌리티의 적중이다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "게이지 수급: 스킬 적중", ClampMin = "0"))
	float TagGaugeGainOnSkillHit = 0.05f;

	// 플레이백 노드의 "콤보 막타" 가 켜진 노드의 적중이다. 스킬 적중보다 먼저 본다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "게이지 수급: 콤보 최종타 적중", ClampMin = "0"))
	float TagGaugeGainOnComboFinisherHit = 0.08f;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "게이지 수급: 피격", ClampMin = "0"))
	float TagGaugeGainOnDamaged = 0.05f;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "게이지 수급: 처치", ClampMin = "0"))
	float TagGaugeGainOnKill = 0.15f;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "게이지 수급: 교전 종료", ClampMin = "0"))
	float TagGaugeGainOnZoneCleared = 0.4f;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "게이지 수급: 저스트 회피", ClampMin = "0"))
	float TagGaugeGainOnJustAvoid = 0.5f;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "스위치 어택 게이지 소모", ClampMin = "0"))
	float SwitchAttackCost = 1.f;

	// 교대 키를 이보다 오래 쥐면 진입기 교대, 그 전에 떼면 일반 교대다. 0 이면 누른 순간 일반 교대만 한다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "교대 홀드 시간 (초)", ClampMin = "0"))
	float TagSwapHoldTime = 0.25f;

	// 진입기 교대끼리의 스쿼드 공용 쿨. 태그 쿨타임과 따로 돈다. 0 이면 끔.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "교대 진입기 쿨 (초)", ClampMin = "0"))
	float SwitchEntryCooldown = 4.f;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "교대 카메라 블렌드 (초)", ClampMin = "0"))
	float TagSwapCameraBlendTime = 0.15f;

	// 교대 때 들어오는 대원에게 건다. 교대 무적은 이 GE 가 Invincible 태그를 주는 길이다. 비면 아무것도 걸지 않는다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Squad", meta = (DisplayName = "교대 진입 GE"))
	TSubclassOf<class UGameplayEffect> TagSwapEnterEffect;
#pragma endregion

#pragma region AI
	// 비어 있으면 손잡이 클래스 기본값을 쓴다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | AI", meta = (DisplayName = "전투 지휘자 손잡이"))
	TSoftObjectPtr<class UYSConductorTuning> ConductorTuning;
#pragma endregion

#pragma region Monster
	// 종 행이 있는 몬스터의 HP 에 (1 + 위협도 × 계수) 를 곱한다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Monster", meta = (DisplayName = "위협도 HP 계수", ClampMin = "0"))
	float RiftAlertHpCoefficient = 0.06f;

	// 종 행이 있는 몬스터의 근접 · 원거리 피해에 (1 + 위협도 × 계수) 를 곱한다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Monster", meta = (DisplayName = "위협도 피해 계수", ClampMin = "0"))
	float RiftAlertDamageCoefficient = 0.035f;
#pragma endregion

#pragma region Echo
	UPROPERTY(EditAnywhere, Config, Category = "YS | Echo", meta = (DisplayName = "분신 캡슐 콜리전 프로필"))
	FName EchoCollisionProfile = TEXT("EchoBody");
#pragma endregion

#pragma region Navigation
	// 위치를 NavMesh 에 붙일 때 위아래로 찾는 거리.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Navigation", meta = (DisplayName = "내비 투영 높이 (cm)", ClampMin = "0"))
	float NavProjectionMaxHeight = 10000.f;
#pragma endregion

#pragma region Animation
	// 이동 방향 각(절댓값)이 이 이하면 정면, 후면 하한 이상이면 후면, 사이는 좌우.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Animation", meta = (DisplayName = "정면 판정 상한 (도)", ClampMin = "0", ClampMax = "180"))
	float FrontwardMaxAngle = 65.f;

	UPROPERTY(EditAnywhere, Config, Category = "YS | Animation", meta = (DisplayName = "후면 판정 하한 (도)", ClampMin = "0", ClampMax = "180"))
	float BackwardMinAngle = 115.f;
#pragma endregion

#pragma region Input
	UPROPERTY(EditAnywhere, Config, Category = "YS | Input", meta = (DisplayName = "입력 저장 슬롯 이름"))
	FString InputSaveSlotName = TEXT("InputSaveSlot");

	// Block.Input.Action 동안에도 막지 않는 원본 입력.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Input", meta = (DisplayName = "특수기 (부분 막기 통과)", Categories = "Input"))
	FGameplayTagContainer ActionBlockPassInputs;

	// 0 이면 끔.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Input", meta = (DisplayName = "선입력 유지 (초)", ClampMin = "0"))
	float InputBufferTime = 0.33f;
#pragma endregion

#pragma region Sequence
	UPROPERTY(EditAnywhere, Config, Category = "YS | Sequence", meta = (DisplayName = "시전자 바인딩 태그"))
	FName SequenceInstigatorBindingTag = TEXT("Player");

	// 시퀀스에 이 태그의 바인딩이 있을 때만 대상을 붙인다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Sequence", meta = (DisplayName = "대상 바인딩 태그"))
	FName SequenceTargetBindingTag = TEXT("Enemy");
#pragma endregion

#pragma region Groggy
	// 몬스터에 그로기 프로필이 없을 때 쓴다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Groggy", meta = (DisplayName = "기본 그로기 규칙"))
	FYSGroggyRules DefaultGroggyRules;

	// 기본은 UYSGE_GroggyBreak. Cue 등을 더하려면 그 BP 파생으로 바꾼다.
	UPROPERTY(EditAnywhere, Config, Category = "YS | Groggy", meta = (DisplayName = "브레이크 GE"))
	TSubclassOf<class UGameplayEffect> GroggyBreakEffect;
#pragma endregion

private : 
	template <class T>
	static const T* GetRegistryData(const FName& RegistryName, const FName& RowName);
	
	template <class T>
	static TArray<const T*> GetAllRegistryData(const FName& RegistryName);
	
protected :
	UPROPERTY(EditAnywhere, Config, Category = "Data Registry")
	FName CommandRegistryName;

	UPROPERTY(EditAnywhere, Config, Category = "Data Registry")
	FName DamageRegistryName;
	
};
