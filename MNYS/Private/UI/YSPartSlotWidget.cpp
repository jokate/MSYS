#include "UI/YSPartSlotWidget.h"

#include "YSDeveloperSettings.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Parts/YSInventorySubsystem.h"
#include "UI/YSPartDragOperation.h"
#include "UI/YSPartScreenWidget.h"

void UYSPartSlotWidget::Setup(UYSPartScreenWidget* InScreen, const FYSPartLocation& InLocation)
{
	Screen = InScreen;
	Location = InLocation;
	Refresh();
}

void UYSPartSlotWidget::Refresh()
{
	const UYSInventorySubsystem* Inventory = Screen.IsValid() ? Screen->GetInventory() : nullptr;
	const FYSPartItem* Item = Inventory ? Inventory->GetItem(Location) : nullptr;
	const FYSPartDefinition* Definition = Item ? Inventory->FindDefinition(Item->PartRow) : nullptr;
	UTexture2D* Texture = Definition ? Definition->Icon.Get() : nullptr;

	if ( IsValid(Icon) )
	{
		Icon->SetBrushFromTexture(Texture);
		Icon->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if ( IsValid(NameText) )
	{
		NameText->SetText(Definition ? Definition->DisplayName : FText::GetEmpty());
	}

	if ( IsValid(KindText) )
	{
		KindText->SetText(GetKindLabel());
	}

	const bool bMoving = Screen.IsValid() && Screen->IsMoving();
	OnStateChanged(Screen.IsValid() && Screen->IsHeld(Location), bMoving, bMoving && Screen->CanDropOn(Location));
}

FText UYSPartSlotWidget::GetKindLabel() const
{
	const TArray<EYSPartSlotKind>& Layout = GetDefault<UYSDeveloperSettings>()->PartSlotLayout;

	if ( Location.IsInventory() || Layout.IsValidIndex(Location.Index) == false )
	{
		return FText::GetEmpty();
	}

	return KindNames.FindRef(Layout[Location.Index]);
}

FReply UYSPartSlotWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// 버튼이 왼쪽 누름을 먼저 가져간다. 끌기 감지는 미리 보기 단계에서 건다.
	if ( InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton )
	{
		return UWidgetBlueprintLibrary::DetectDragIfPressed(InMouseEvent, this, EKeys::LeftMouseButton).NativeReply;
	}

	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UYSPartSlotWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if ( InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton && Screen.IsValid() )
	{
		Screen->QuickMove(Location);
		return FReply::Handled();
	}

	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UYSPartSlotWidget::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
	const UYSInventorySubsystem* Inventory = Screen.IsValid() ? Screen->GetInventory() : nullptr;
	const FYSPartItem* Item = Inventory ? Inventory->GetItem(Location) : nullptr;

	if ( Item == nullptr || Item->IsEmpty() )
	{
		return;
	}

	UYSPartSlotWidget* Visual = CreateWidget<UYSPartSlotWidget>(GetOwningPlayer(), GetClass());
	Visual->Setup(Screen.Get(), Location);

	UYSPartDragOperation* Operation = NewObject<UYSPartDragOperation>(this);
	Operation->From = Location;
	Operation->DefaultDragVisual = Visual;
	Operation->Pivot = EDragPivot::CenterCenter;

	// 칸이 아닌 곳에 놓아도 끝을 알도록 작업에 묶는다. 칸에 놓으면 RequestMove 가 먼저 끝낸다.
	Operation->OnDrop.AddDynamic(Screen.Get(), &UYSPartScreenWidget::HandleDragEnded);
	Operation->OnDragCancelled.AddDynamic(Screen.Get(), &UYSPartScreenWidget::HandleDragEnded);

	Screen->BeginDrag(Location);
	OutOperation = Operation;
}

bool UYSPartSlotWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	const UYSPartDragOperation* Operation = Cast<UYSPartDragOperation>(InOperation);
	return Operation && Screen.IsValid() && Screen->RequestMove(Operation->From, Location);
}

void UYSPartSlotWidget::NativeOnClicked()
{
	Super::NativeOnClicked();

	// 마우스 왼쪽은 끌기가 가져가므로 여기는 패드 · 키보드 확인만 온다.
	if ( Screen.IsValid() )
	{
		Screen->ConfirmSlot(Location);
	}
}

void UYSPartSlotWidget::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);

	if ( Screen.IsValid() )
	{
		Screen->SetFocusedSlot(Location);
	}
}

void UYSPartSlotWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);

	// 마우스는 포커스를 옮기지 않을 수 있다. 버리기 키 · 고른 대원을 올린 칸에 맞춘다.
	if ( Screen.IsValid() )
	{
		Screen->SetFocusedSlot(Location);
	}
}

void UYSPartSlotWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);

	// 칸 밖에서 버리기 키를 눌러도 마지막에 올렸던 파츠가 버려지지 않게 한다.
	if ( Screen.IsValid() )
	{
		Screen->ClearFocusedSlot(Location);
	}
}
