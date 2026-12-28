#include "UI/YSRecipeEntryWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Parts/YSCraftSubsystem.h"
#include "Parts/YSInventorySubsystem.h"
#include "UI/YSCraftPageWidget.h"

void UYSRecipeEntryWidget::Setup(UYSCraftPageWidget* InPage, FName InRecipeRow)
{
	Page = InPage;
	RecipeRow = InRecipeRow;
	Refresh();
}

void UYSRecipeEntryWidget::Refresh()
{
	const UYSInventorySubsystem* Inventory = Page.IsValid() ? Page->GetInventory() : nullptr;
	const UYSCraftSubsystem* Craft = Page.IsValid() ? Page->GetCraft() : nullptr;
	const FYSRecipeDefinition* Recipe = Inventory ? Inventory->FindRecipe(RecipeRow) : nullptr;
	const FYSPartDefinition* Result = Recipe ? Inventory->FindDefinition(Recipe->ResultPart) : nullptr;

	if ( NameText )
	{
		NameText->SetText(Result ? Result->DisplayName : FText::FromName(RecipeRow));
	}

	if ( Icon )
	{
		const bool bHasIcon = Result && Result->Icon;
		Icon->SetVisibility(bHasIcon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

		if ( bHasIcon )
		{
			Icon->SetBrushFromTexture(Result->Icon);
		}
	}

	if ( CostText )
	{
		// 「쇠 2/3 · 천 1/1」. 가진 수 / 드는 수.
		TArray<FText> Lines;

		for ( const FYSMaterialAmount& Cost : Recipe ? Recipe->Costs : TArray<FYSMaterialAmount>() )
		{
			const FYSMaterialDefinition* Material = Inventory->FindMaterial(Cost.Material);
			const FText Name = Material ? Material->DisplayName : FText::FromName(Cost.Material);
			Lines.Add(FText::Format(INVTEXT("{0} {1}/{2}"), Name, Inventory->GetMaterial(Cost.Material), Cost.Amount));
		}

		CostText->SetText(FText::Join(INVTEXT(" · "), Lines));
	}

	OnBlockChanged(Craft ? Craft->GetCraftBlock(RecipeRow) : EYSCraftBlock::InvalidRecipe);
}

void UYSRecipeEntryWidget::OnBlockChanged_Implementation(EYSCraftBlock Block)
{
	SetRenderOpacity(Block == EYSCraftBlock::None ? 1.f : 0.45f);
}

void UYSRecipeEntryWidget::NativeOnClicked()
{
	Super::NativeOnClicked();

	if ( Page.IsValid() )
	{
		Page->RequestCraft(RecipeRow);
	}
}
