#include "UI/YSPartScreenWidget.h"

#include "Algo/StableSort.h"
#include "Character/Components/YSMemberStatComponent.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "Input/CommonUIInputTypes.h"
#include "Parts/YSCraftSubsystem.h"
#include "Parts/YSPartSubsystem.h"
#include "UI/YSPartMemberWidget.h"
#include "UI/YSPartSlotWidget.h"
#include "UI/YSRecipeEntryWidget.h"
#include "YSDeveloperSettings.h"

UYSPartSubsystem* UYSPartScreenWidget::GetParts() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UYSPartSubsystem>() : nullptr;
}

UYSCraftSubsystem* UYSPartScreenWidget::GetCraft() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UYSCraftSubsystem>() : nullptr;
}

void UYSPartScreenWidget::NativeOnInitialized()
{
	// Super 가 팝업 공통의 닫기 키를 건다.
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
	Bind(PrevMemberAction, FSimpleDelegate::CreateUObject(this, &ThisClass::ShiftMember, -1));
	Bind(NextMemberAction, FSimpleDelegate::CreateUObject(this, &ThisClass::ShiftMember, 1));

	// 분해는 바인딩하지 않는다. NativeOnKeyDown · NativeOnKeyUp 이 길게 누르기를 잰다.
}

void UYSPartScreenWidget::NativeOnActivated()
{
	// Super 가 포커스 대상을 묻는다. 그 전에 칸이 있어야 패드가 바로 움직인다.
	Rebuild();
	RebuildRecipes();

	if ( UYSPartSubsystem* Parts = GetParts() )
	{
		PartsChangedHandle = Parts->OnPartsChanged.AddUObject(this, &ThisClass::RefreshSlots);
	}

	if ( UYSCraftSubsystem* Craft = GetCraft() )
	{
		CraftChangedHandle = Craft->OnCraftChanged.AddUObject(this, &ThisClass::RefreshCraft);
	}

	// Super 가 엔진 칸의 화면 전용 매핑을 건다.
	Super::NativeOnActivated();
}

void UYSPartScreenWidget::NativeOnDeactivated()
{
	if ( UYSPartSubsystem* Parts = GetParts() )
	{
		Parts->OnPartsChanged.Remove(PartsChangedHandle);
	}

	if ( UYSCraftSubsystem* Craft = GetCraft() )
	{
		Craft->OnCraftChanged.Remove(CraftChangedHandle);
	}

	DismantlePressedTime = -1.0;

	// 팝업 스택이 이 위젯을 내린다. 여기서 RemoveFromParent 하지 않는다.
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

void UYSPartScreenWidget::Rebuild()
{
	MemberPanel->ClearChildren();
	InventoryPanel->ClearChildren();
	SlotWidgets.Reset();
	MemberWidgets.Reset();

	Held = FYSPartLocation();
	DragSource = FYSPartLocation();
	FocusedSlot = FYSPartLocation();

	const UYSPartSubsystem* Parts = GetParts();
	const int32 MemberCount = Parts ? Parts->GetMemberCount() : 0;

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

	for ( int32 Index = 0; Index < Parts->GetInventory().Num(); ++Index )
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

	// 인벤토리 빈 칸이 제작 가능을 바꾼다.
	RefreshCraft();
}

bool UYSPartScreenWidget::RequestMove(const FYSPartLocation& From, const FYSPartLocation& To)
{
	UYSPartSubsystem* Parts = GetParts();
	Held = FYSPartLocation();
	DragSource = FYSPartLocation();

	const bool bMoved = Parts && Parts->MovePart(From, To);

	// 옮기면 서브시스템의 OnPartsChanged 가 칸을 다시 그린다. 못 옮기면 알림이 없으니 표시만 지운다.
	if ( bMoved == false )
	{
		RefreshSlots();
	}

	return bMoved;
}

void UYSPartScreenWidget::QuickMove(const FYSPartLocation& From)
{
	const UYSPartSubsystem* Parts = GetParts();
	const FYSPartLocation To = Parts ? Parts->FindQuickTarget(From, SelectedMember) : FYSPartLocation();

	if ( To.IsSet() )
	{
		RequestMove(From, To);
	}
}

bool UYSPartScreenWidget::QuickMoveToMember(const FYSPartLocation& From, int32 Member)
{
	const UYSPartSubsystem* Parts = GetParts();
	const FYSPartLocation To = Parts && From.Member != Member ? Parts->FindMemberSlot(From, Member) : FYSPartLocation();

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
	const UYSPartSubsystem* Parts = GetParts();
	const FYSPartItem* Item = Parts ? Parts->GetItem(At) : nullptr;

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
	const UYSPartSubsystem* Parts = GetParts();
	return Parts && Parts->CanMove(GetMoveSource(), At);
}

bool UYSPartScreenWidget::CanDropOnMember(int32 Member) const
{
	const UYSPartSubsystem* Parts = GetParts();
	const FYSPartLocation& From = GetMoveSource();

	// 제 초상에 놓으면 자리를 바꿀 뿐이라 받지 않는다.
	if ( Parts == nullptr || From.IsSet() == false || From.Member == Member )
	{
		return false;
	}

	return Parts->FindMemberSlot(From, Member).IsSet();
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

void UYSPartScreenWidget::ShiftMember(int32 Step)
{
	const int32 Count = MemberWidgets.Num();

	if ( Count > 1 )
	{
		SelectMember((SelectedMember + Step + Count) % Count);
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
	UYSPartSubsystem* Parts = GetParts();

	if ( Parts && FocusedSlot.IsSet() )
	{
		Held = FYSPartLocation();
		Parts->DiscardPart(FocusedSlot);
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

bool UYSPartScreenWidget::RequestCraft(FName RecipeRow)
{
	UYSCraftSubsystem* Craft = GetCraft();
	return Craft && Craft->Craft(RecipeRow);
}

void UYSPartScreenWidget::RebuildRecipes()
{
	const UYSCraftSubsystem* Craft = GetCraft();

	if ( RecipePanel == nullptr || RecipeClass == nullptr || Craft == nullptr )
	{
		return;
	}

	RecipePanel->ClearChildren();
	RecipeWidgets.Reset();

	TArray<FName> Known;
	Craft->GetKnownRecipes(Known);

	for ( const FName& Row : Known )
	{
		UYSRecipeEntryWidget* Entry = CreateWidget<UYSRecipeEntryWidget>(this, RecipeClass);
		Entry->Setup(this, Row);
		RecipePanel->AddChild(Entry);
		RecipeWidgets.Add(Entry);
	}

	RefreshCraft();
}

void UYSPartScreenWidget::RefreshCraft()
{
	const UYSCraftSubsystem* Craft = GetCraft();

	if ( Craft == nullptr )
	{
		return;
	}

	// 「쇠 4 · 천 2」. 재료 표 순서로, 가진 재료만.
	if ( MaterialText )
	{
		TArray<FText> Lines;
		const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetMaterialTable();

		for ( const FName& Row : Table ? Table->GetRowNames() : TArray<FName>() )
		{
			if ( const int32 Count = Craft->GetMaterial(Row) )
			{
				Lines.Add(FText::Format(INVTEXT("{0} {1}"), Craft->FindMaterial(Row)->DisplayName, Count));
			}
		}

		MaterialText->SetText(FText::Join(INVTEXT(" · "), Lines));
	}

	if ( RecipePanel == nullptr )
	{
		return;
	}

	// 화면이 열린 동안 레시피를 줍지 않는다. 그래도 수가 다르면 목록을 새로 만든다.
	TArray<FName> Known;
	Craft->GetKnownRecipes(Known);

	if ( Known.Num() != RecipeWidgets.Num() )
	{
		RebuildRecipes();
		return;
	}

	for ( UYSRecipeEntryWidget* Entry : RecipeWidgets )
	{
		Entry->Refresh();
	}

	// 지금 만들 수 있는 레시피를 위로 올린다 (Design 03 §04). 같은 묶음 안에서는 표 순서다.
	TArray<UYSRecipeEntryWidget*> Sorted(RecipeWidgets);
	Algo::StableSortBy(Sorted, [Craft](const UYSRecipeEntryWidget* Entry) { return Craft->GetCraftBlock(Entry->GetRecipeRow()) != EYSCraftBlock::None; });

	// 누른 줄의 클릭 처리 안에서도 불린다. 순서가 같으면 판을 건드리지 않는다.
	bool bSameOrder = RecipePanel->GetChildrenCount() == Sorted.Num();

	for ( int32 Index = 0; bSameOrder && Index < Sorted.Num(); ++Index )
	{
		bSameOrder = RecipePanel->GetChildAt(Index) == Sorted[Index];
	}

	if ( bSameOrder )
	{
		return;
	}

	RecipePanel->ClearChildren();

	for ( UYSRecipeEntryWidget* Entry : Sorted )
	{
		RecipePanel->AddChild(Entry);
	}
}
