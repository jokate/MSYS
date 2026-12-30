// Fill out your copyright notice in the Description page of Project Settings.


#include "YSDeveloperSettings.h"

#include "AbilitySystemComponent.h"
#include "DataRegistry.h"
#include "DataRegistryId.h"
#include "DataRegistrySubsystem.h"
#include "GameplayEffect.h"
#include "Engine/World.h"
#include "Ability/GameplayEffect/YSGE_GroggyBreak.h"
#include "Ability/GameplayEffectComponents/YSInputStateGEComponent.h"
#include "Combat/YSSwitchAbusePolicy.h"
#include "Combat/YSSwitchEntryForm.h"
#include "Combat/YSSwitchWindowCloseCondition.h"
#include "Data/YSCombatProfile.h"
#include "Data/YSDataStruct.h"
#include "General/YSGameplayTag.h"
#include "General/YSGeneratedGameplayTags.h"
#include "General/YSInputGameplayTags.h"
#include "Parts/YSLootTypes.h"

namespace
{
	// ini 의 맵 한 줄은 생성자 값을 통째로 덮는다. 맵에 없는 등급은 조회 때 이 표로 돌아온다. 새 등급은 여기 한 줄.
	const TMap<EYSImpactGrade, FYSImpactProfile>& GetCodeDefaultImpactProfiles()
	{
		static const TMap<EYSImpactGrade, FYSImpactProfile> Defaults = []()
		{
			// 셰이크 · 줌은 기획 값이 아직 없어 비워 둔다.
			const TPair<EYSImpactGrade, float> HitStops[] = {
				{ EYSImpactGrade::S, 0.05f },
				{ EYSImpactGrade::M, 0.08f },
				{ EYSImpactGrade::MPlus, 0.10f },
				{ EYSImpactGrade::L, 0.12f },
				{ EYSImpactGrade::LPlus, 0.25f },
			};

			TMap<EYSImpactGrade, FYSImpactProfile> Result;

			for ( const TPair<EYSImpactGrade, float>& HitStop : HitStops )
			{
				FYSImpactProfile Profile;
				Profile.TimeDuration = HitStop.Value;
				Result.Add(HitStop.Key, Profile);
			}

			return Result;
		}();
		return Defaults;
	}

	// 기획 02 §5.1 의 세 등급. 정예는 약경직만 받는다 — 강경직은 다운으로 이어져서 띄우기 · 넉다운과 함께 막는다.
	const TMap<EYSStaggerGrade, FYSStaggerRule>& GetCodeDefaultStaggerRules()
	{
		static const TMap<EYSStaggerGrade, FYSStaggerRule> Defaults = []()
		{
			TMap<EYSStaggerGrade, FYSStaggerRule> Result;
			Result.Add(EYSStaggerGrade::Soft, FYSStaggerRule());

			FYSStaggerRule& Firm = Result.Add(EYSStaggerGrade::Firm);
			Firm.RequiredHitTraits = static_cast<int32>(EYSHitTrait::Heavy);
			Firm.bLaunchable = false;
			Firm.NonLaunchReaction = YSTags::Hit_Normal;
			Firm.ReactionRemap.Add(YSTags::Hit_Big, YSTags::Hit_Normal);

			const FGameplayTag Knockdown = FGameplayTag::RequestGameplayTag(TEXT("Reaction.Knockdown"), false);
			if ( Knockdown.IsValid() )
			{
				Firm.ReactionRemap.Add(Knockdown, YSTags::Hit_Normal);
			}

			FYSStaggerRule& Immovable = Result.Add(EYSStaggerGrade::Immovable);
			Immovable.bReceivesReaction = false;
			Immovable.bLaunchable = false;
			Immovable.bUseLightGradeDamageRow = false;
			Immovable.bHasGroggy = true;

			return Result;
		}();
		return Defaults;
	}

	// 에디터 값과 실제 값이 다를 때 찾을 수 있게 키마다 처음 한 번만 알린다.
	bool ShouldReportFallback(EYSImpactGrade Grade)
	{
		static TSet<EYSImpactGrade> Reported;
		bool bAlreadyReported = false;
		Reported.Add(Grade, &bAlreadyReported);
		return bAlreadyReported == false;
	}

	// ini 에 없으면 코드 기본값으로 돈다는 것을 알린다. 새 칸은 여기 한 줄.
	const FName CodeDefaultReportedKeys[] = {
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, RelativeEvaluationBonus),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, SwitchEntryInputWindowLimit),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, AttackTelegraphMinDuration),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, TagSwapCameraBlendTime),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, TagSwapHoldTime),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, SwitchEntryCooldown),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, TargetSelectCooldown),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, EchoCollisionProfile),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, NavProjectionMaxHeight),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, FrontwardMaxAngle),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, BackwardMinAngle),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, InputSaveSlotName),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, SequenceInstigatorBindingTag),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, SequenceTargetBindingTag),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, RunStageCount),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, RunEndReturnDelay),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, ZoneLoadDistance),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, ZoneUnloadDistance),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, OutpostMinDistance),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, OutpostPlacementTries),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, OutpostGroundTraceHeight),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, SpawnConditionCheckInterval),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, SpawnGroundTraceHeight),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, SwitchWindowInputs),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, StartingUnlocks),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, MetaSaveSlotName),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, RunSaveSlotName),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, RiftAlertHpCoefficient),
		GET_MEMBER_NAME_CHECKED(UYSDeveloperSettings, RiftAlertDamageCoefficient),
	};
}

UYSDeveloperSettings::UYSDeveloperSettings()
{
	// 남용 정책은 기획 미결이라 전역 쿨을 임시 기본으로 둔다.
	SwitchAbusePolicy.InitializeAs<FYSSwitchAbusePolicy_GlobalCooldown>();

	SwitchWindowInputs.Add(EYSSwitchTrigger::TargetSwitch, FGameplayTagContainer(YSTags::SwitchInputAttack));

	ActionBlockPassInputs.AddTag(YSInputTags::InputDodge);

	GroggyBreakEffect = UYSGE_GroggyBreak::StaticClass();

	ImpactProfiles = GetCodeDefaultImpactProfiles();
	StaggerRules = GetCodeDefaultStaggerRules();

	StartingUnlocks.Add(TEXT("RyzaskaHon"));

	PartSlotLayout = { EYSPartSlotKind::Head, EYSPartSlotKind::Body, EYSPartSlotKind::Legs, EYSPartSlotKind::Feet,
		EYSPartSlotKind::Weapon, EYSPartSlotKind::WeaponPart, EYSPartSlotKind::WeaponPart, EYSPartSlotKind::Ultimate };
}

void UYSDeveloperSettings::PostInitProperties()
{
	Super::PostInitProperties();

	if ( HasAnyFlags(RF_ClassDefaultObject) == false || GConfig == nullptr )
	{
		return;
	}

	const FString Section = GetClass()->GetPathName();
	const FString& ConfigFile = GetClass()->GetConfigName();

	for ( const FName& Key : CodeDefaultReportedKeys )
	{
		FString IniValue;

		if ( GConfig->GetString(*Section, *Key.ToString(), IniValue, ConfigFile) == false )
		{
			const FProperty* Property = GetClass()->FindPropertyByName(Key);
			FString DefaultValue;

			if ( Property != nullptr )
			{
				Property->ExportTextItem_InContainer(DefaultValue, this, nullptr, nullptr, PPF_None);
			}

			UE_LOG(LogTemp, Log, TEXT("[Settings] %s 가 ini 에 없어 코드 기본값 %s 을 쓴다."), *Key.ToString(), *DefaultValue);
		}
	}
}

bool UYSDeveloperSettings::ShouldOpenSwitchWindow(EYSSwitchTrigger Trigger) const
{
	switch ( SwitchWindowTriggerRule )
	{
	case EYSSwitchWindowTriggerRule::Both :
		return true;
	case EYSSwitchWindowTriggerRule::TargetSwitchOnly :
		return Trigger == EYSSwitchTrigger::TargetSwitch;
	case EYSSwitchWindowTriggerRule::TagSwapOnly :
		return Trigger == EYSSwitchTrigger::TagSwap;
	default :
		return false;
	}
}

float UYSDeveloperSettings::GetLevelHpScale(const UWorld* World) const
{
	if (World == nullptr || LevelHpScales.IsEmpty())
	{
		return 1.f;
	}

	// PIE 월드는 경로에 UEDPIE_n_ 접두가 붙어 표의 레벨 애셋 경로와 달라진다.
	const TSoftObjectPtr<UWorld> Level(FSoftObjectPath(UWorld::RemovePIEPrefix(World->GetPathName())));
	const float* Scale = LevelHpScales.Find(Level);

	return Scale ? *Scale : 1.f;
}

float UYSDeveloperSettings::GetSwitchWindowDuration() const
{
	const UGameplayEffect* WindowEffect = SwitchWindowEffect ? SwitchWindowEffect->GetDefaultObject<UGameplayEffect>() : nullptr;
	float Duration = 0.f;

	if ( WindowEffect == nullptr || WindowEffect->DurationMagnitude.GetStaticMagnitudeIfPossible(1.f, Duration) == false )
	{
		return 0.f;
	}

	return Duration;
}

FName UYSDeveloperSettings::GetSwitchWindowState() const
{
	const UGameplayEffect* WindowEffect = SwitchWindowEffect ? SwitchWindowEffect->GetDefaultObject<UGameplayEffect>() : nullptr;
	const UYSInputStateGEComponent* StateComponent = WindowEffect ? WindowEffect->FindComponent<UYSInputStateGEComponent>() : nullptr;

	return StateComponent ? StateComponent->TargetToChange : NAME_None;
}

const FYSSwitchAbusePolicy* UYSDeveloperSettings::ResolveSwitchAbusePolicy(const UAbilitySystemComponent* ASC) const
{
	if ( IsValid(ASC) )
	{
		for ( const FYSSwitchAbusePolicyOverride& Override : SwitchAbusePolicyOverrides )
		{
			if ( ASC->HasAnyMatchingGameplayTags(Override.RequiredTags) )
			{
				return Override.Policy.GetPtr<FYSSwitchAbusePolicy>();
			}
		}
	}

	return SwitchAbusePolicy.GetPtr<FYSSwitchAbusePolicy>();
}

const FYSSwitchWindowCloseCondition* UYSDeveloperSettings::FindSwitchWindowCloseCondition(EYSSwitchTrigger Trigger) const
{
	const FInstancedStruct* Found = SwitchWindowCloseConditions.Find(Trigger);
	return Found ? Found->GetPtr<FYSSwitchWindowCloseCondition>() : nullptr;
}

const FYSSwitchEntryForm* UYSDeveloperSettings::FindSwitchEntryForm(FName RowName) const
{
	const UDataTable* Table = SwitchEntryFormTable.LoadSynchronous();

	if ( IsValid(Table) == false || RowName.IsNone() )
	{
		return nullptr;
	}

	return Table->FindRow<FYSSwitchEntryForm>(RowName, TEXT("SwitchEntryForm"), false);
}

const UDataTable* UYSDeveloperSettings::GetStageTable() const
{
	const UDataTable* Table = StageTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSStageDefinition::StaticStruct()) == false )
	{
		return nullptr;
	}

	return Table;
}

const UDataTable* UYSDeveloperSettings::GetMaterialTable() const
{
	const UDataTable* Table = MaterialTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSMaterialDefinition::StaticStruct()) == false )
	{
		return nullptr;
	}

	return Table;
}

const UDataTable* UYSDeveloperSettings::GetRecipeTable() const
{
	const UDataTable* Table = RecipeTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSRecipeDefinition::StaticStruct()) == false )
	{
		return nullptr;
	}

	return Table;
}

const UDataTable* UYSDeveloperSettings::GetRunCurrencyTable() const
{
	const UDataTable* Table = RunCurrencyTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSRunCurrencyDefinition::StaticStruct()) == false )
	{
		return nullptr;
	}

	return Table;
}

const UDataTable* UYSDeveloperSettings::GetLootTable() const
{
	const UDataTable* Table = LootTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSLootDefinition::StaticStruct()) == false )
	{
		return nullptr;
	}

	return Table;
}

const UDataTable* UYSDeveloperSettings::GetGrowthCardTable() const
{
	const UDataTable* Table = GrowthCardTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSGrowthCardDefinition::StaticStruct()) == false )
	{
		return nullptr;
	}

	return Table;
}

const UDataTable* UYSDeveloperSettings::GetPartTable() const
{
	const UDataTable* Table = PartTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSPartDefinition::StaticStruct()) == false )
	{
		return nullptr;
	}

	return Table;
}

const UDataTable* UYSDeveloperSettings::GetOutpostTable() const
{
	const UDataTable* Table = OutpostTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSOutpostDefinition::StaticStruct()) == false )
	{
		return nullptr;
	}

	return Table;
}

const UDataTable* UYSDeveloperSettings::GetUnlockTable() const
{
	const UDataTable* Table = UnlockTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSUnlockDefinition::StaticStruct()) == false )
	{
		return nullptr;
	}

	return Table;
}

const UDataTable* UYSDeveloperSettings::GetCharacterTable() const
{
	const UDataTable* Table = CharacterTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSCharacterInfo::StaticStruct()) == false )
	{
		return nullptr;
	}

	return Table;
}

const UDataTable* UYSDeveloperSettings::GetInputStateTable() const
{
	const UDataTable* Table = InputStateTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSInputStateDefinition::StaticStruct()) == false )
	{
		return nullptr;
	}

	return Table;
}

const FYSInputStateDefinition* UYSDeveloperSettings::FindInputStateDefinition(FName State) const
{
	const UDataTable* Table = GetInputStateTable();

	if ( Table == nullptr || State.IsNone() )
	{
		return nullptr;
	}

	return Table->FindRow<FYSInputStateDefinition>(State, TEXT("InputState"), false);
}

const FYSInputWindowRule* UYSDeveloperSettings::FindInputWindowRule(FName State) const
{
	const FYSInputStateDefinition* Definition = FindInputStateDefinition(State);
	return ( Definition != nullptr && Definition->bIsWindow ) ? &Definition->WindowRule : nullptr;
}

TArray<FName> UYSDeveloperSettings::GetInputStateOptions()
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetInputStateTable();
	return Table != nullptr ? Table->GetRowNames() : TArray<FName>();
}

const FYSImpactProfile* UYSDeveloperSettings::GetImpactProfile(EYSImpactGrade Grade) const
{
	if ( Grade == EYSImpactGrade::None )
	{
		return nullptr;
	}

	if ( const FYSImpactProfile* Found = ImpactProfiles.Find(Grade) )
	{
		return Found;
	}

	const FYSImpactProfile* Default = GetCodeDefaultImpactProfiles().Find(Grade);

	if ( ShouldReportFallback(Grade) )
	{
		if ( Default )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Impact] %s 등급이 YS Developer Settings 임팩트 행에 없어 코드 기본값(시간 %.3f 초)을 쓴다."), *UEnum::GetValueAsString(Grade), Default->TimeDuration);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Impact] %s 등급이 설정에도 코드 기본값 표에도 없어 임팩트가 없다."), *UEnum::GetValueAsString(Grade));
		}
	}

	return Default;
}

EYSImpactGrade UYSDeveloperSettings::GetSwitchWindowImpact(EYSSwitchTrigger Trigger) const
{
	const EYSImpactGrade* Found = SwitchWindowImpact.Find(Trigger);
	return Found ? *Found : EYSImpactGrade::None;
}

const FYSStaggerRule& UYSDeveloperSettings::GetStaggerRule(EYSStaggerGrade Grade) const
{
	if ( const FYSStaggerRule* Found = StaggerRules.Find(Grade) )
	{
		return *Found;
	}

	if ( const FYSStaggerRule* Default = GetCodeDefaultStaggerRules().Find(Grade) )
	{
		return *Default;
	}

	static const FYSStaggerRule Fallback;
	return Fallback;
}

FName UYSDeveloperSettings::FindSwitchEntryFormName(const FGameplayTag& InputTag) const
{
	const UDataTable* Table = SwitchEntryFormTable.LoadSynchronous();

	if ( IsValid(Table) == false || Table->GetRowStruct() == nullptr || Table->GetRowStruct()->IsChildOf(FYSSwitchEntryForm::StaticStruct()) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[SwitchEntry] 진입기 형 표가 비었거나 행 구조가 다르다. YS Developer Settings 에서 채워야 한다."));
		return NAME_None;
	}

	for ( const TPair<FName, uint8*>& Pair : Table->GetRowMap() )
	{
		const FYSSwitchEntryForm* Form = reinterpret_cast<const FYSSwitchEntryForm*>(Pair.Value);

		if ( InputTag.IsValid() ? Form->AcceptsInput(InputTag) : Form->IsNoInputForm() )
		{
			return Pair.Key;
		}
	}

	return NAME_None;
}

template <class T>
const T* UYSDeveloperSettings::GetRegistryData(const FName& RegistryName, const FName& RowName)
{
	FDataRegistryId RegistryId;
	RegistryId.RegistryType = RegistryName;
	RegistryId.ItemName = RowName;

	UDataRegistrySubsystem* DataRegistrySubsystem = UDataRegistrySubsystem::Get();
	
	if ( IsValid(DataRegistrySubsystem) == false )
	{
		return nullptr;
	}

	return DataRegistrySubsystem->GetCachedItem<T>(RegistryId);
}

template <class T>
TArray<const T*> UYSDeveloperSettings::GetAllRegistryData(const FName& RegistryName)
{
	UDataRegistrySubsystem* DataRegistrySubsystem = UDataRegistrySubsystem::Get();
	
	if ( IsValid(DataRegistrySubsystem) == false )
	{
		return TArray<const T*>();
	}
	
	UDataRegistry* Registry = DataRegistrySubsystem->GetRegistryForType(RegistryName);
	
	if ( IsValid(Registry) == false )
		return TArray<const T*>();
	
	TArray<const T*> AllRegistry;
	Registry->GetAllItems<T>(TEXT("Preload"), AllRegistry);

	return AllRegistry;
}

const FYSCommandSequence* UYSDeveloperSettings::GetCommandSequence(const FName& RowName)
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	if (IsValid(Settings) == false || Settings->CommandRegistryName.IsNone())
	{
		return nullptr;
	}

	return GetRegistryData<FYSCommandSequence>(Settings->CommandRegistryName, RowName);
}

const FYSDamageInfo* UYSDeveloperSettings::GetDamageInfo(const FName& RowName)
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	if (IsValid(Settings) == false || Settings->DamageRegistryName.IsNone())
	{
		return nullptr;
	}

	return GetRegistryData<FYSDamageInfo>(Settings->DamageRegistryName, RowName);
}

TArray<const FYSCommandSequence*> UYSDeveloperSettings::GetAllCommandSequences()
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	if (IsValid(Settings) == false || Settings->CommandRegistryName.IsNone())
	{
		return TArray<const FYSCommandSequence*>();
	}
	
	return GetAllRegistryData<FYSCommandSequence>(Settings->CommandRegistryName);
}

TArray<FName> UYSDeveloperSettings::GetDamageRowOptions()
{
	TArray<FName> RowNames;

	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	if (IsValid(Settings) == false || Settings->DamageRegistryName.IsNone())
	{
		return RowNames;
	}

	UDataRegistrySubsystem* DataRegistrySubsystem = UDataRegistrySubsystem::Get();
	if (IsValid(DataRegistrySubsystem) == false)
	{
		return RowNames;
	}

	UDataRegistry* Registry = DataRegistrySubsystem->GetRegistryForType(Settings->DamageRegistryName);
	if (IsValid(Registry) == false)
	{
		return RowNames;
	}

	// 아이템 캐싱(Acquire) 없이 소스(DataTable 등)에서 가능한 ID를 그대로 열거 → 에디터에서도 안전.
	TArray<FDataRegistryId> RegistryIds;
	Registry->GetPossibleRegistryIds(RegistryIds);

	RowNames.Reserve(RegistryIds.Num());
	for (const FDataRegistryId& RegistryId : RegistryIds)
	{
		RowNames.Add(RegistryId.ItemName);
	}

	return RowNames;
}
