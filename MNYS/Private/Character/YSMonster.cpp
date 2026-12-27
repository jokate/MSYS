// Fill out your copyright notice in the Description page of Project Settings.

#include "Character/YSMonster.h"

#include "YSAbilitySystemComponent.h"
#include "AI/Component/YSAIAbilitySystemComponent.h"
#include "AI/Component/YSAIPerceptionComponent.h"
#include "AI/YSAIController.h"
#include "AttackableActor/YSTelegraphActor.h"
#include "AI/Component/YSPhaseChangeComponent.h"
#include "Ability/GameplayEffect/YSGE_MonsterStatInit.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Character/AttributeSet/YSGroggyAttributeSet.h"
#include "Character/Components/YSCharacterMovementComponent.h"
#include "Combat/YSGroggyComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Data/YSDataStruct.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "General/YSDefine.h"
#include "General/YSEnum.h"
#include "Subsystem/YSRunSubsystem.h"
#include "TimerManager.h"
#include "YSDeveloperSettings.h"

namespace
{
	// 디졸브 머티리얼이 읽는 Custom Primitive Data 칸. 머티리얼과 번호를 맞춘다.
	constexpr int32 DissolveStartTimeIndex = 0;
	constexpr int32 DissolveDurationIndex = 1;

	// 종마다 다르게 하려면 BP 의 이동 컴포넌트에서 바꾼다.
	constexpr float DefaultAttackTurnDuration = 0.2f;
}

AYSMonster::AYSMonster(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UYSAIAbilitySystemComponent>(TEXT("ASC")))
{
	PrimaryActorTick.bCanEverTick = true;
	
	PhaseChangeComponent = CreateDefaultSubobject<UYSPhaseChangeComponent>(TEXT("PhaseChangeComponent"));

	CorpseLifeTime = 5.f;

	GetYSCharacterMovement()->SetAttackTurnDuration(DefaultAttackTurnDuration);
}

void AYSMonster::HandleDeath()
{
	if ( const AYSAIController* AIController = AYSAIController::Get(this) )
	{
		AIController->StopLogic();
	}

	if ( AController* MonsterController = GetController() )
	{
		MonsterController->StopMovement();
	}

	Super::HandleDeath();
}

void AYSMonster::BeginPlay()
{
	Super::BeginPlay();
	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	// 종 행 값은 TTK 에서 거꾸로 잡은 값이라 레벨 HP 배율을 또 곱하지 않는다.
	if ( const FYSMonsterSpecies* Species = FindSpecies() )
	{
		ApplySpeciesStats(*Species);
	}
	else
	{
		AbilitySystemComponent->ApplyLevelHpScale();
	}

	LogStats();
	AbilitySystemComponent->GiveInitAbility();

	if ( bAppearing )
	{
		BeginAppear();
	}
}

void AYSMonster::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(AppearTimer);

	// 전조는 퍼시스턴트 레벨에 생겨 구역이 내려가도 남는다.
	if ( AppearTelegraph.IsValid() )
	{
		AppearTelegraph->Destroy();
	}

	Super::EndPlay(EndPlayReason);
}

void AYSMonster::PrepareAppear()
{
	bAppearing = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
}

void AYSMonster::BeginAppear()
{
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);

	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const UCapsuleComponent* Capsule = GetCapsuleComponent();

	// 수명이 0 이면 전조가 사라지지 않는다.
	if ( Settings->SpawnTelegraphTime > 0.f )
	{
		const FVector Ground = GetActorLocation() - FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight());
		const FVector Extent(Capsule->GetScaledCapsuleRadius() * Settings->SpawnTelegraphScale);
		AppearTelegraph = AYSTelegraphActor::CreateTelegraph(this, Settings->SpawnTelegraphClass, FTransform(Ground), EYSTraceShape::Sphere, Extent, Settings->SpawnTelegraphTime);
	}

	RunAppearStep(Settings->SpawnTelegraphTime, &AYSMonster::BeginDissolve);
}

void AYSMonster::BeginDissolve()
{
	if ( IsDead() || IsActorBeingDestroyed() )
	{
		return;
	}

	const float Duration = GetDefault<UYSDeveloperSettings>()->SpawnDissolveTime;

	// 무기와 자식 액터의 메시도 함께 디졸브한다.
	TArray<UMeshComponent*> Meshes;
	GetComponents(Meshes, true);

	for ( UMeshComponent* MeshComponent : Meshes )
	{
		MeshComponent->SetCustomPrimitiveDataFloat(DissolveStartTimeIndex, GetWorld()->GetTimeSeconds());
		MeshComponent->SetCustomPrimitiveDataFloat(DissolveDurationIndex, Duration);
	}

	SetActorHiddenInGame(false);
	RunAppearStep(Duration, &AYSMonster::FinishAppear);
}

void AYSMonster::FinishAppear()
{
	bAppearing = false;

	if ( IsDead() || IsActorBeingDestroyed() )
	{
		return;
	}

	// 플레이어가 자리에 서 있으면 겹침이 풀릴 때 막힘이 돌아온다. 바로 막으면 캡슐끼리 튄다.
	UYSCharacterMovementComponent* Movement = GetYSCharacterMovement();
	Movement->BeginPawnPassThrough(this);
	SetActorEnableCollision(true);
	Movement->EndPawnPassThrough(this);

	SpawnDefaultController();

	// 시야 밖에서 나와도 싸우러 온다.
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	UYSAIPerceptionComponent::NoticeTarget(this, IsValid(PC) ? PC->GetPawn() : nullptr);
}

void AYSMonster::RunAppearStep(float Delay, void (AYSMonster::*Step)())
{
	// 타이머는 시간이 0 이면 돌지 않는다.
	if ( Delay <= 0.f )
	{
		(this->*Step)();
		return;
	}

	GetWorldTimerManager().SetTimer(AppearTimer, this, Step, Delay, false);
}

void AYSMonster::PostInitializeComponents()
{
	// APawn 이 Super 안에서 빙의하고 퍼셉션 리스너가 그때의 팀을 저장하므로, 팀을 먼저 정한다.
	SetGenericTeamId(YS_MONSTER_START);

	Super::PostInitializeComponents();

	// GroggyComponent 를 경직 등급으로 만드므로 행은 여기서 먼저 읽는다.
	if ( const FYSMonsterSpecies* Species = FindSpecies() )
	{
		StaggerGrade = Species->StaggerGrade;
		GroggyProfile = Species->GroggyProfile;
		Experience = Species->Experience;
	}

	if ( GetDefault<UYSDeveloperSettings>()->GetStaggerRule(StaggerGrade).bHasGroggy )
	{
		AbilitySystemComponent->AddSet<UYSGroggyAttributeSet>();

		GroggyComponent = NewObject<UYSGroggyComponent>(this, TEXT("GroggyComponent"));
		GroggyComponent->SetProfile(GroggyProfile);
		GroggyComponent->RegisterComponent();
	}
}

void AYSMonster::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

const FYSMonsterSpecies* AYSMonster::FindSpecies() const
{
	if ( SpeciesRow.IsNull() )
	{
		return nullptr;
	}

	return SpeciesRow.GetRow<FYSMonsterSpecies>(TEXT("MonsterSpecies"));
}

FFloatInterval AYSMonster::GetWaitDistance(const UObject* Querier)
{
	const AController* Controller = Cast<AController>(Querier);
	const AYSMonster* Monster = Cast<AYSMonster>(IsValid(Controller) ? Controller->GetPawn() : Querier);
	const FYSMonsterSpecies* Species = IsValid(Monster) ? Monster->FindSpecies() : nullptr;
	return Species != nullptr ? Species->WaitDistance : FYSMonsterSpecies().WaitDistance;
}

void AYSMonster::ApplySpeciesStats(const FYSMonsterSpecies& Species)
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UYSRunSubsystem* Run = IsValid(GameInstance) ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( IsValid(Run) == false )
	{
		return;
	}

	const FGameplayEffectSpecHandle Spec = AbilitySystemComponent->MakeOutgoingSpec(
		UYSGE_MonsterStatInit::StaticClass(), 1.f, AbilitySystemComponent->MakeEffectContext());

	if ( Spec.IsValid() == false )
	{
		return;
	}

	const float HpScale = Run->GetRiftAlertHpScale();
	const float DamageScale = Run->GetRiftAlertDamageScale();
	const float MoveSpeed = Species.MoveSpeed > 0.f ? Species.MoveSpeed : GetCharacterMovement()->MaxWalkSpeed;

	Spec.Data->SetSetByCallerMagnitude(UYSGE_MonsterStatInit::MaxHpName, Species.MaxHp * HpScale);
	Spec.Data->SetSetByCallerMagnitude(UYSGE_MonsterStatInit::MeleeAttackDmgName, Species.MeleeAttackDmg * DamageScale);
	Spec.Data->SetSetByCallerMagnitude(UYSGE_MonsterStatInit::RangedAttackDmgName, Species.RangedAttackDmg * DamageScale);
	Spec.Data->SetSetByCallerMagnitude(UYSGE_MonsterStatInit::DefenseRateName, Species.DefenseRate);
	Spec.Data->SetSetByCallerMagnitude(UYSGE_MonsterStatInit::MoveSpeedName, MoveSpeed);

	AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
}

void AYSMonster::LogStats() const
{
	const UYSCharacterAttributeSetBase* Set = AbilitySystemComponent->GetSet<UYSCharacterAttributeSetBase>();
	const UGameInstance* GameInstance = GetGameInstance();
	const UYSRunSubsystem* Run = IsValid(GameInstance) ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( IsValid(Set) == false )
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[MonsterStat] %s 종 행=%s 위협도=%d 경직=%d HP=%.2f/%.2f 근접=%.2f 원거리=%.2f 감소율=%.3f 이동=%.0f"),
		*GetName(),
		SpeciesRow.IsNull() ? TEXT("없음") : *SpeciesRow.RowName.ToString(),
		IsValid(Run) ? Run->GetRiftAlert() : 0,
		static_cast<int32>(StaggerGrade),
		Set->GetHp(), Set->GetMaxHp(), Set->GetMeleeAttackDmg(), Set->GetRangedAttackDmg(), Set->GetDefenseRate(),
		GetCharacterMovement()->MaxWalkSpeed);
}

