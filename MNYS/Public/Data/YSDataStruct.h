

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "General/YSEnum.h"
#include "StructUtils/InstancedStruct.h"
#include "StateTreeReference.h"
#include "YSDataStruct.generated.h"

/** 프로젝트 규칙: 이 프로젝트는 DataRegistry 를 기반으로 한다. */

class UAnimSequenceBase;
class UNiagaraSystem;
class UGameplayEffect;
class UYSCombatProfile;
class UYSGroggyProfile;
class AYSOutpost;

UENUM(BlueprintType)
enum class EYSDamageType : uint8
{
	None,
	Range,
	Melee,
};

USTRUCT()
struct FYSTableRowBase : public FTableRowBase
{
	GENERATED_BODY()

#if WITH_EDITOR
	virtual void OnDataTableChanged(const UDataTable* InDataTable, const FName InRowName) override;
#endif
};

// Purpose : 데미지 처리를 위한, 데이터 ( 어빌리티에 대한 데미지 정보를 근간으로 합니다. )
USTRUCT()
struct FYSDamageInfo : public FTableRowBase
{
	GENERATED_BODY()
	
public :
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float DamageMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float AdditiveTrueDamage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EYSDamageType DamageType = EYSDamageType::None;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FGameplayTag HitTag;

	// 1타의 그로기 피해. 그로기 게이지가 없는 대상에는 아무 일도 없다. 대상 프로필의 받는 그로기 피해 배율을 곱한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "1타 그로기 피해", ClampMin = "0"))
	float GroggyDamage = 0.f;

	// 대상이 이 태그를 가지면 그 배율을 곱한다 (예: 스위치 어택 행에 State.Groggy.Broken → 1.2). 여럿 맞으면 모두 곱한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "대상 상태 태그별 피해 배율"))
	TMap<FGameplayTag, float> TargetStateMultipliers;

	// 등급 0 · 1 은 그로기 게이지가 없어 다른 반응(경직 종류)을 줄 때 쓴다. 비우면 이 행 그대로.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "등급 0·1 대체 피해 행", GetOptions = "MNYS.YSDeveloperSettings.GetDamageRowOptions"))
	FName LightGradeDamageRow = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UNiagaraSystem> HitEffect;
	
	// 공격 1회가 맞았을 때 거는 임팩트 행(YS Developer Settings 의 등급). None 이면 임팩트 없음.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "임팩트"))
	EYSImpactGrade Impact = EYSImpactGrade::None;

	// 폐기 예정. 값만 남겨 두고 재생하지 않는다 (셰이크는 임팩트 행이 맡는다).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "(폐기) 피격 카메라 셰이크"))
	TSubclassOf<UCameraShakeBase> HitCameraShake;
	
	UPROPERTY(EditAnywhere, meta = (DisplayName = "히트 이벤트", BaseStruct = "/Script/MNYS.YSDamageEffectBase", ExcludeBaseStruct))
	TArray<FInstancedStruct> DamageEffects;
};


USTRUCT()
struct FYSSkillInfo : public FTableRowBase
{
	GENERATED_BODY()
	
public : 
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Cooldown")
	bool bHasCooldown = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Cooldown = 0.f;

	// 2 이상이면 충전형이다. 충전마다 Cooldown 초에 한 칸씩 찬다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Cooldown", meta = (DisplayName = "최대 충전 수", ClampMin = "1", EditCondition = "bHasCooldown"))
	int32 MaxCharges = 1;

	// 같은 이름을 적은 행끼리 쿨다운을 같이 센다. 어빌리티가 바뀌어도 쿨다운이 이어진다. 비면 어빌리티마다 따로 센다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Cooldown", meta = (DisplayName = "쿨다운 묶음", EditCondition = "bHasCooldown"))
	FName CooldownGroup;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Type")
	EYSSkillType SkillType = EYSSkillType::Basic;
};

USTRUCT(BlueprintType)
struct FYSStatBlock
{
	GENERATED_BODY()
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS|Stat", meta = (ClampMin = "1", ClampMax = "10"))
	int32 HP = 5;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS|Stat", meta = (ClampMin = "1", ClampMax = "10"))
	int32 MEL = 5;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS|Stat", meta = (ClampMin = "1", ClampMax = "10"))
	int32 RNG = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS|Stat", meta = (ClampMin = "1", ClampMax = "10"))
	int32 AGI = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS|Stat", meta = (ClampMin = "1", ClampMax = "10"))
	int32 SYN = 5;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS|Stat", meta = (ClampMin = "1", ClampMax = "10"))
	int32 SCL = 5;
};

USTRUCT()
struct FYSCharacterInfo : public FTableRowBase
{
	GENERATED_BODY()
	
public : 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Identity")
	FGameplayTag CharacterTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Identity")
	FText DisplayName;

	// 편성 화면에 나오는 캐릭터 소개. 비우면 자리를 접는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Identity", meta = (DisplayName = "설명", MultiLine = true))
	FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Identity")
	TObjectPtr<UTexture2D> Portrait;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Identity")
	TSubclassOf<APawn> PawnClass;

	// 편성 화면에서 모델이 나올 때 한 번 하는 모션. 끝 자세가 대기 모션의 첫 자세와 같아야 튀지 않는다. 비우면 바로 대기한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Identity", meta = (DisplayName = "편성 화면 준비 모션"))
	TObjectPtr<UAnimSequenceBase> RosterReadyAnimation;

	// 준비 모션 뒤에 반복한다. 비우면 기본 자세로 선다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Identity", meta = (DisplayName = "편성 화면 대기 모션"))
	TObjectPtr<UAnimSequenceBase> RosterIdleAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Stat")
	FYSStatBlock Stats;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Stat", meta = (DisplayName = "최대 원거리 공격 횟수"))
	int32 MaxRangeAttackCount = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Stat", meta = (DisplayName = "자원 충전 이펙트"))
	TSubclassOf<UGameplayEffect> ResourceRechargeEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Stat", meta = (DisplayName = "처치 시 자원 회복량", ClampMin = "0"))
	int32 ResourceOnKill = 0;

	// 비우면 YS Developer Settings 의 기본 전투 프로필을 쓴다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "YS | Combat", meta = (DisplayName = "전투 프로필"))
	TObjectPtr<UYSCombatProfile> CombatProfile;
};

/** 몬스터 종 하나. 숫자 칸은 위협도 배율을 곱해 UYSGE_MonsterStatInit 으로 넣는다. */
USTRUCT()
struct FYSMonsterSpecies : public FTableRowBase
{
	GENERATED_BODY()

public :
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stat", meta = (DisplayName = "표시 이름"))
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stat", meta = (DisplayName = "HP", ClampMin = "1"))
	float MaxHp = 100.f;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stat", meta = (DisplayName = "근접 피해", ClampMin = "0"))
	float MeleeAttackDmg = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stat", meta = (DisplayName = "원거리 피해", ClampMin = "0"))
	float RangedAttackDmg = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stat", meta = (DisplayName = "피해감소율", ClampMin = "0", ClampMax = "1"))
	float DefenseRate = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Growth", meta = (DisplayName = "경험치", ClampMin = "0"))
	int32 Experience = 10;

	// 0 이면 BP 이동 컴포넌트 값을 쓴다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stat", meta = (DisplayName = "이동 속도", ClampMin = "0"))
	float MoveSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Combat", meta = (DisplayName = "경직 등급"))
	EYSStaggerGrade StaggerGrade = EYSStaggerGrade::Soft;

	// 경직 등급 2 에서만 쓴다. 비우면 YS Developer Settings 의 기본 그로기 규칙.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Combat", meta = (DisplayName = "그로기 프로필"))
	TObjectPtr<UYSGroggyProfile> GroggyProfile;

	// 공통 트리의 AI.Flow 링크 자리를 덮어쓴다. 비우면 링크 자리의 기본 흐름. 파라미터 묶음이 ST_Flow_Wander 와 같아야 한다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | AI", meta = (DisplayName = "판단 흐름", Schema = "/Script/GameplayStateTreeModule.StateTreeAIComponentSchema"))
	FStateTreeReference FlowStateTree;

	// 쓸 스킬을 기다리는 동안 타깃과 벌리는 거리.
	UPROPERTY(EditDefaultsOnly, Category = "YS | AI", meta = (DisplayName = "대기 거리 (cm)"))
	FFloatInterval WaitDistance = FFloatInterval(450.f, 750.f);
};

/** 스테이지 하나에 역할이 같은 구역을 몇 개, 어떤 레벨로 놓을지. */
USTRUCT()
struct FYSZoneGroup
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "역할"))
	EYSZoneRole Role = EYSZoneRole::Normal;

	// 다 쓰기 전에는 같은 레벨을 다시 뽑지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "후보 구역 레벨"))
	TArray<TSoftObjectPtr<UWorld>> ZoneLevels;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "최소", ClampMin = "0"))
	int32 MinCount = 1;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "최대", ClampMin = "0"))
	int32 MaxCount = 1;

	// 플레이어 시작 지점에서 구역 가운데까지(cm).
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "시작점에서 최소 거리", ClampMin = "0"))
	float MinStartDistance = 6000.f;

	// 비우면 정화해도 상자가 없다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "정화 보상 (뽑기 표의 행)"))
	FName LootRow;
};

/** 거점 종류 표의 행. 행 이름이 거점 종류다. */
USTRUCT()
struct FYSOutpostDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "거점 액터"))
	TSoftClassPtr<AYSOutpost> OutpostClass;

	// 이 거점을 처리하면 위협도에 더한다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "위협도 증가량", ClampMin = "0"))
	int32 ThreatIncrease = 1;
};

/** 스테이지 하나에 거점 종류 하나를 몇 개 깔지. */
USTRUCT()
struct FYSOutpostQuota
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "거점 종류 (거점 종류 표의 행)"))
	FName OutpostRow;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "최소", ClampMin = "0"))
	int32 MinCount = 0;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "최대", ClampMin = "0"))
	int32 MaxCount = 1;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "가중치", ClampMin = "0"))
	float Weight = 1.f;

	// 거점을 뽑을 때 함께 굴린다. 비우면 아이템이 없는 거점이다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "아이템 묶음 (뽑기 표의 행)"))
	FName LootRow;
};

/** 스테이지 정의 표의 행. 구역의 수와 종류와 위치는 스테이지 맵이 처음 열릴 때 뽑는다. */
USTRUCT()
struct FYSStageDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "스테이지 맵"))
	TSoftObjectPtr<UWorld> StageMap;

	// 보스방이 없으면 클리어되지 않는다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "구역 묶음"))
	TArray<FYSZoneGroup> ZoneGroups;

	// 구역 가운데가 놓이는 범위(월드 cm).
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "구역 범위 최소"))
	FVector2D ZoneAreaMin = FVector2D::ZeroVector;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "구역 범위 최대"))
	FVector2D ZoneAreaMax = FVector2D::ZeroVector;

	// 가운데끼리 재는 수평 거리(cm). 자리 상자의 대각선보다 짧으면 구역이 겹친다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "구역 간 최소 거리", ClampMin = "5700"))
	float ZoneMinDistance = 14000.f;

	// 이 스테이지 보스를 깨면 런 영수증에 더한다. 귀환하거나 런을 깨야 남는다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "귀환 재화", ClampMin = "0"))
	int32 ReturnCurrency = 0;

	// 종류마다 최소만큼 먼저 깔고, 총량까지 가중치로 더 뽑는다.
	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "거점 종류별 개수"))
	TArray<FYSOutpostQuota> Outposts;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "거점 총량 최소", ClampMin = "0"))
	int32 OutpostTotalMin = 6;

	UPROPERTY(EditDefaultsOnly, Category = "YS | Stage", meta = (DisplayName = "거점 총량 최대", ClampMin = "0"))
	int32 OutpostTotalMax = 9;
};

/** 해금 표의 행. 행 이름이 해금 ID 다 — 캐릭터면 캐릭터 표의 행 이름. */
USTRUCT()
struct FYSUnlockDefinition : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, Category = "YS | Unlock", meta = (DisplayName = "재화 가격", ClampMin = "0"))
	int32 Price = 0;
};