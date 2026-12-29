#include "UI/YSRosterScreenWidget.h"

#include "Character/YSPlayerController.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Data/YSDataStruct.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Stage/YSRosterPreviewActor.h"
#include "Subsystem/YSMetaSubsystem.h"
#include "Subsystem/YSRunSubsystem.h"
#include "UI/YSRosterEntryWidget.h"
#include "UI/YSStatRadarWidget.h"
#include "YSDeveloperSettings.h"

UYSRosterScreenWidget::UYSRosterScreenWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// 멈추면 모델의 모션과 페이드도 멈춘다.
	bPauseGame = false;
}

void UYSRosterScreenWidget::NativeOnActivated()
{
	AYSPlayerController* Controller = Cast<AYSPlayerController>(GetOwningPlayer());

	for ( TActorIterator<AYSRosterPreviewActor> It(GetWorld()); It; ++It )
	{
		Preview = *It;
		break;
	}

	if ( Preview.IsValid() && IsValid(Controller) )
	{
		// 준비 모션은 모델이 보이기 시작할 때 처음부터 튼다.
		Controller->FadeToViewTarget(Preview.Get(), FadeTime, FSimpleDelegate::CreateWeakLambda(this, [this]()
		{
			ShowCharacter(ShownRow);
		}));
	}

	// Super 가 포커스 대상을 묻는다. 그 전에 카드가 있어야 패드가 바로 움직인다.
	BuildEntries();

	ToggleClickedHandle = ToggleButton->OnClicked().AddUObject(this, &ThisClass::HandleToggleClicked);
	SortieClickedHandle = SortieButton->OnClicked().AddUObject(this, &ThisClass::HandleSortieClicked);

	Super::NativeOnActivated();
}

void UYSRosterScreenWidget::NativeOnDeactivated()
{
	ToggleButton->OnClicked().Remove(ToggleClickedHandle);
	SortieButton->OnClicked().Remove(SortieClickedHandle);

	AYSPlayerController* Controller = Cast<AYSPlayerController>(GetOwningPlayer());

	if ( Preview.IsValid() && IsValid(Controller) && IsValid(Controller->GetPawn()) )
	{
		Controller->FadeToViewTarget(Controller->GetPawn(), FadeTime);
	}

	Super::NativeOnDeactivated();
}

UWidget* UYSRosterScreenWidget::NativeGetDesiredFocusTarget() const
{
	return EntryPanel->GetChildAt(0);
}

void UYSRosterScreenWidget::BuildEntries()
{
	EntryPanel->ClearChildren();

	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetCharacterTable();
	const UGameInstance* GameInstance = GetGameInstance();
	const UYSMetaSubsystem* Meta = GameInstance ? GameInstance->GetSubsystem<UYSMetaSubsystem>() : nullptr;

	if ( Table == nullptr || Meta == nullptr || EntryClass == nullptr )
	{
		return;
	}

	const TArray<FName> Rows = Table->GetRowNames();

	for ( const FName& Row : Rows )
	{
		const FYSCharacterInfo* Info = Table->FindRow<FYSCharacterInfo>(Row, TEXT("RosterScreen"), false);

		if ( Info == nullptr )
		{
			continue;
		}

		UYSRosterEntryWidget* Entry = CreateWidget<UYSRosterEntryWidget>(this, EntryClass);
		Entry->Setup(this, Row, Info->DisplayName, Meta->IsUnlocked(Row));
		EntryPanel->AddChild(Entry);
	}

	if ( Rows.IsEmpty() == false )
	{
		ShowCharacter(Rows.Contains(ShownRow) ? ShownRow : Rows[0]);
	}
}

void UYSRosterScreenWidget::ShowCharacter(FName CharacterRow)
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetCharacterTable();
	const FYSCharacterInfo* Info = Table ? Table->FindRow<FYSCharacterInfo>(CharacterRow, TEXT("RosterScreen"), false) : nullptr;

	if ( Info == nullptr )
	{
		return;
	}

	ShownRow = CharacterRow;
	NameText->SetText(Info->DisplayName);
	DescriptionText->SetText(Info->Description);
	DescriptionText->SetVisibility(Info->Description.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	StatRadar->SetStats(Info->Stats);

	if ( Preview.IsValid() )
	{
		Preview->ShowCharacter(*Info);
	}

	Refresh();
}

void UYSRosterScreenWidget::Refresh()
{
	const AYSPlayerController* Controller = Cast<AYSPlayerController>(GetOwningPlayer());

	if ( IsValid(Controller) == false )
	{
		return;
	}

	const TArray<FName>& Roster = Controller->GetSortieRoster();
	const bool bInRoster = Roster.Contains(ShownRow);

	for ( UWidget* Child : EntryPanel->GetAllChildren() )
	{
		if ( UYSRosterEntryWidget* Entry = Cast<UYSRosterEntryWidget>(Child) )
		{
			Entry->SetInRoster(Roster.Contains(Entry->GetCharacterRow()));
		}
	}

	ToggleText->SetText(bInRoster ? RemoveLabel : AddLabel);
	ToggleButton->SetIsEnabled(bInRoster || Controller->CanAddToSortieRoster(ShownRow));
	SortieButton->SetIsEnabled(Roster.IsEmpty() == false);
	RosterText->SetText(FText::Format(NSLOCTEXT("YSRoster", "RosterCount", "편성 {0} / {1}"), Roster.Num(), GetDefault<UYSDeveloperSettings>()->MaxSortieRosterSize));
}

void UYSRosterScreenWidget::HandleToggleClicked()
{
	if ( AYSPlayerController* Controller = Cast<AYSPlayerController>(GetOwningPlayer()) )
	{
		Controller->ToggleSortieRosterMember(ShownRow);
		Refresh();
	}
}

void UYSRosterScreenWidget::HandleSortieClicked()
{
	const AYSPlayerController* Controller = Cast<AYSPlayerController>(GetOwningPlayer());
	const UGameInstance* GameInstance = GetGameInstance();
	UYSRunSubsystem* Run = GameInstance ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( IsValid(Controller) && Run != nullptr )
	{
		Run->StartRun(Controller->GetSortieRoster());
	}
}
