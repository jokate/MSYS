#include "UI/YSGrowthCardWidget.h"

#include "Components/TextBlock.h"
#include "GameplayEffect.h"
#include "Growth/YSGrowthSubsystem.h"
#include "UI/YSGrowthScreenWidget.h"

namespace
{
	/** 「MaxHp ×0.80」 한 줄씩. 표시 이름과 꾸밈은 화면을 다듬을 때 바꾼다. */
	FText DescribeEffect(const UGameplayEffect& Effect)
	{
		TArray<FText> Lines;

		for ( const FGameplayModifierInfo& Modifier : Effect.Modifiers )
		{
			float Magnitude = 0.f;
			Modifier.ModifierMagnitude.GetStaticMagnitudeIfPossible(1.f, Magnitude);

			const bool bAdd = Modifier.ModifierOp == EGameplayModOp::AddBase || Modifier.ModifierOp == EGameplayModOp::AddFinal;
			Lines.Add(FText::FromString(FString::Printf(TEXT("%s %s%.2f"), *Modifier.Attribute.GetName(), bAdd ? TEXT("+") : TEXT("×"), Magnitude)));
		}

		return FText::Join(INVTEXT("\n"), Lines);
	}
}

void UYSGrowthCardWidget::Setup(UYSGrowthScreenWidget* InScreen, const UYSGrowthSubsystem& Growth, FName InCardRow)
{
	Screen = InScreen;
	CardRow = InCardRow;

	const FYSGrowthCardDefinition* Card = Growth.FindCard(CardRow);
	const TSubclassOf<UGameplayEffect> Effect = Card ? Card->Effect.LoadSynchronous() : nullptr;

	if ( Effect == nullptr )
	{
		NameText->SetText(FText::FromName(CardRow));
		return;
	}

	NameText->SetText(Card->DisplayName);
	DetailText->SetText(FText::Format(INVTEXT("{0}\n{1}"), UEnum::GetDisplayValueAsText(Card->Grade), DescribeEffect(*Effect.GetDefaultObject())));
}

void UYSGrowthCardWidget::NativeOnClicked()
{
	Super::NativeOnClicked();

	if ( Screen.IsValid() )
	{
		Screen->RequestPick(CardRow);
	}
}
