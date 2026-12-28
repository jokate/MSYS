#include "UI/YSMaterialTextWidget.h"

#include "Components/TextBlock.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Parts/YSInventorySubsystem.h"
#include "YSDeveloperSettings.h"

UYSInventorySubsystem* UYSMaterialTextWidget::GetInventory() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UYSInventorySubsystem>() : nullptr;
}

void UYSMaterialTextWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if ( UYSInventorySubsystem* Inventory = GetInventory() )
	{
		InventoryChangedHandle = Inventory->OnInventoryChanged.AddUObject(this, &ThisClass::Refresh);
	}

	Refresh();
}

void UYSMaterialTextWidget::NativeDestruct()
{
	if ( UYSInventorySubsystem* Inventory = GetInventory() )
	{
		Inventory->OnInventoryChanged.Remove(InventoryChangedHandle);
	}

	Super::NativeDestruct();
}

void UYSMaterialTextWidget::Refresh()
{
	const UYSInventorySubsystem* Inventory = GetInventory();
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetMaterialTable();

	if ( Inventory == nullptr || Table == nullptr )
	{
		return;
	}

	TArray<FText> Lines;

	const UDataTable* CurrencyTable = GetDefault<UYSDeveloperSettings>()->GetRunCurrencyTable();
	const TArray<FName> CurrencyRows = CurrencyTable ? CurrencyTable->GetRowNames() : TArray<FName>();

	// 0 이어도 보인다. 상점에서 얼마가 모자란지 알아야 한다.
	if ( CurrencyRows.IsEmpty() == false )
	{
		const FYSRunCurrencyDefinition* Currency = CurrencyTable->FindRow<FYSRunCurrencyDefinition>(CurrencyRows[0], TEXT("MaterialText"));
		Lines.Add(FText::Format(INVTEXT("{0} {1}"), Currency->DisplayName, Inventory->GetRunCurrency()));
	}

	for ( const FName& Row : Table->GetRowNames() )
	{
		if ( const int32 Count = Inventory->GetMaterial(Row) )
		{
			Lines.Add(FText::Format(INVTEXT("{0} {1}"), Inventory->FindMaterial(Row)->DisplayName, Count));
		}
	}

	MaterialText->SetText(FText::Join(INVTEXT(" · "), Lines));
}
