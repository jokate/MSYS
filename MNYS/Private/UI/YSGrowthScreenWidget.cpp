#include "UI/YSGrowthScreenWidget.h"

#include "Character/Components/YSMemberStatComponent.h"
#include "CommonButtonBase.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Data/YSDataStruct.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "Growth/YSGrowthSubsystem.h"
#include "Subsystem/YSRunSubsystem.h"
#include "UI/YSGrowthCardWidget.h"
#include "UI/YSGrowthMemberWidget.h"
#include "YSDeveloperSettings.h"

UYSGrowthSubsystem* UYSGrowthScreenWidget::GetGrowth() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UYSGrowthSubsystem>() : nullptr;
}

void UYSGrowthScreenWidget::NativeOnActivated()
{
	// 고를 대원이 한 명뿐이어도 대원 선택부터 보인다.
	SelectedMember = INDEX_NONE;

	// Super 가 포커스 대상을 묻는다. 그 전에 대원이 있어야 패드가 바로 움직인다.
	Refresh();

	if ( UYSGrowthSubsystem* Growth = GetGrowth() )
	{
		GrowthChangedHandle = Growth->OnGrowthChanged.AddUObject(this, &ThisClass::Refresh);
	}

	SkipClickedHandle = SkipButton->OnClicked().AddUObject(this, &ThisClass::HandleSkipClicked);

	Super::NativeOnActivated();
}

void UYSGrowthScreenWidget::NativeOnDeactivated()
{
	if ( UYSGrowthSubsystem* Growth = GetGrowth() )
	{
		Growth->OnGrowthChanged.Remove(GrowthChangedHandle);
	}

	SkipButton->OnClicked().Remove(SkipClickedHandle);

	Super::NativeOnDeactivated();
}

UWidget* UYSGrowthScreenWidget::NativeGetDesiredFocusTarget() const
{
	if ( SelectedMember != INDEX_NONE )
	{
		return CardPanel->GetChildrenCount() > 0 ? CardPanel->GetChildAt(0) : SkipButton.Get();
	}

	// 조종하는 대원부터 본다. 고를 카드가 없으면 그다음 대원이다.
	const UYSGrowthSubsystem* Growth = GetGrowth();
	return Growth ? MemberPanel->GetChildAt(Growth->FindPendingMember(FindControlledMember())) : nullptr;
}

bool UYSGrowthScreenWidget::HasNotice() const
{
	const UYSGrowthSubsystem* Growth = GetGrowth();
	return Growth != nullptr && Growth->FindPendingMember(0) != INDEX_NONE;
}

bool UYSGrowthScreenWidget::GoBack()
{
	if ( SelectedMember == INDEX_NONE )
	{
		return false;
	}

	SelectMember(INDEX_NONE);
	return true;
}

void UYSGrowthScreenWidget::Refresh()
{
	const UYSGrowthSubsystem* Growth = GetGrowth();

	if ( Growth == nullptr || CardClass == nullptr || MemberClass == nullptr )
	{
		return;
	}

	if ( IsValid(EmptyNotice) )
	{
		EmptyNotice->SetVisibility(HasNotice() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	// 이 대원이 다 골랐으면 대원 선택으로 돌아간다.
	if ( Growth->HasPendingChoice(SelectedMember) == false )
	{
		SelectedMember = INDEX_NONE;
	}

	if ( SelectedMember == INDEX_NONE )
	{
		RebuildMembers(*Growth);
	}
	else
	{
		RebuildCards(*Growth);
	}

	StepSwitcher->SetActiveWidgetIndex(SelectedMember == INDEX_NONE ? 0 : 1);
	RequestRefreshFocus();
	OnNoticeChanged.Broadcast();
}

void UYSGrowthScreenWidget::RebuildMembers(const UYSGrowthSubsystem& Growth)
{
	MemberPanel->ClearChildren();

	for ( int32 Member = 0; Growth.GetMember(Member) != nullptr; ++Member )
	{
		UYSGrowthMemberWidget* Widget = CreateWidget<UYSGrowthMemberWidget>(this, MemberClass);
		Widget->Setup(this, Member, Growth.HasPendingChoice(Member));
		MemberPanel->AddChild(Widget);
	}
}

void UYSGrowthScreenWidget::RebuildCards(const UYSGrowthSubsystem& Growth)
{
	CardPanel->ClearChildren();

	for ( const FName& Row : Growth.GetMember(SelectedMember)->OfferedCards )
	{
		UYSGrowthCardWidget* Card = CreateWidget<UYSGrowthCardWidget>(this, CardClass);
		Card->Setup(this, Growth, Row);
		CardPanel->AddChild(Card);
	}

	MemberText->SetText(DescribeMember(SelectedMember));
}

FText UYSGrowthScreenWidget::DescribeMember(int32 Member) const
{
	const UYSGrowthSubsystem* Growth = GetGrowth();
	const FYSMemberGrowth* MemberGrowth = Growth ? Growth->GetMember(Member) : nullptr;
	const UYSRunSubsystem* Run = GetGameInstance()->GetSubsystem<UYSRunSubsystem>();
	const UDataTable* Characters = GetDefault<UYSDeveloperSettings>()->GetCharacterTable();

	if ( MemberGrowth == nullptr || Run == nullptr || Characters == nullptr || Run->GetMembers().IsValidIndex(Member) == false )
	{
		return FText::GetEmpty();
	}

	// 성장의 대원 번호는 런 편성 번호와 같다.
	const FName Row = Run->GetMembers()[Member].CharacterRow;
	const FYSCharacterInfo* Info = Characters->FindRow<FYSCharacterInfo>(Row, TEXT("GrowthScreen"), false);
	return FText::Format(INVTEXT("{0} · 레벨 {1} · 고를 횟수 {2}"), Info ? Info->DisplayName : FText::FromName(Row), MemberGrowth->Level, MemberGrowth->PendingChoices);
}

void UYSGrowthScreenWidget::SelectMember(int32 Member)
{
	SelectedMember = Member;
	Refresh();
}

int32 UYSGrowthScreenWidget::FindControlledMember() const
{
	const APawn* Pawn = GetOwningPlayerPawn();
	const UYSMemberStatComponent* Stats = Pawn ? Pawn->FindComponentByClass<UYSMemberStatComponent>() : nullptr;
	return Stats && Stats->GetMemberIndex() != INDEX_NONE ? Stats->GetMemberIndex() : 0;
}

void UYSGrowthScreenWidget::RequestPick(FName CardRow)
{
	if ( UYSGrowthSubsystem* Growth = GetGrowth() )
	{
		Growth->PickCard(SelectedMember, CardRow);
	}
}

void UYSGrowthScreenWidget::HandleSkipClicked()
{
	if ( UYSGrowthSubsystem* Growth = GetGrowth() )
	{
		Growth->SkipOffer(SelectedMember);
	}
}
