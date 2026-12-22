#include "UI/YSMenuWidget.h"

#include "CommonActivatableWidgetSwitcher.h"
#include "InputAction.h"
#include "UI/YSMenuPageWidget.h"
#include "UI/YSMenuTabButton.h"
#include "UI/YSMenuTabListWidget.h"

void UYSMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	for ( const FYSMenuTab& Tab : Tabs )
	{
		if ( Tab.PageClass == nullptr || TabButtonClass == nullptr || Pages.Contains(Tab.TabId) )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Menu] 탭 %s 을 만들지 못했다. 페이지 · 탭 버튼 클래스와 탭 ID 중복을 확인한다."), *Tab.TabId.ToString());
			continue;
		}

		UYSMenuPageWidget* Page = CreateWidget<UYSMenuPageWidget>(this, Tab.PageClass);
		Page->OnNoticeChanged.AddUObject(this, &ThisClass::RefreshNotices);
		Pages.Add(Tab.TabId, Page);
		PageSwitcher->AddChild(Page);
	}
}

void UYSMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	TabList->SetLinkedSwitcher(PageSwitcher);

	// 팝업 스택이 위젯을 다시 쓴다. 탭 목록은 내려갈 때 등록을 비울 수 있어 올라올 때마다 빠진 탭을 채운다.
	for ( const FYSMenuTab& Tab : Tabs )
	{
		const TObjectPtr<UYSMenuPageWidget>* Page = Pages.Find(Tab.TabId);

		if ( Page == nullptr || TabList->GetTabButtonBaseByID(Tab.TabId) != nullptr )
		{
			continue;
		}

		TabList->RegisterTab(Tab.TabId, TabButtonClass, *Page);

		if ( UYSMenuTabButton* Button = Cast<UYSMenuTabButton>(TabList->GetTabButtonBaseByID(Tab.TabId)) )
		{
			Button->SetLabel(Tab.Label);
		}
	}
}

void UYSMenuWidget::PrepareToOpen(const UInputAction* OpenAction)
{
	const FYSMenuTab* Tab = FindTab(OpenAction);

	if ( Tab == nullptr && Tabs.IsEmpty() == false )
	{
		Tab = &Tabs[0];
	}

	OpenTabId = Tab != nullptr ? Tab->TabId : NAME_None;
}

void UYSMenuWidget::NativeOnActivated()
{
	// Super 가 보이는 페이지를 켠다. 그 전에 탭을 골라야 다른 페이지가 한 번 켜졌다 꺼지지 않는다.
	TabList->SelectTabByID(OpenTabId, true);
	RefreshNotices();

	Super::NativeOnActivated();
}

bool UYSMenuWidget::NativeOnHandleBackAction()
{
	const TObjectPtr<UYSMenuPageWidget>* Page = Pages.Find(TabList->GetActiveTab());

	if ( Page != nullptr && (*Page)->GoBack() )
	{
		return true;
	}

	return Super::NativeOnHandleBackAction();
}

void UYSMenuWidget::HandleShortcut(const UInputAction* Action)
{
	const FYSMenuTab* Tab = FindTab(Action);

	if ( Tab == nullptr || Tab->TabId == TabList->GetActiveTab() )
	{
		Super::HandleShortcut(Action);
		return;
	}

	TabList->SelectTabByID(Tab->TabId);
}

void UYSMenuWidget::GetShortcutActions(TArray<const UInputAction*>& OutActions) const
{
	Super::GetShortcutActions(OutActions);

	for ( const FYSMenuTab& Tab : Tabs )
	{
		OutActions.Add(Tab.ShortcutAction);
	}
}

const FYSMenuTab* UYSMenuWidget::FindTab(const UInputAction* Action) const
{
	if ( Action == nullptr )
	{
		return nullptr;
	}

	return Tabs.FindByPredicate([Action](const FYSMenuTab& Tab) { return Tab.ShortcutAction == Action; });
}

void UYSMenuWidget::RefreshNotices()
{
	for ( const TPair<FName, TObjectPtr<UYSMenuPageWidget>>& Pair : Pages )
	{
		if ( UYSMenuTabButton* Button = Cast<UYSMenuTabButton>(TabList->GetTabButtonBaseByID(Pair.Key)) )
		{
			Button->SetNotice(Pair.Value->HasNotice());
		}
	}
}
