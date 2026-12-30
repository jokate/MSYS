#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "General/YSGameplayTag.h"
#include "Misc/DataValidation.h"
#include "Parts/YSInventorySubsystem.h"
#include "YSAbilitySystemComponent.h"
#include "YSDeveloperSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSInventoryStateTest, "MNYS.Parts.Inventory.State", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSInventoryStateTest::RunTest(const FString& Parameters)
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const UDataTable* Parts = Settings->GetPartTable();
	const UDataTable* Materials = Settings->GetMaterialTable();
	const UDataTable* Recipes = Settings->GetRecipeTable();

	if ( TestTrue(TEXT("표 셋에 행이 있다"), Parts && Materials && Recipes && Parts->GetRowNames().Num() > 0 && Materials->GetRowNames().Num() > 0 && Recipes->GetRowNames().Num() > 0) == false )
	{
		return false;
	}

	const FName Material = Materials->GetRowNames()[0];
	const FName Recipe = Recipes->GetRowNames()[0];

	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	GameInstance->InitializeStandalone();

	UYSInventorySubsystem* Inventory = GameInstance->GetSubsystem<UYSInventorySubsystem>();
	Inventory->ResetForRun({ FName() });
	const int32 Capacity = Inventory->GetFreeInventorySlotCount();

	Inventory->AddToInventory(Parts->GetRowNames()[0]);
	Inventory->AddMaterial(Material, 3);
	Inventory->AddRunRecipe(Recipe);

	TestFalse(TEXT("모자라면 재료를 내지 않는다"), Inventory->SpendMaterials({ { Material, 4 } }));
	TestEqual(TEXT("못 내면 그대로다"), Inventory->GetMaterial(Material), 3);
	TestTrue(TEXT("재료를 낸다"), Inventory->SpendMaterials({ { Material, 1 } }));

	Inventory->AddRunCurrency(100);
	TestFalse(TEXT("모자라면 재화를 내지 않는다"), Inventory->SpendRunCurrency(101));
	TestTrue(TEXT("재화를 낸다"), Inventory->SpendRunCurrency(30));

	const FYSInventorySaveState State = Inventory->CaptureState();
	Inventory->ResetForRun({ FName() });
	TestTrue(TEXT("새 런이면 모두 빈다"), Inventory->GetFreeInventorySlotCount() == Capacity && Inventory->GetMaterials().IsEmpty() && Inventory->GetRunRecipes().IsEmpty() && Inventory->GetRunCurrency() == 0);

	Inventory->RestoreState(State, { FName() });
	TestEqual(TEXT("파츠를 되살린다"), Inventory->GetFreeInventorySlotCount(), Capacity - 1);
	TestEqual(TEXT("재료를 되살린다"), Inventory->GetMaterial(Material), 2);
	TestEqual(TEXT("재화를 되살린다"), Inventory->GetRunCurrency(), 70);
	TestTrue(TEXT("주운 레시피를 되살린다"), Inventory->GetRunRecipes().Contains(Recipe));

	UWorld* World = GameInstance->GetWorld();
	GameInstance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSInventoryOwnerTest, "MNYS.Parts.Inventory.Owner", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSInventoryOwnerTest::RunTest(const FString& Parameters)
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const UDataTable* Table = Settings->GetPartTable();
	const FYSPartDefinition* Part = nullptr;
	FName Row;

	for ( const FName& Name : Table ? Table->GetRowNames() : TArray<FName>() )
	{
		const FYSPartDefinition* Found = Table->FindRow<FYSPartDefinition>(Name, TEXT("InventoryOwnerTest"));

		if ( Found && Found->OwnerCharacter.IsNone() == false && Settings->PartSlotLayout.Contains(Found->SlotKind) )
		{
			Part = Found;
			Row = Name;
			break;
		}
	}

	if ( TestTrue(TEXT("쓰는 캐릭터가 정해진 파츠가 있다"), Part != nullptr) == false )
	{
		return false;
	}

	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	GameInstance->InitializeStandalone();

	UYSInventorySubsystem* Inventory = GameInstance->GetSubsystem<UYSInventorySubsystem>();
	const FName Owner = Part->OwnerCharacter;
	const FName Other(TEXT("OtherCharacter"));
	const int32 Slot = Settings->PartSlotLayout.IndexOfByKey(Part->SlotKind);
	const FYSPartLocation Bag(INDEX_NONE, 0);
	const FYSPartLocation OwnerSlot(0, Slot);
	const FYSPartLocation OtherSlot(1, Slot);

	Inventory->ResetForRun({ Owner, Other });
	Inventory->AddToInventory(Row);
	TestFalse(TEXT("다른 캐릭터에게 끼우지 못한다"), Inventory->MovePart(Bag, OtherSlot));
	TestFalse(TEXT("빠른 장착도 갈 칸이 없다"), Inventory->FindMemberSlot(Bag, 1).IsSet());
	TestTrue(TEXT("쓰는 캐릭터에게 끼운다"), Inventory->MovePart(Bag, OwnerSlot));
	TestFalse(TEXT("낀 채로 다른 캐릭터에게 옮기지 못한다"), Inventory->MovePart(OwnerSlot, OtherSlot));

	const FYSInventorySaveState State = Inventory->CaptureState();
	Inventory->RestoreState(State, { Owner, Other });
	TestTrue(TEXT("이어 하면 낀 채로 돌아온다"), Inventory->GetItem(OwnerSlot)->PartRow == Row);

	Inventory->RestoreState(State, { Other, Owner });
	TestTrue(TEXT("못 쓰는 대원이 끼고 있던 파츠는 인벤토리로 간다"), Inventory->GetItem(OwnerSlot)->IsEmpty() && Inventory->GetItem(Bag)->PartRow == Row);

	UWorld* World = GameInstance->GetWorld();
	GameInstance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

// FYSPartDefinition::IsDataValid 가 에디터에만 있다.
#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYSPartEffectTest, "MNYS.Parts.Effect", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FYSPartEffectTest::RunTest(const FString& Parameters)
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetPartTable();
	const FYSPassiveEffectRow* Passive = nullptr;
	FDataValidationContext Context;

	for ( const FName& Name : Table ? Table->GetRowNames() : TArray<FName>() )
	{
		const FYSPartDefinition* Part = Table->FindRow<FYSPartDefinition>(Name, TEXT("PartEffectTest"));
		TestTrue(FString::Printf(TEXT("%s 의 효과가 맞다"), *Name.ToString()), Part && Part->IsDataValid(Context) == EDataValidationResult::Valid);

		if ( Part && Passive == nullptr && Part->PassiveEffects.Num() > 0 )
		{
			Passive = &Part->PassiveEffects[0];
		}
	}

	if ( TestTrue(TEXT("이벤트 효과가 있는 파츠가 있다"), Passive && Passive->Effect.EffectClass) == false )
	{
		return false;
	}

	UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
	GameInstance->InitializeStandalone();
	UWorld* World = GameInstance->GetWorld();

	AActor* Owner = World->SpawnActor<AActor>();
	UYSAbilitySystemComponent* ASC = NewObject<UYSAbilitySystemComponent>(Owner);
	ASC->RegisterComponent();
	ASC->InitAbilityActorInfo(Owner, Owner);
	ASC->AddSet<UYSCharacterAttributeSetBase>();

	const FGameplayAttribute Attribute = Passive->Effect.EffectClass->GetDefaultObject<UGameplayEffect>()->Modifiers[0].Attribute;
	const float Base = ASC->GetNumericAttribute(Attribute);
	const float Multiplier = Passive->Effect.Magnitudes.FindRef(YSTags::Data_Multiplier);
	FGameplayEventData EventData;

	ASC->SetPartPassives({ *Passive });
	TestEqual(TEXT("파츠 효과는 켜진 어빌리티로 세지 않는다"), ASC->HandleGameplayEvent(Passive->EventTag, &EventData), 0);
	TestEqual(TEXT("이벤트가 오면 배율이 걸린다"), ASC->GetNumericAttribute(Attribute), Base * Multiplier, 0.001f);

	ASC->HandleGameplayEvent(Passive->EventTag, &EventData);
	TestEqual(TEXT("다시 와도 쌓이지 않는다"), ASC->GetNumericAttribute(Attribute), Base * Multiplier, 0.001f);

	ASC->SetPartPassives({ *Passive, *Passive });
	TestEqual(TEXT("파츠를 바꾸면 걸린 효과가 빠진다"), ASC->GetNumericAttribute(Attribute), Base, 0.001f);

	ASC->HandleGameplayEvent(Passive->EventTag, &EventData);
	TestEqual(TEXT("두 개를 끼우면 둘 다 걸린다"), ASC->GetNumericAttribute(Attribute), Base * Multiplier * Multiplier, 0.001f);

	GameInstance->Shutdown();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif

#endif
