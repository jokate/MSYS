#include "UI/YSPartScreenWidget.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Character/Components/YSMemberStatComponent.h"
#include "Components/PanelWidget.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "Input/CommonUIInputTypes.h"
#include "Parts/YSCraftSubsystem.h"
#include "Parts/YSInventorySubsystem.h"
#include "UI/YSPartMemberWidget.h"
#include "UI/YSPartSlotWidget.h"

UYSInventorySubsystem* UYSPartScreenWidget::GetInventory() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UYSInventorySubsystem>() : nullptr;
}

UYSCraftSubsystem* UYSPartScreenWidget::GetCraft() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UYSCraftSubsystem>() : nullptr;
}

void UYSPartScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	const auto Bind = [this](const UInputAction* Action, const FSimpleDelegate& Delegate)
	{
		if ( Action != nullptr )
		{
			RegisterUIActionBinding(FBindUIActionArgs(Action, true, Delegate));
		}
	};

	Bind(QuickMoveAction, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleQuickMoveAction));
	Bind(DiscardAction, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleDiscardAction));
	Bind(NextMemberAction, FSimpleDelegate::CreateUObject(this, &ThisClass::SelectNextMember));

	// 두 판의 줄 높이가 달라, 옆 칸을 위치로 찾으면 아래쪽 장착 칸에서 막힌다.
	FCustomWidgetNavigationDelegate ToInventory;
	ToInventory.BindDynamic(this, &UYSPartScreenWidget::GetInventoryEntry);
	MemberPanel->SetNavigationRuleCustomBoundary(EUINavigation::Right, ToInventory);

	FCustomWidgetNavigationDelegate ToLoadout;
	ToLoadout.BindDynamic(this, &UYSPartScreenWidget::GetLoadoutEntry);
	InventoryPanel->SetNavigationRuleCustomBoundary(EUINavigation::Left, ToLoadout);

	// 분해는 바인딩하지 않는다. NativeOnKeyDown · NativeOnKeyUp 이 길게 누르기를 잰다.
}

void UYSPartScreenWidget::NativeOnActivated()
{
	// Super 가 포커스 대상을 묻는다. 그 전에 칸이 있어야 패드가 바로 움직인다.
	Rebuild();

	if ( UYSInventorySubsystem* Inventory = GetInventory() )
	{
		InventoryChangedHandle = Inventory->OnInventoryChanged.AddUObject(this, &ThisClass::RefreshSlots);
	}

	// Super 가 엔진 칸의 화면 전용 매핑을 건다.
	Super::NativeOnActivated();
}

void UYSPartScreenWidget::NativeOnDeactivated()
{
	if ( UYSInventorySubsystem* Inventory = GetInventory() )
	{
		Inventory->OnInventoryChanged.Remove(InventoryChangedHandle);
	}

	DismantlePressedTime = -1.0;

	// 끌던 채 탭을 옮기면 끌기 그림이 다른 탭 위에 남는다.
	UWidgetBlueprintLibrary::CancelDragDrop();

	Super::NativeOnDeactivated();
}

UWidget* UYSPartScreenWidget::NativeGetDesiredFocusTarget() const
{
	// 고른 대원의 첫 장착 칸. 대원이 없으면 첫 칸.
	for ( UYSPartSlotWidget* PartSlot : SlotWidgets )
	{
		if ( PartSlot->GetLocation().Member == SelectedMember && PartSlot->GetLocation().IsInventory() == false )
		{
			return PartSlot;
		}
	}

	return SlotWidgets.IsEmpty() ? nullptr : SlotWidgets[0].Get();
}

UWidget* UYSPartScreenWidget::GetInventoryEntry(EUINavigation InNavigation)
{
	return InventoryPanel->GetChildAt(0);
}

UWidget* UYSPartScreenWidget::GetLoadoutEntry(EUINavigation InNavigation)
{
	return NativeGetDesiredFocusTarget();
}

void UYSPartScreenWidget::Rebuild()
{
	MemberPanel->ClearChildren();
	InventoryPanel->ClearChildren();
	SlotWidgets.Reset();
	MemberWidgets.Reset();

	Held = FYSPartLocation();
	DragSource = FYSPartLocation();
	FocusedSlot = FYSPartLocation();

	const UYSInventorySubsystem* Inventory = GetInventory();
	const int32 MemberCount = Inventory ? Inventory->GetMemberCount() : 0;

	// 런이 끝나면 대원 칸이 0 이 된다. 본부에서 열면 안내만 보인다.
	if ( IsValid(EmptyNotice) )
	{
		EmptyNotice->SetVisibility(MemberCount == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if ( MemberCount == 0 || SlotClass == nullptr || MemberClass == nullptr )
	{
		return;
	}

	for ( int32 Member = 0; Member < MemberCount; ++Member )
	{
		UYSPartMemberWidget* Column = CreateWidget<UYSPartMemberWidget>(this, MemberClass);
		MemberPanel->AddChild(Column);
		Column->Setup(this, Member, SlotClass, SlotWidgets);
		MemberWidgets.Add(Column);
	}

	for ( int32 Index = 0; Index < Inventory->GetPartSlots().Num(); ++Index )
	{
		UYSPartSlotWidget* PartSlot = CreateWidget<UYSPartSlotWidget>(this, SlotClass);
		InventoryPanel->AddChild(PartSlot);
		PartSlot->Setup(this, FYSPartLocation(INDEX_NONE, Index));
		SlotWidgets.Add(PartSlot);
	}

	SelectMember(FindControlledMember());
}

void UYSPartScreenWidget::RefreshSlots()
{
	for ( UYSPartSlotWidget* PartSlot : SlotWidgets )
	{
		PartSlot->Refresh();
	}

	// 끌기가 초상 위에서 끝나면 떠남 알림이 오지 않을 수 있다. 다시 그릴 때 함께 끈다.
	for ( UYSPartMemberWidget* Column : MemberWidgets )
	{
		Column->SetPortraitHint(false);
	}
}

bool UYSPartScreenWidget::RequestMove(const FYSPartLocation& From, const FYSPartLocation& To)
{
	UYSInventorySubsystem* Inventory = GetInventory();
	Held = FYSPartLocation();
	DragSource = FYSPartLocation();

	const bool bMoved = Inventory && Inventory->MovePart(From, To);

	// 옮기면 서브시스템의 OnInventoryChanged 가 칸을 다시 그린다. 못 옮기면 알림이 없으니 표시만 지운다.
	if ( bMoved == false )
	{
		RefreshSlots();
	}

	return bMoved;
}

void UYSPartScreenWidget::QuickMove(const FYSPartLocation& From)
{
	const UYSInventorySubsystem* Inventory = GetInventory();
	const FYSPartLocation To = Inventory ? Inventory->FindQuickTarget(From, SelectedMember) : FYSPartLocation();

	if ( To.IsSet() )
	{
		RequestMove(From, To);
	}
}

bool UYSPartScreenWidget::QuickMoveToMember(const FYSPartLocation& From, int32 Member)
{
	const UYSInventorySubsystem* Inventory = GetInventory();
	const FYSPartLocation To = Inventory && From.Member != Member ? Inventory->FindMemberSlot(From, Member) : FYSPartLocation();

	if ( To.IsSet() == false )
	{
		HandleDragEnded(nullptr);
		return false;
	}

	SelectMember(Member);
	return RequestMove(From, To);
}

void UYSPartScreenWidget::ConfirmSlot(const FYSPartLocation& At)
{
	const UYSInventorySubsystem* Inventory = GetInventory();
	const FYSPartItem* Item = Inventory ? Inventory->GetItem(At) : nullptr;

	// 패드는 끌 수 없다. 한 번 눌러 집고, 다른 칸에서 한 번 더 눌러 놓는다. 같은 칸을 다시 누르면 내려놓는다.
	if ( Held.IsSet() == false || Held == At )
	{
		Held = Held.IsSet() == false && Item && Item->IsEmpty() == false ? At : FYSPartLocation();
		RefreshSlots();
		return;
	}

	RequestMove(Held, At);
}

void UYSPartScreenWidget::BeginDrag(const FYSPartLocation& From)
{
	Held = FYSPartLocation();
	DragSource = From;
	RefreshSlots();
}

void UYSPartScreenWidget::HandleDragEnded(UDragDropOperation* Operation)
{
	if ( DragSource.IsSet() )
	{
		DragSource = FYSPartLocation();
		RefreshSlots();
	}
}

bool UYSPartScreenWidget::CanDropOn(const FYSPartLocation& At) const
{
	const UYSInventorySubsystem* Inventory = GetInventory();
	return Inventory && Inventory->CanMove(GetMoveSource(), At);
}

bool UYSPartScreenWidget::CanDropOnMember(int32 Member) const
{
	const UYSInventorySubsystem* Inventory = GetInventory();
	const FYSPartLocation& From = GetMoveSource();

	// 제 초상에 놓으면 자리를 바꿀 뿐이라 받지 않는다.
	if ( Inventory == nullptr || From.IsSet() == false || From.Member == Member )
	{
		return false;
	}

	return Inventory->FindMemberSlot(From, Member).IsSet();
}

void UYSPartScreenWidget::SetFocusedSlot(const FYSPartLocation& At)
{
	FocusedSlot = At;

	// 대원 칸에 닿으면 빠른 장착이 그 대원에게 간다.
	if ( At.IsInventory() == false )
	{
		SelectMember(At.Member);
	}
}

void UYSPartScreenWidget::ClearFocusedSlot(const FYSPartLocation& At)
{
	// 패드 포커스가 다른 칸으로 옮겨 간 뒤라면 그대로 둔다.
	if ( FocusedSlot == At )
	{
		FocusedSlot = FYSPartLocation();
	}
}

void UYSPartScreenWidget::SelectMember(int32 Member)
{
	const int32 Count = MemberWidgets.Num();
	SelectedMember = Count > 0 ? FMath::Clamp(Member, 0, Count - 1) : INDEX_NONE;

	for ( UYSPartMemberWidget* Column : MemberWidgets )
	{
		Column->SetSelected(Column->GetMember() == SelectedMember);
	}
}

void UYSPartScreenWidget::SelectNextMember()
{
	const int32 Count = MemberWidgets.Num();

	if ( Count > 1 )
	{
		SelectMember((SelectedMember + 1) % Count);
	}
}

int32 UYSPartScreenWidget::FindControlledMember() const
{
	// 폰의 대원 스탯 컴포넌트가 런 편성 번호를 안다. 파츠 칸 번호와 같다.
	const APawn* Pawn = GetOwningPlayerPawn();
	const UYSMemberStatComponent* Stats = Pawn ? Pawn->FindComponentByClass<UYSMemberStatComponent>() : nullptr;
	return Stats && Stats->GetMemberIndex() != INDEX_NONE ? Stats->GetMemberIndex() : 0;
}

void UYSPartScreenWidget::HandleQuickMoveAction()
{
	if ( FocusedSlot.IsSet() )
	{
		QuickMove(FocusedSlot);
	}
}

void UYSPartScreenWidget::HandleDiscardAction()
{
	UYSInventorySubsystem* Inventory = GetInventory();

	if ( Inventory && FocusedSlot.IsSet() )
	{
		Held = FYSPartLocation();
		Inventory->DiscardPart(FocusedSlot);
	}
}

void UYSPartScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if ( DismantlePressedTime >= 0.0 && FPlatformTime::Seconds() - DismantlePressedTime >= DismantleHoldTime )
	{
		// 한 번 누르면 한 번만 분해한다. 다시 하려면 떼고 누른다.
		DismantlePressedTime = -1.0;
		HandleDismantleAction();
	}
}

FReply UYSPartScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if ( IsDismantleKey(InKeyEvent.GetKey()) == false )
	{
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}

	if ( InKeyEvent.IsRepeat() == false )
	{
		DismantlePressedTime = FPlatformTime::Seconds();
	}

	return FReply::Handled();
}

FReply UYSPartScreenWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if ( IsDismantleKey(InKeyEvent.GetKey()) == false )
	{
		return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
	}

	DismantlePressedTime = -1.0;
	return FReply::Handled();
}

bool UYSPartScreenWidget::IsDismantleKey(const FKey& Key) const
{
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const UEnhancedInputLocalPlayerSubsystem* Input = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;

	return DismantleAction != nullptr && Input != nullptr && Input->QueryKeysMappedToAction(DismantleAction).Contains(Key);
}

void UYSPartScreenWidget::HandleDismantleAction()
{
	UYSCraftSubsystem* Craft = GetCraft();

	if ( Craft && FocusedSlot.IsSet() )
	{
		Held = FYSPartLocation();
		Craft->Dismantle(FocusedSlot);
	}
}
