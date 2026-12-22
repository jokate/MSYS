#include "UI/YSCraftPageWidget.h"

#include "Algo/StableSort.h"
#include "Components/PanelWidget.h"
#include "Engine/GameInstance.h"
#include "Parts/YSCraftSubsystem.h"
#include "Parts/YSPartSubsystem.h"
#include "UI/YSRecipeEntryWidget.h"

UYSPartSubsystem* UYSCraftPageWidget::GetParts() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UYSPartSubsystem>() : nullptr;
}

UYSCraftSubsystem* UYSCraftPageWidget::GetCraft() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UYSCraftSubsystem>() : nullptr;
}

void UYSCraftPageWidget::NativeOnActivated()
{
	// Super 가 포커스 대상을 묻는다. 그 전에 줄이 있어야 패드가 바로 움직인다.
	RebuildRecipes();

	// 인벤토리 빈 칸이 제작 가능을 바꾼다.
	if ( UYSPartSubsystem* Parts = GetParts() )
	{
		PartsChangedHandle = Parts->OnPartsChanged.AddUObject(this, &ThisClass::RefreshCraft);
	}

	if ( UYSCraftSubsystem* Craft = GetCraft() )
	{
		CraftChangedHandle = Craft->OnCraftChanged.AddUObject(this, &ThisClass::RefreshCraft);
	}

	Super::NativeOnActivated();
}

void UYSCraftPageWidget::NativeOnDeactivated()
{
	if ( UYSPartSubsystem* Parts = GetParts() )
	{
		Parts->OnPartsChanged.Remove(PartsChangedHandle);
	}

	if ( UYSCraftSubsystem* Craft = GetCraft() )
	{
		Craft->OnCraftChanged.Remove(CraftChangedHandle);
	}

	Super::NativeOnDeactivated();
}

UWidget* UYSCraftPageWidget::NativeGetDesiredFocusTarget() const
{
	return RecipePanel->GetChildAt(0);
}

bool UYSCraftPageWidget::RequestCraft(FName RecipeRow)
{
	UYSCraftSubsystem* Craft = GetCraft();
	return Craft && Craft->Craft(RecipeRow);
}

void UYSCraftPageWidget::RebuildRecipes()
{
	const UYSCraftSubsystem* Craft = GetCraft();

	if ( RecipeClass == nullptr || Craft == nullptr )
	{
		return;
	}

	RecipePanel->ClearChildren();
	RecipeWidgets.Reset();

	TArray<FName> Known;
	Craft->GetKnownRecipes(Known);

	for ( const FName& Row : Known )
	{
		UYSRecipeEntryWidget* Entry = CreateWidget<UYSRecipeEntryWidget>(this, RecipeClass);
		Entry->Setup(this, Row);
		RecipePanel->AddChild(Entry);
		RecipeWidgets.Add(Entry);
	}

	if ( IsValid(EmptyNotice) )
	{
		EmptyNotice->SetVisibility(RecipeWidgets.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	RefreshCraft();
}

void UYSCraftPageWidget::RefreshCraft()
{
	const UYSCraftSubsystem* Craft = GetCraft();

	if ( Craft == nullptr )
	{
		return;
	}

	// 화면이 열린 동안 레시피를 줍지 않는다. 그래도 수가 다르면 목록을 새로 만든다.
	TArray<FName> Known;
	Craft->GetKnownRecipes(Known);

	if ( Known.Num() != RecipeWidgets.Num() )
	{
		RebuildRecipes();
		return;
	}

	for ( UYSRecipeEntryWidget* Entry : RecipeWidgets )
	{
		Entry->Refresh();
	}

	// 지금 만들 수 있는 레시피를 위로 올린다 (Design 03 §04). 같은 묶음 안에서는 표 순서다.
	TArray<UYSRecipeEntryWidget*> Sorted(RecipeWidgets);
	Algo::StableSortBy(Sorted, [Craft](const UYSRecipeEntryWidget* Entry) { return Craft->GetCraftBlock(Entry->GetRecipeRow()) != EYSCraftBlock::None; });

	// 누른 줄의 클릭 처리 안에서도 불린다. 순서가 같으면 판을 건드리지 않는다.
	bool bSameOrder = RecipePanel->GetChildrenCount() == Sorted.Num();

	for ( int32 Index = 0; bSameOrder && Index < Sorted.Num(); ++Index )
	{
		bSameOrder = RecipePanel->GetChildAt(Index) == Sorted[Index];
	}

	if ( bSameOrder )
	{
		return;
	}

	RecipePanel->ClearChildren();

	for ( UYSRecipeEntryWidget* Entry : Sorted )
	{
		RecipePanel->AddChild(Entry);
	}
}
