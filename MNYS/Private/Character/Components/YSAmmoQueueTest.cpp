// Fill out your copyright notice in the Description page of Project Settings.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "YSAbilitySystemComponent.h"
#include "AttackableActor/YSAttackableBase.h"
#include "AttackableActor/YSHitPayload.h"
#include "AttackableActor/DamageEffect/YSDamageEffect.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Character/Components/YSAmmoQueueComponent.h"
#include "Data/YSAmmoTypes.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "General/YSStruct.h"
#include "Library/YSBlueprintFunctionLibrary.h"

namespace YSAmmoTest
{
	/** 같은 시드로 여러 번 뽑아 단계의 평균을 낸다. */
	double AverageLevel(const TArray<float>& Weights, float Luck)
	{
		constexpr int32 RollCount = 4000;
		FRandomStream Stream(7);
		int32 Sum = 0;

		for ( int32 Index = 0; Index < RollCount; ++Index )
		{
			Sum += UYSAmmoQueueComponent::RollLevel(Weights, Luck, Stream);
		}

		return static_cast<double>(Sum) / RollCount;
	}

	/** 뽑히는 행은 효과 하나짜리 Heal 뿐이다. Fixed 는 가중치가 0 이라 이름으로 정할 때만 나온다. */
	UDataTable* MakeTable()
	{
		FYSAmmoDefinition Definition;
		Definition.Levels.AddDefaulted_GetRef().Effects.Add(FInstancedStruct::Make<FYSDamageEffect_HealFromDamage>());

		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FYSAmmoDefinition::StaticStruct();
		Table->AddRow(TEXT("Heal"), Definition);

		Definition.Weight = 0.f;
		Definition.Levels[0].Effects.Add(FInstancedStruct::Make<FYSDamageEffect_HealFromDamage>());
		Table->AddRow(TEXT("Fixed"), Definition);
		return Table;
	}

	const FYSHitPayload* GetPayload(const AActor* Attack)
	{
		const FStructProperty* Property = FindFProperty<FStructProperty>(AYSAttackableBase::StaticClass(), TEXT("HitPayload"));
		return IsValid(Attack) && Property != nullptr ? Property->ContainerPtrToValuePtr<FYSHitPayload>(Attack) : nullptr;
	}

	int32 LoadedEffectCount(const AActor* Attack)
	{
		const FYSHitPayload* Payload = GetPayload(Attack);
		return Payload != nullptr ? Payload->Effects.Num() : INDEX_NONE;
	}

	float LoadedDamageScale(const AActor* Attack)
	{
		const FYSHitPayload* Payload = GetPayload(Attack);
		return Payload != nullptr ? Payload->DamageScale : -1.f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSAmmoRollLevelTest, "MNYS.Ammo.RollLevel", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYSAmmoRollLevelTest::RunTest(const FString& Parameters)
{
	const TArray<float> Weights = { 50.f, 30.f, 15.f, 5.f };

	// 50 · 30 · 15 · 5 의 기대값은 1.75 다.
	TestEqual(TEXT("기본 가중치의 평균 단계"), YSAmmoTest::AverageLevel(Weights, 1.f), 1.75, 0.08);
	TestTrue(TEXT("운이 오르면 평균 단계가 오른다"), YSAmmoTest::AverageLevel(Weights, 1.5f) > YSAmmoTest::AverageLevel(Weights, 1.f) + 0.2);

	FRandomStream Stream(1);
	TestEqual(TEXT("단계가 하나면 늘 1단계"), UYSAmmoQueueComponent::RollLevel({ 1.f }, 3.f, Stream), 1);
	TestEqual(TEXT("가중치 0 인 단계는 나오지 않는다"), UYSAmmoQueueComponent::RollLevel({ 0.f, 1.f, 0.f }, 1.f, Stream), 2);
	TestEqual(TEXT("가중치가 비어도 1단계"), UYSAmmoQueueComponent::RollLevel({}, 1.f, Stream), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSAmmoSpawnTest, "MNYS.Ammo.Spawn", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FYSAmmoSpawnTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());

	AActor* Shooter = World->SpawnActor<AActor>();
	UYSAbilitySystemComponent* ASC = NewObject<UYSAbilitySystemComponent>(Shooter);
	ASC->RegisterComponent();
	ASC->InitAbilityActorInfo(Shooter, Shooter);
	ASC->AddAttributeSetSubobject(NewObject<UYSCharacterAttributeSetBase>(Shooter));

	const FGameplayAttribute CountAttribute = UYSCharacterAttributeSetBase::GetRangeAttackCountAttribute();
	ASC->SetNumericAttributeBase(UYSCharacterAttributeSetBase::GetMaxRangeAttackCountAttribute(), 5.f);
	ASC->SetNumericAttributeBase(CountAttribute, 2.f);

	UYSAmmoQueueComponent* AmmoQueue = NewObject<UYSAmmoQueueComponent>(Shooter);
	FindFProperty<FObjectProperty>(UYSAmmoQueueComponent::StaticClass(), TEXT("AmmoTable"))->SetObjectPropertyValue_InContainer(AmmoQueue, YSAmmoTest::MakeTable());
	FindFProperty<FFloatProperty>(UYSAmmoQueueComponent::StaticClass(), TEXT("EmptyDamageScale"))->SetPropertyValue_InContainer(AmmoQueue, 0.5f);
	Shooter->DispatchBeginPlay();
	AmmoQueue->RegisterComponent();
	TestEqual(TEXT("장수만큼 채워진다"), AmmoQueue->GetQueue().Num(), 2);

	FYSSpawnActorConfig Config;
	Config.ActorClass = AYSAttackableBase::StaticClass();
	const FYSTransformPolicyContext PolicyContext(Shooter);

	AActor* Plain = UYSBlueprintFunctionLibrary::SpawnByConfig(Shooter, Config, PolicyContext);
	TestEqual(TEXT("방법을 비운 스폰은 효과를 싣지 않는다"), YSAmmoTest::LoadedEffectCount(Plain), 0);
	TestEqual(TEXT("방법을 비운 스폰은 탄을 쓰지 않는다"), AmmoQueue->GetQueue().Num(), 2);

	Config.AmmoLoad = FInstancedStruct::Make<FYSAmmoLoad_Draw>();
	AActor* Drawn = UYSBlueprintFunctionLibrary::SpawnByConfig(Shooter, Config, PolicyContext);
	TestEqual(TEXT("새로 뽑은 탄은 효과를 싣는다"), YSAmmoTest::LoadedEffectCount(Drawn), 1);
	TestEqual(TEXT("새로 뽑아도 장전된 탄은 그대로다"), AmmoQueue->GetQueue().Num(), 2);

	Config.AmmoLoad.GetMutablePtr<FYSAmmoLoad_Draw>()->Row = TEXT("Fixed");
	AActor* Fixed = UYSBlueprintFunctionLibrary::SpawnByConfig(Shooter, Config, PolicyContext);
	TestEqual(TEXT("행을 정하면 그 행의 효과를 싣는다"), YSAmmoTest::LoadedEffectCount(Fixed), 2);

	Config.AmmoLoad = FInstancedStruct::Make<FYSAmmoLoad_TakeNext>();
	AActor* Loaded = UYSBlueprintFunctionLibrary::SpawnByConfig(Shooter, Config, PolicyContext);
	TestEqual(TEXT("장전된 탄을 쓰는 스폰은 효과를 싣는다"), YSAmmoTest::LoadedEffectCount(Loaded), 1);
	TestEqual(TEXT("탄이 있으면 피해가 그대로다"), YSAmmoTest::LoadedDamageScale(Loaded), 1.f);
	TestEqual(TEXT("장전된 탄을 쓰는 스폰은 한 발을 쓴다"), AmmoQueue->GetQueue().Num(), 1);
	TestEqual(TEXT("장수 어트리뷰트도 같이 준다"), ASC->GetNumericAttribute(CountAttribute), 1.f);

	UYSBlueprintFunctionLibrary::SpawnByConfig(Shooter, Config, PolicyContext);
	AActor* Empty = UYSBlueprintFunctionLibrary::SpawnByConfig(Shooter, Config, PolicyContext);
	TestEqual(TEXT("탄이 없으면 효과 없이 나간다"), YSAmmoTest::LoadedEffectCount(Empty), 0);
	TestEqual(TEXT("탄이 없으면 피해 배율이 실린다"), YSAmmoTest::LoadedDamageScale(Empty), 0.5f);

	Config.AmmoLoad = FInstancedStruct::Make<FYSAmmoLoad_Draw>();
	AActor* DrawnWhenEmpty = UYSBlueprintFunctionLibrary::SpawnByConfig(Shooter, Config, PolicyContext);
	TestEqual(TEXT("빈손이어도 새로 뽑은 탄은 피해가 그대로다"), YSAmmoTest::LoadedDamageScale(DrawnWhenEmpty), 1.f);

	ASC->SetNumericAttributeBase(CountAttribute, 5.f);
	TestEqual(TEXT("다시 채우면 최대까지 찬다"), AmmoQueue->GetQueue().Num(), 5);

	// 앞 칸은 비워 둔다. 목록의 뒤쪽 버프만 걸려도 탄이 줄지 않아야 한다.
	const FArrayProperty* BuffsProperty = FindFProperty<FArrayProperty>(UYSAmmoQueueComponent::StaticClass(), TEXT("InfiniteAmmoBuffs"));
	*BuffsProperty->ContainerPtrToValuePtr<TArray<TSubclassOf<UGameplayEffect>>>(AmmoQueue) = { nullptr, UGameplayEffect::StaticClass() };

	Config.AmmoLoad = FInstancedStruct::Make<FYSAmmoLoad_TakeNext>();
	UYSBlueprintFunctionLibrary::SpawnByConfig(Shooter, Config, PolicyContext);
	TestEqual(TEXT("버프가 없으면 한 발을 쓴다"), AmmoQueue->GetQueue().Num(), 4);

	UGameplayEffect* Buff = NewObject<UGameplayEffect>();
	Buff->DurationPolicy = EGameplayEffectDurationType::Infinite;
	ASC->ApplyGameplayEffectToSelf(Buff, 1.f, ASC->MakeEffectContext());

	AActor* Infinite = UYSBlueprintFunctionLibrary::SpawnByConfig(Shooter, Config, PolicyContext);
	TestEqual(TEXT("버프 중에도 효과를 싣는다"), YSAmmoTest::LoadedEffectCount(Infinite), 1);
	TestEqual(TEXT("버프 중에는 장수가 그대로다"), AmmoQueue->GetQueue().Num(), 4);
	TestEqual(TEXT("버프 중에는 장수 어트리뷰트도 그대로다"), ASC->GetNumericAttribute(CountAttribute), 4.f);

	ASC->SetNumericAttributeBase(CountAttribute, 0.f);
	AActor* InfiniteWhenEmpty = UYSBlueprintFunctionLibrary::SpawnByConfig(Shooter, Config, PolicyContext);
	TestEqual(TEXT("버프 중에는 빈손이어도 효과를 싣는다"), YSAmmoTest::LoadedEffectCount(InfiniteWhenEmpty), 1);
	TestEqual(TEXT("버프 중에는 빈손이어도 피해가 그대로다"), YSAmmoTest::LoadedDamageScale(InfiniteWhenEmpty), 1.f);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
