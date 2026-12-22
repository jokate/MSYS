// Fill out your copyright notice in the Description page of Project Settings.

#include "Character/YSMonster.h"

#include "YSAbilitySystemComponent.h"
#include "AI/YSAIController.h"
#include "AI/Component/YSPhaseChangeComponent.h"
#include "Ability/GameplayEffect/YSGE_MonsterStatInit.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Character/AttributeSet/YSGroggyAttributeSet.h"
#include "Combat/YSGroggyComponent.h"
#include "Data/YSDataStruct.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "General/YSDefine.h"
#include "Subsystem/YSRunSubsystem.h"
#include "YSDeveloperSettings.h"

AYSMonster::AYSMonster(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	
	PhaseChangeComponent = CreateDefaultSubobject<UYSPhaseChangeComponent>(TEXT("PhaseChangeComponent"));

	CorpseLifeTime = 5.f;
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

