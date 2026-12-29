#include "UI/YSRosterEntryWidget.h"

#include "Components/TextBlock.h"
#include "UI/YSRosterScreenWidget.h"

void UYSRosterEntryWidget::Setup(UYSRosterScreenWidget* InScreen, FName InCharacterRow, const FText& DisplayName, bool bUnlocked)
{
	Screen = InScreen;
	CharacterRow = InCharacterRow;
	NameText->SetText(DisplayName);
	LockMark->SetVisibility(bUnlocked ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UYSRosterEntryWidget::SetInRoster(bool bInRoster)
{
	RosterMark->SetVisibility(bInRoster ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UYSRosterEntryWidget::NativeOnClicked()
{
	Super::NativeOnClicked();

	if ( Screen.IsValid() )
	{
		Screen->ShowCharacter(CharacterRow);
	}
}
