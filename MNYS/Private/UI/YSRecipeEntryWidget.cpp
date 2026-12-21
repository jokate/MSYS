#include "UI/YSRecipeEntryWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Parts/YSCraftSubsystem.h"
#include "Parts/YSPartSubsystem.h"
#include "UI/YSPartScreenWidget.h"

void UYSRecipeEntryWidget::Setup(UYSPartScreenWidget* InScreen, FName InRecipeRow)
{
	Screen = InScreen;
	RecipeRow = InRecipeRow;
	Refresh();
}

void UYSRecipeEntryWidget::Refresh()
{
	const UYSPartSubsystem* Parts = Screen.IsValid() ? Screen->GetParts() : nullptr;
	const UYSCraftSubsystem* Craft = Screen.IsValid() ? Screen->GetCraft() : nullptr;
	const FYSRecipeDefinition* Recipe = Craft ? Craft->FindRecipe(RecipeRow) : nullptr;
	const FYSPartDefinition* Result = Recipe && Parts ? Parts->FindDefinition(Recipe->ResultPart) : nullptr;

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
			const FYSMaterialDefinition* Material = Craft->FindMaterial(Cost.Material);
			const FText Name = Material ? Material->DisplayName : FText::FromName(Cost.Material);
			Lines.Add(FText::Format(INVTEXT("{0} {1}/{2}"), Name, Craft->GetMaterial(Cost.Material), Cost.Amount));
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

	if ( Screen.IsValid() )
	{
		Screen->RequestCraft(RecipeRow);
	}
}
