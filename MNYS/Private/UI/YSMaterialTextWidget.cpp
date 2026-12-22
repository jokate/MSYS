#include "UI/YSMaterialTextWidget.h"

#include "Components/TextBlock.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Parts/YSCraftSubsystem.h"
#include "YSDeveloperSettings.h"

UYSCraftSubsystem* UYSMaterialTextWidget::GetCraft() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UYSCraftSubsystem>() : nullptr;
}

void UYSMaterialTextWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if ( UYSCraftSubsystem* Craft = GetCraft() )
	{
		CraftChangedHandle = Craft->OnCraftChanged.AddUObject(this, &ThisClass::Refresh);
	}

	Refresh();
}

void UYSMaterialTextWidget::NativeDestruct()
{
	if ( UYSCraftSubsystem* Craft = GetCraft() )
	{
		Craft->OnCraftChanged.Remove(CraftChangedHandle);
	}

	Super::NativeDestruct();
}

void UYSMaterialTextWidget::Refresh()
{
	const UYSCraftSubsystem* Craft = GetCraft();
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetMaterialTable();

	if ( Craft == nullptr || Table == nullptr )
	{
		return;
	}

	TArray<FText> Lines;

	for ( const FName& Row : Table->GetRowNames() )
	{
		if ( const int32 Count = Craft->GetMaterial(Row) )
		{
			Lines.Add(FText::Format(INVTEXT("{0} {1}"), Craft->FindMaterial(Row)->DisplayName, Count));
		}
	}

	MaterialText->SetText(FText::Join(INVTEXT(" · "), Lines));
}
