// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "YSEnum.h"
#include "Data/YSTransformPolicy.h"
#include "YSStruct.generated.h"


class AYSTelegraphActor;
struct FGameplayEventData;
class UCameraShakeBase;
class ULevelSequence;
class UYSAbilityTriggerPayload;
class UYSGameplayAbility;



USTRUCT(BlueprintType)
struct FYSGrantedAbilityData
{
	GENERATED_BODY()

public : 
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UYSGameplayAbility> AbilityClass;
	
	UPROPERTY(EditDefaultsOnly)
	FGameplayTagContainer InputTag;
	
	UPROPERTY(EditDefaultsOnly)
	EYSSkillType SkillType = EYSSkillType::Basic;

	UPROPERTY(EditDefaultsOnly)
	int32 Level = 1;
};

USTRUCT(BlueprintType)
struct FGameplayEventSendData
{
	GENERATED_BODY()

public :
	FGameplayEventSendData()
	{
		TriggerPayloads.SetNum(2);
	}
	
	bool IsValid() const
	{
		return TargetToTrigger.IsValid();
	}

	FGameplayEventData MakeEventData(AActor* Instigator, AActor* Target = nullptr) const;

	/** 액터 자신이 보낸 이벤트로 그 액터의 ASC 에 보낸다 (애님 노티파이용). */
	void SendToActor(AActor* Actor) const;

	/** 트레이스나 확정 히트 페이로드를 실었나. */
	bool CarriesHit() const;

public :
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTag TargetToTrigger;

	// 다양한 페이로드를 보낼 수 있게 열어 둔 칸 (현재는 어빌리티 내부에서 거의 처리).
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Instanced)
	TArray<UYSAbilityTriggerPayload*> TriggerPayloads;
	
};

// 트레이스 설정은 1 : 1 구조라, 여러 개가 한 번에 나가는 공격(기둥 5개 일렬 등)의 Extent 를 다 담지 못한다.
USTRUCT(BlueprintType)
struct FYSTraceConfig
{
	GENERATED_BODY()

public :
	UPROPERTY(EditAnywhere, Category="YS | Sweep", meta=(DisplayName="데미지 정보", GetOptions="MNYS.YSDeveloperSettings.GetDamageRowOptions"))
	FName DamageRow;
	
	UPROPERTY(EditAnywhere, Category="YS | Sweep", meta=(DisplayName="트레이스 형태"))
	EYSTraceShape Shape = EYSTraceShape::Box;

	// 박스면 전체 사용 / 구, 라인 = 앞의 값만 / 캡슐이면 XY 사용.
	UPROPERTY(EditAnywhere, Category="YS | Sweep", meta=(DisplayName="크기"))
	FVector Extent = FVector(30.f, 30.f, 30.f);
	
	UPROPERTY(EditAnywhere, Category="YS | Sweep", meta=(DisplayName="충돌 채널"))
	FName CollisionProfile = NAME_None;

	UPROPERTY(EditAnywhere, Category="YS | Sweep", meta=(DisplayName="기준 소켓"))
	FName SocketName = NAME_None;

	UPROPERTY(EditAnywhere, Category="YS | Sweep", meta=(DisplayName="상대 위치"))
	FVector RelativeLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category="YS | Sweep", meta=(DisplayName="한번만 트레이스 할 것인가?"))
	bool bTraceOnce = false;

	UPROPERTY(EditAnywhere, Category="YS | Sweep", meta=(DisplayName="연속 히트 판정 가능"))
	bool bContinuousHit = false;

	UPROPERTY(EditAnywhere, Category="YS | Sweep", meta=(DisplayName="히트 타이머", EditCondition="bContinuousHit", EditConditionHides))
	float HitTimeCheck = 0.1f;
	
	// 0인 경우 개수 제한 X / 0보다 크면 히트카운트 존재.
	UPROPERTY(EditAnywhere, Category="YS | Sweep", meta=(DisplayName="히트 카운트"))
	int32 LimitHitCount = 0;

	// 플레이백 노드의 판정 속성에 더한다. 한 노드가 낸 판정 여럿 가운데 이 판정만 다르게 둘 때 쓴다.
	UPROPERTY(EditAnywhere, Category="YS | Sweep", meta=(DisplayName="판정 속성", Bitmask, BitmaskEnum="/Script/MNYS.EYSHitTrait"))
	int32 HitTraits = 0;
	
	UPROPERTY(EditAnywhere, Category="YS | Sweep | Debug", meta=(DisplayName="디버그 드로우"))
	bool bDebugDraw = false;
	
	// 0이면 단일 프레임, TraceOnce 사용 시 1.0 이상 권장
	UPROPERTY(EditAnywhere, Category="YS | Sweep | Debug", meta=(DisplayName="드로우 유지 시간(초)", EditCondition="bDebugDraw", EditConditionHides))
	float DebugDrawDuration = 0.f;
};


USTRUCT(BlueprintType)
struct FYSSequencePlaySettings
{
	GENERATED_BODY()
	
public : 
	UPROPERTY(EditDefaultsOnly, Category = "YS | Sequence", meta = (DisplayName = "재생할 레벨 시퀀스"))
	TSoftObjectPtr<ULevelSequence> Sequence;
	
	UPROPERTY(EditDefaultsOnly, Category = "YS | Sequence",	meta = (DisplayName = "카메라 컷 오버라이드 사용"))
	bool bOverrideCameraBySequence = true;
	
	UPROPERTY(EditDefaultsOnly, Category = "YS | Sequence",	meta = (DisplayName = "재생 속도", ClampMin = "0.1"))
	float PlayRate = 1.0f;
	
	UPROPERTY(EditDefaultsOnly, Category = "YS | Sequence", meta = (DisplayName = "선행 몽타주 블렌드아웃 시간", ClampMin = "0.0", ClampMax = "0.5"))
	float MontageBlendOutTime = 0.15f;
};

USTRUCT(BlueprintType)
struct FYSInputSaveDataMemeber
{
	GENERATED_BODY()
	
public : 
	FYSInputSaveDataMemeber() = default;
	
	FYSInputSaveDataMemeber(const FGameplayTagContainer& InputTags, TSubclassOf<UYSGameplayAbility> InAbilityClass, const FGameplayTagContainer& InDataInputTag)
	{
		InputGameplayTag = InputTags;
		AbilityClass = InAbilityClass;
		DataInputTag = InDataInputTag;
	}
	
	bool operator==(const FYSInputSaveDataMemeber& Other) const
	{
		return InputGameplayTag == Other.InputGameplayTag;
	}
	
	UPROPERTY()
	FGameplayTagContainer InputGameplayTag;
	
	UPROPERTY()
	TSubclassOf<UYSGameplayAbility> AbilityClass;

	// 저장할 때의 데이터 입력 태그. 지금 데이터와 다르면 이 항목은 버린다.
	UPROPERTY()
	FGameplayTagContainer DataInputTag;
};

USTRUCT(BlueprintType)
struct FYSTagHistory
{
	GENERATED_BODY()

	FYSTagHistory() = default;
	
	FYSTagHistory(const FGameplayTag& InInputTag, float InInputTime = 0.f)
		: InputTag(InInputTag), InputTime(InInputTime)
	{
	}
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTag InputTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float InputTime = 0.f;
};


USTRUCT(BlueprintType)
struct FYSInputHistory : public FYSTagHistory
{
	GENERATED_BODY()
	
public : 
	FYSInputHistory() = default;
	FYSInputHistory(const FGameplayTag& InInputTag, EYSInputPhase InInputPhase = EYSInputPhase::Pressed, float InInputTime = 0.f)
		: FYSTagHistory{InInputTag, InInputTime}, InputPhase(InInputPhase)
	{
	}
	
	bool operator==(const FYSInputHistory& Other) const
	{
		return InputTag == Other.InputTag && InputPhase == Other.InputPhase;
	}
	
	UPROPERTY(EditDefaultsOnly, meta = (DisplayName="인풋 페이즈"))
	EYSInputPhase InputPhase = EYSInputPhase::Pressed;
};

USTRUCT(BlueprintType)
struct FYSPlaybackContext
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UYSGameplayAbility> OwnerAbility;

	UPROPERTY()
	TObjectPtr<AActor> Instigator;

	UPROPERTY()
	TObjectPtr<AActor> Target;

	// 있으면 판정 몽타주가 전투 타겟 대신 이 대상을 본다. 회피 뒤 E 로 타겟을 넘겨도 공격자를 쳐야 하는 반격이 쓴다.
	UPROPERTY()
	TObjectPtr<AActor> FacingTarget;

	UPROPERTY()
	FGameplayTagContainer ContextTags;

	// 스킬이 고정해 둔 자리. 몸이 움직여도 그대로다. 요는 시작할 때 자리를 바라본 방향이다.
	TOptional<FTransform> Anchor;

	// 이어 쓰는 누름은 짧게 누름으로 본다. 이어 쓰기 입구가 경로를 보는 동안만 켜진다.
	bool bTapOnly = false;

	// 노드가 전이를 요청하는 곳. 어빌리티가 활성마다 채운다. 발동 전 미리 보기 컨텍스트에서는 비어 있다.
	struct FYSPlaybackMachine* Machine = nullptr;
};

/** 타겟 높이 · 방향 구간의 경계. 재생 조건이 같이 쓴다. */
USTRUCT()
struct MNYS_API FYSTargetBandRules
{
	GENERATED_BODY()

	// 타겟 Z − 내 Z 가 +이 값을 넘으면 위, −이 값보다 낮으면 아래.
	UPROPERTY(EditAnywhere, Category = "YS | Target", meta = (DisplayName = "높이 경계 (cm)", ClampMin = "0"))
	float HeightThreshold = 100.f;

	UPROPERTY(EditAnywhere, Category = "YS | Target", meta = (DisplayName = "정면 각 상한 (도)", ClampMin = "0", ClampMax = "180"))
	float FrontAngle = 60.f;

	// 이 각을 넘으면 후면.
	UPROPERTY(EditAnywhere, Category = "YS | Target", meta = (DisplayName = "측면 각 상한 (도)", ClampMin = "0", ClampMax = "180"))
	float SideAngle = 120.f;

	EYSTargetHeightBand ResolveHeight(float DeltaZ) const;
	EYSTargetDirectionBand ResolveDirection(const FVector& Forward, const FVector& ToTarget) const;
};

USTRUCT(BlueprintType)
struct FYSSpawnActorConfig
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Spawn", meta = (DisplayName = "스폰할 액터 클래스"))
	TSubclassOf<AActor> ActorClass;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Spawn", meta = (DisplayName = "Transform 정책"))
	FYSTransformPolicy TransformPolicy;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Spawn", meta = (DisplayName = "어태치 여부"))
	bool bAttachToActor = false;
	
	// 초. 기다리는 동안 요청한 자리에 예고 표시가 뜬다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Spawn", meta = (DisplayName = "스폰 딜레이 시간"))
	float SpawnDelay = 0.0f;

	// 끄면 낸 어빌리티가 끝나도 지연 스폰은 나온다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Spawn", meta = (DisplayName = "어빌리티가 끝나면 지연 스폰 취소"))
	bool bCancelOnAbilityEnd = false;

	// 프로젝타일의 경우에는 공중에 스폰되어도 무관하나, 만약 땅에 부조건 붙어야 하는 경우에는 무조건 필요.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Spawn", meta = (DisplayName = "땅에 붙어서 스폰해야 하는 경우"))
	bool bStickGround = false;

	// 공격자의 UYSAmmoQueueComponent 에서 탄을 얻는다. 비우면 싣지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Spawn", meta = (DisplayName = "탄 싣는 방법", BaseStruct = "/Script/MNYS.YSAmmoLoadBase", ExcludeBaseStruct))
	FInstancedStruct AmmoLoad;
};

USTRUCT(BlueprintType)
struct FYSCameraEffectParams
{
	GENERATED_BODY()
    
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "목표 암 길이 (줌인)"))
	float TargetArmLength = 250.f;
    
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "소켓 오프셋 Z (로우앵글)"))
	FVector SocketOffset = FVector( 0, 0, -80.f);
    
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "목표 FOV"))
	float FieldOfView = 70.f;
    
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "진입 보간 속도"))
	float InterpInSpeed = 10.f;
    
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "복귀 보간 속도"))
	float InterpOutSpeed = 5.f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "카메라 상대 회전 (스프링암 기준)"))
	FRotator RelativeRotator = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "컨트롤 회전에 맞추기"))
	bool bOrientToControlRotation = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "Yaw 회전"))
	bool bUseControllerRotationYaw = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "컨트롤 피치 고정 사용"))
	bool bOverrideControlPitch = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera",
		meta = (DisplayName = "고정할 컨트롤 피치 (음수 = 내려다봄)", EditCondition = "bOverrideControlPitch", EditConditionHides, ClampMin = "-89.0", ClampMax = "89.0"))
	float ControlPitch = -55.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera",
		meta = (DisplayName = "도달 후 피치 입력 허용", EditCondition = "bOverrideControlPitch", EditConditionHides))
	bool bFreeControlPitchAfterReach = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "컨트롤 요 고정 사용"))
	bool bLockControlYaw = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "커서 방향 카메라 이동 사용"))
	bool bUseCursorCameraLean = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera",
		meta = (DisplayName = "커서 카메라 최대 이동 거리", EditCondition = "bUseCursorCameraLean", EditConditionHides, ClampMin = "0.0"))
	float CursorLeanDistance = 700.f;

	/** 이 반경 안에서는 카메라가 반응하지 않는다. 0이면 커서를 조금만 흔들어도 화면이 따라 흔들린다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera",
		meta = (DisplayName = "커서 카메라 데드존", EditCondition = "bUseCursorCameraLean", EditConditionHides, ClampMin = "0.0", ClampMax = "0.99"))
	float CursorLeanDeadZone = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera",
		meta = (DisplayName = "커서 카메라 이동 보간 속도", EditCondition = "bUseCursorCameraLean", EditConditionHides, ClampMin = "0.1"))
	float CursorLeanInterpSpeed = 7.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Camera", meta = (DisplayName = "카메라 위치 고정"))
	bool bHoldLocation = false;

	// 요청하는 쪽이 채운다. 스프링암이 이 자리로 옮겨 가 머문다.
	FVector HoldLocation = FVector::ZeroVector;
};

/** 임팩트 등급 하나의 시간 · 셰이크 · 줌 강도. 어느 행을 쓰는지는 피해 행의 임팩트 칸이 정한다. */
USTRUCT(BlueprintType)
struct FYSImpactProfile
{
	GENERATED_BODY()

	// 0 = 정지(히트스톱), 0~1 = 슬로우.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Time", meta = (DisplayName = "시간 배율", ClampMin = "0", ClampMax = "1"))
	float TimeDilation = 0.f;

	// 0 이면 시간 채널을 쓰지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Time", meta = (DisplayName = "시간 길이 (초)", ClampMin = "0"))
	float TimeDuration = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Time", meta = (DisplayName = "시간 범위"))
	EYSTimeDilationScope TimeScope = EYSTimeDilationScope::All;

	// 비우면 셰이크 없음.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Shake", meta = (DisplayName = "셰이크"))
	TSubclassOf<UCameraShakeBase> ShakeClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Shake", meta = (DisplayName = "셰이크 배율", ClampMin = "0"))
	float ShakeScale = 1.f;

	// 엔진 월드 셰이크와 같은 뜻이다 — 카메라가 맞은 점에서 멀수록 약해지고, 흔들림 방향이 맞은 점을 향한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Shake", meta = (DisplayName = "셰이크 밖 반경 (cm, 0 = 화면 전체)", ClampMin = "0"))
	float ShakeOuterRadius = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Shake", meta = (DisplayName = "셰이크 안 반경 (cm, 안쪽은 최대 세기)", ClampMin = "0", EditCondition = "ShakeOuterRadius > 0", EditConditionHides))
	float ShakeInnerRadius = 0.f;

	// 0 이면 줌 없음. 줌은 임팩트 우선순위로 카메라 모드 스택에 얹혔다가 이 시간 뒤 빠진다. 아래 거리 · 높이 · 화각은 줌 순간 카메라에 대한 증감이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Zoom", meta = (DisplayName = "줌 유지 (초)", ClampMin = "0"))
	float ZoomDuration = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Zoom", meta = (DisplayName = "줌 거리 증감 (cm, 음수 = 가까이)", EditCondition = "ZoomDuration > 0", EditConditionHides))
	float ZoomArmLengthDelta = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Zoom", meta = (DisplayName = "줌 높이 증감 (cm, 소켓 오프셋 Z)", EditCondition = "ZoomDuration > 0", EditConditionHides))
	float ZoomHeightDelta = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Zoom", meta = (DisplayName = "줌 화각 증감 (도)", EditCondition = "ZoomDuration > 0", EditConditionHides))
	float ZoomFOVDelta = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Zoom", meta = (DisplayName = "줌 진입 보간 속도", ClampMin = "0.1", EditCondition = "ZoomDuration > 0", EditConditionHides))
	float ZoomInterpInSpeed = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Impact | Zoom", meta = (DisplayName = "줌 복귀 보간 속도", ClampMin = "0.1", EditCondition = "ZoomDuration > 0", EditConditionHides))
	float ZoomInterpOutSpeed = 5.f;
};

/** 경직 등급 하나가 받는 피격 규칙. 몬스터가 어느 등급인지는 종 행의 경직 등급 칸이 정한다. */
USTRUCT(BlueprintType)
struct FYSStaggerRule
{
	GENERATED_BODY()

	// 끄면 어떤 판정에도 피격 리액션을 보내지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Stagger", meta = (DisplayName = "피격 리액션을 받는다"))
	bool bReceivesReaction = true;

	// 비우면 모든 판정에 피격 리액션을 보낸다. 고르면 그 속성이 하나라도 있는 판정에만 보낸다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Stagger", meta = (DisplayName = "경직에 필요한 판정 속성", Bitmask, BitmaskEnum = "/Script/MNYS.EYSHitTrait"))
	int32 RequiredHitTraits = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Stagger", meta = (DisplayName = "리액션 바꾸기 (받은 태그 → 쓸 태그)"))
	TMap<FGameplayTag, FGameplayTag> ReactionRemap;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Stagger", meta = (DisplayName = "띄우기를 받는다"))
	bool bLaunchable = true;

	// 띄우는 판정을 받았는데 띄울 수 없을 때 쓴다. 비우면 판정의 리액션을 바꾸기 표대로 쓴다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Stagger", meta = (DisplayName = "띄우기 대신 쓸 리액션", EditCondition = "!bLaunchable", EditConditionHides))
	FGameplayTag NonLaunchReaction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Stagger", meta = (DisplayName = "약화 피해 행을 쓴다"))
	bool bUseLightGradeDamageRow = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "YS | Stagger", meta = (DisplayName = "그로기 게이지"))
	bool bHasGroggy = false;

	bool AdmitsReaction(EYSHitTrait HitTraits) const
	{
		if ( bReceivesReaction == false || EnumHasAnyFlags(HitTraits, EYSHitTrait::NoStagger) )
		{
			return false;
		}

		const EYSHitTrait Required = static_cast<EYSHitTrait>(RequiredHitTraits);
		return Required == EYSHitTrait::None || EnumHasAnyFlags(HitTraits, Required);
	}

	FGameplayTag ResolveReaction(const FGameplayTag& HitTag, bool bLaunch) const
	{
		if ( bLaunch && bLaunchable == false && NonLaunchReaction.IsValid() )
		{
			return NonLaunchReaction;
		}

		const FGameplayTag* Remapped = ReactionRemap.Find(HitTag);
		return Remapped != nullptr ? *Remapped : HitTag;
	}
};

USTRUCT(BlueprintType)
struct FYSTargetingActorCollections
{
	GENERATED_BODY()
	
public : 
	FYSTargetingActorCollections() {}
	FYSTargetingActorCollections(AActor* Owner) : OwnerActor(Owner) {}
	
	AActor* GetOwnerActor() const { return OwnerActor.Get(); }
	AActor* GetBestTargetActor() const { return BestTargetActor.Get(); }
	void ResetBestTargetActor() { BestTargetActor.Reset(); }
	TArray<AActor*> GetSkillTargetActors() const
	{
		TArray<AActor*> TargetActors;
		for ( TWeakObjectPtr<AActor> SkillTargetActor : SkillTargetActors )
		{
			AActor* TempSkillTarget = SkillTargetActor.Get();
			
			if ( IsValid(TempSkillTarget) == false )
			{
				continue;
			}
			
			TargetActors.Emplace(TempSkillTarget);
		}
		
		return TargetActors;
	}
	
	void SetBestTargetActor(AActor* TargetActor)
	{
		BestTargetActor = TargetActor;
	}
	
	void AddSkillTargetActor(AActor* SkillTargetActor)
	{
		SkillTargetActors.AddUnique(SkillTargetActor);
	}
	
private :
	TWeakObjectPtr<AActor> OwnerActor;
	
	TWeakObjectPtr<AActor> BestTargetActor;
	
	// 스킬에 대한 타겟팅 지정이 완료되었다면 해당 부분에 대해서 활용.
	TArray<TWeakObjectPtr<AActor>> SkillTargetActors;
};

class UAnimMontage;
class UCurveFloat;

/** 몸 회전 각도 구간 1행. 회전각이 MaxAngle 이하인 첫 행을 쓴다. 몽타주가 없으면 Duration / PlayRate 동안 보간한다. */
USTRUCT(BlueprintType)
struct FYSTurnBand
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "최대각 (도)", ClampMin = "0", ClampMax = "180"))
	float MaxAngle = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "보간 시간 (초)", ClampMin = "0"))
	float Duration = 0.15f;

	// 0~1 입력 · 0~1 출력. 비면 SmoothStep.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "보간 커브"))
	TObjectPtr<UCurveFloat> Curve;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "재생 배율", ClampMin = "0.01"))
	float PlayRate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "턴 몽타주 (왼쪽)"))
	TObjectPtr<UAnimMontage> MontageLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "턴 몽타주 (오른쪽)"))
	TObjectPtr<UAnimMontage> MontageRight;
};

USTRUCT(BlueprintType)
struct FYSTurnSourceRule
{
	GENERATED_BODY()

	// 켜면 막는 상태 태그가 있는 동안 요청을 1칸 대기시키고, 태그가 빠지면 돈다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "막는 태그 따름"))
	bool bRespectBlockedTags = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "턴 몽타주 허용"))
	bool bAllowTurnMontage = true;

	// 보간 시간 상한. 0 이면 상한 없음.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "최대 시간 (초, 0=없음)", ClampMin = "0"))
	float MaxDuration = 0.f;
};

/** 락온 중 카메라가 타겟을 어떻게 따라가고 시점 좌우 입력을 받는지 정한다. 시간은 실제 시간(초)이다. */
USTRUCT(BlueprintType)
struct FYSLockOnCameraRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "추적 방식"))
	EYSLockOnChaseMode ChaseMode = EYSLockOnChaseMode::Center;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "추적 속도 (0 = 기본값)", ClampMin = "0.0"))
	float ChaseInterpSpeed = 0.f;

	// 타겟이 화면 중심에서 이 각 안에 있으면 당기지 않는다. '화면 안쪽까지만' 일 때만 쓴다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "화면 안쪽 반각 (도)", ClampMin = "0.0", ClampMax = "90.0"))
	float FrameHalfAngle = 25.f;

	// 시점 입력을 받는 동안은 입력이 멎고 이 시간이 지나야 다시 따라간다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "입력이 멎은 뒤 추적 재개까지 (초)", ClampMin = "0.0"))
	float ChaseResumeDelay = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "시점 좌우 입력 무시"))
	bool bIgnoreLookInput = false;

	// 이 규칙이 적용되기 시작한 뒤 이 시간 동안만 무시한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "무시 시간 (초, 0 = 구간 내내)", EditCondition = "bIgnoreLookInput", ClampMin = "0.0"))
	float IgnoreLookInputDuration = 0.f;
};

/** 조건이 맞는 동안 몸 회전 규칙과 락온 카메라 규칙을 함께 바꾼다. 상태 태그와 입력 상태 중 하나만 맞아도 맞고, 둘 다 비면 쓰지 않는다. */
USTRUCT(BlueprintType)
struct FYSCombatFacingOverride
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "조건 상태 태그"))
	FGameplayTagContainer WhileTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "조건 입력 상태", GetOptions = "MNYS.YSDeveloperSettings.GetInputStateOptions"))
	TArray<FName> WhileInputStates;

	// 여기에 없는 출처는 프로필의 출처별 회전 규칙을 따른다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "출처별 회전 규칙"))
	TMap<EYSFaceYawSource, FYSTurnSourceRule> TurnSourceRules;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (InlineEditConditionToggle))
	bool bOverrideCamera = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "락온 카메라 규칙", EditCondition = "bOverrideCamera"))
	FYSLockOnCameraRule Camera;
};

/** 런 중 얻은 것. 귀환하거나 런을 깨면 미정산으로 보관하고, 정산을 요청하면 재화가 된다. 전멸하거나 출격에 실패하면 버린다. */
USTRUCT()
struct FYSRunReceipt
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Currency = 0;

	// 귀환하면 메타가 바로 해금할 새 레시피. 런 끝에서만 채우고 저장하지 않는다. 그래서 UPROPERTY 가 아니고 Append 도 더하지 않는다.
	TArray<FName> Recipes;

	bool IsEmpty() const { return Currency == 0; }

	void Append(const FYSRunReceipt& Other) { Currency += Other.Currency; }

	// 영수증 항목이 늘면 항목을 재화로 바꾸는 규칙을 여기 한 곳에 둔다.
	int32 ToCurrency() const { return Currency; }
};
