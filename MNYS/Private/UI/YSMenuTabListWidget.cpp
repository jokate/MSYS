#include "UI/YSMenuTabListWidget.h"

#include "CommonButtonBase.h"
#include "Components/PanelWidget.h"

void UYSMenuTabListWidget::HandleTabCreation_Implementation(FName TabNameID, UCommonButtonBase* TabButton)
{
	TabPanel->AddChild(TabButton);
}

void UYSMenuTabListWidget::HandleTabRemoval_Implementation(FName TabNameID, UCommonButtonBase* TabButton)
{
	TabButton->RemoveFromParent();
}
