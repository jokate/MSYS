#include "UI/YSGrowthScreenWidget.h"

#include "Character/Components/YSMemberStatComponent.h"
#include "CommonButtonBase.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Data/YSDataStruct.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "Growth/YSGrowthSubsystem.h"
#include "Input/CommonUIInputTypes.h"
#include "Subsystem/YSRunSubsystem.h"
#include "UI/YSGrowthCardWidget.h"
#include "YSDeveloperSettings.h"

UYSGrowthSubsystem* UYSGrowthScreenWidget::GetGrowth() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UYSGrowthSubsystem>() : nullptr;
}

void UYSGrowthScreenWidget::NativeOnInitialized()
{
	// Super 가 팝업 공통의 닫기 키를 건다.
	Super::NativeOnInitialized();

	const auto Bind = [this](const UInputAction* Action, int32 Step)
	{
		if ( Action != nullptr )
		{
			RegisterUIActionBinding(FBindUIActionArgs(Action, true, FSimpleDelegate::CreateUObject(this, &ThisClass::ShiftMember, Step)));
		}
	};

	Bind(PrevMemberAction, -1);
	Bind(NextMemberAction, 1);
}

void UYSGrowthScreenWidget::NativeOnActivated()
{
	// 조종하는 대원부터 본다. 고를 카드가 없으면 Refresh 가 다음 대원으로 넘긴다.
	SelectedMember = FindControlledMember();

	// Super 가 포커스 대상을 묻는다. 그 전에 카드가 있어야 패드가 바로 움직인다.
	Refresh();

	if ( UYSGrowthSubsystem* Growth = GetGrowth() )
	{
		GrowthChangedHandle = Growth->OnGrowthChanged.AddUObject(this, &ThisClass::Refresh);
	}

	SkipClickedHandle = SkipButton->OnClicked().AddUObject(this, &ThisClass::HandleSkipClicked);
	MemberClickedHandle = MemberButton->OnClicked().AddUObject(this, &ThisClass::ShiftMember, 1);

	Super::NativeOnActivated();
}

void UYSGrowthScreenWidget::NativeOnDeactivated()
{
	if ( UYSGrowthSubsystem* Growth = GetGrowth() )
	{
		Growth->OnGrowthChanged.Remove(GrowthChangedHandle);
	}

	SkipButton->OnClicked().Remove(SkipClickedHandle);
	MemberButton->OnClicked().Remove(MemberClickedHandle);

	Super::NativeOnDeactivated();
}

UWidget* UYSGrowthScreenWidget::NativeGetDesiredFocusTarget() const
{
	return CardPanel->GetChildrenCount() > 0 ? CardPanel->GetChildAt(0) : SkipButton.Get();
}

void UYSGrowthScreenWidget::Refresh()
{
	UYSGrowthSubsystem* Growth = GetGrowth();

	if ( Growth == nullptr || CardClass == nullptr )
	{
		return;
	}

	CardPanel->ClearChildren();
	const int32 Pending = Growth->FindPendingMember(SelectedMember);

	if ( Pending == INDEX_NONE )
	{
		DeactivateWidget();
		return;
	}

	SelectedMember = Pending;

	for ( const FName& Row : Growth->GetMember(SelectedMember)->OfferedCards )
	{
		UYSGrowthCardWidget* Card = CreateWidget<UYSGrowthCardWidget>(this, CardClass);
		Card->Setup(this, *Growth, Row);
		CardPanel->AddChild(Card);
	}

	RefreshMember(*Growth);
}

void UYSGrowthScreenWidget::RefreshMember(const UYSGrowthSubsystem& Growth)
{
	const UYSRunSubsystem* Run = GetGameInstance()->GetSubsystem<UYSRunSubsystem>();
	const UDataTable* Characters = GetDefault<UYSDeveloperSettings>()->GetCharacterTable();

	if ( Run == nullptr || Characters == nullptr || Run->GetMembers().IsValidIndex(SelectedMember) == false )
	{
		return;
	}

	// 성장의 대원 번호는 런 편성 번호와 같다.
	const FName Row = Run->GetMembers()[SelectedMember].CharacterRow;
	const FYSCharacterInfo* Info = Characters->FindRow<FYSCharacterInfo>(Row, TEXT("GrowthScreen"), false);
	const FYSMemberGrowth& Member = *Growth.GetMember(SelectedMember);
	MemberText->SetText(FText::Format(INVTEXT("{0} · 레벨 {1} · 고를 횟수 {2}"), Info ? Info->DisplayName : FText::FromName(Row), Member.Level, Member.PendingChoices));
}

void UYSGrowthScreenWidget::ShiftMember(int32 Step)
{
	const UYSGrowthSubsystem* Growth = GetGrowth();
	const int32 Next = Growth ? Growth->FindPendingMember(SelectedMember + Step, Step) : INDEX_NONE;

	if ( Next != INDEX_NONE && Next != SelectedMember )
	{
		SelectedMember = Next;
		Refresh();
	}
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
