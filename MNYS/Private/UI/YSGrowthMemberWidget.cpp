#include "UI/YSGrowthMemberWidget.h"

#include "Components/TextBlock.h"
#include "UI/YSGrowthScreenWidget.h"

void UYSGrowthMemberWidget::Setup(UYSGrowthScreenWidget* InScreen, int32 InMember, bool bHasPendingChoice)
{
	Screen = InScreen;
	Member = InMember;
	MemberText->SetText(InScreen->DescribeMember(Member));
	SetIsInteractionEnabled(bHasPendingChoice);
}

void UYSGrowthMemberWidget::NativeOnClicked()
{
	Super::NativeOnClicked();

	if ( Screen.IsValid() )
	{
		Screen->SelectMember(Member);
	}
}
