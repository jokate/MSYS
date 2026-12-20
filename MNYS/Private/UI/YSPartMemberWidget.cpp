#include "UI/YSPartMemberWidget.h"

#include "YSDeveloperSettings.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Data/YSDataStruct.h"
#include "Engine/DataTable.h"
#include "Subsystem/YSRunSubsystem.h"
#include "UI/YSPartDragOperation.h"
#include "UI/YSPartScreenWidget.h"
#include "UI/YSPartSlotWidget.h"

void UYSPartMemberWidget::Setup(UYSPartScreenWidget* InScreen, int32 InMember, TSubclassOf<UYSPartSlotWidget> SlotClass, TArray<TObjectPtr<UYSPartSlotWidget>>& OutSlots)
{
	Screen = InScreen;
	Member = InMember;
	bPortraitHint = false;
	LoadoutPanel->ClearChildren();

	const int32 SlotCount = GetDefault<UYSDeveloperSettings>()->PartSlotLayout.Num();

	for ( int32 Index = 0; Index < SlotCount; ++Index )
	{
		UYSPartSlotWidget* PartSlot = CreateWidget<UYSPartSlotWidget>(this, SlotClass);
		LoadoutPanel->AddChild(PartSlot);
		PartSlot->Setup(InScreen, FYSPartLocation(Member, Index));
		OutSlots.Add(PartSlot);
	}

	// 파츠의 대원 번호는 런 편성 번호와 같다.
	const UYSRunSubsystem* Run = GetGameInstance()->GetSubsystem<UYSRunSubsystem>();
	const UDataTable* Characters = GetDefault<UYSDeveloperSettings>()->GetCharacterTable();
	const bool bHasMember = Run && Characters && Run->GetMembers().IsValidIndex(Member);
	const FYSCharacterInfo* Info = bHasMember ? Characters->FindRow<FYSCharacterInfo>(Run->GetMembers()[Member].CharacterRow, TEXT("PartScreen"), false) : nullptr;

	if ( IsValid(NameText) )
	{
		NameText->SetText(Info ? Info->DisplayName : FText::GetEmpty());
	}

	if ( IsValid(Portrait) )
	{
		Portrait->SetBrushFromTexture(Info ? Info->Portrait.Get() : nullptr);
	}
}

void UYSPartMemberWidget::SetSelected(bool bSelected)
{
	OnSelectedChanged(bSelected);
}

bool UYSPartMemberWidget::NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	const bool bOverPortrait = Cast<UYSPartDragOperation>(InOperation) != nullptr && IsOverPortrait(InDragDropEvent);
	SetPortraitHint(bOverPortrait && Screen.IsValid() && Screen->CanDropOnMember(Member));

	return Super::NativeOnDragOver(InGeometry, InDragDropEvent, InOperation);
}

void UYSPartMemberWidget::NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	SetPortraitHint(false);
	Super::NativeOnDragLeave(InDragDropEvent, InOperation);
}

bool UYSPartMemberWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	const UYSPartDragOperation* Operation = Cast<UYSPartDragOperation>(InOperation);
	SetPortraitHint(false);

	if ( Operation == nullptr || Screen.IsValid() == false || IsOverPortrait(InDragDropEvent) == false )
	{
		return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation);
	}

	return Screen->QuickMoveToMember(Operation->From, Member);
}

void UYSPartMemberWidget::SetPortraitHint(bool bPlaceable)
{
	if ( bPortraitHint != bPlaceable )
	{
		bPortraitHint = bPlaceable;
		OnPortraitDropHint(bPlaceable);
	}
}

bool UYSPartMemberWidget::IsOverPortrait(const FPointerEvent& InEvent) const
{
	return IsValid(Portrait) && Portrait->GetCachedGeometry().IsUnderLocation(InEvent.GetScreenSpacePosition());
}
