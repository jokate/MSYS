// Fill out your copyright notice in the Description page of Project Settings.


#include "Interaction/YSInteractionAction.h"

#include "Character/YSPlayerController.h"
#include "Engine/GameInstance.h"
#include "Stage/YSLootChest.h"
#include "Stage/YSOutpost.h"
#include "Subsystem/YSMetaSubsystem.h"
#include "Subsystem/YSRunSubsystem.h"
#include "UI/YSPopupWidget.h"

bool FYSInteractionAction_Sortie::Execute(AYSPlayerController& Controller, AActor* Target)
{
	UGameInstance* GameInstance = Controller.GetGameInstance();
	UYSRunSubsystem* Run = GameInstance ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( Run == nullptr )
	{
		return false;
	}

	return Run->StartRun(Controller.GetSortieRoster());
}

bool FYSInteractionAction_ResumeRun::Execute(AYSPlayerController& Controller, AActor* Target)
{
	UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return false;
	}

	UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>();

	if ( IsValid(Run) == false )
	{
		return false;
	}

	return Run->ResumeSavedRun();
}

FText FYSInteractionAction_ResumeRun::GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const
{
	const UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return FText::GetEmpty();
	}

	const UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>();

	return IsValid(Run) && Run->HasSavedRun() ? Prompt : FText::GetEmpty();
}

bool FYSInteractionAction_ToggleRosterMember::Execute(AYSPlayerController& Controller, AActor* Target)
{
	Controller.ToggleSortieRosterMember(CharacterRow);
	return true;
}

FText FYSInteractionAction_ToggleRosterMember::GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const
{
	return Controller.GetSortieRoster().Contains(CharacterRow) ? RemovePrompt : Prompt;
}

bool FYSInteractionAction_ContinueRun::Execute(AYSPlayerController& Controller, AActor* Target)
{
	UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return false;
	}

	UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>();

	if ( IsValid(Run) == false )
	{
		return false;
	}

	return Run->ContinueRun();
}

FText FYSInteractionAction_ContinueRun::GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const
{
	const UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return FText::GetEmpty();
	}

	const UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>();

	return IsValid(Run) && Run->IsAwaitingChoice() ? Prompt : FText::GetEmpty();
}

bool FYSInteractionAction_ReturnFromRun::Execute(AYSPlayerController& Controller, AActor* Target)
{
	UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return false;
	}

	UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>();

	if ( IsValid(Run) == false )
	{
		return false;
	}

	return Run->ReturnFromRun();
}

FText FYSInteractionAction_ReturnFromRun::GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const
{
	const UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return FText::GetEmpty();
	}

	const UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>();

	return IsValid(Run) && Run->IsAwaitingChoice() ? Prompt : FText::GetEmpty();
}

bool FYSInteractionAction_RequestSettlement::Execute(AYSPlayerController& Controller, AActor* Target)
{
	UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return false;
	}

	UYSMetaSubsystem* Meta = GameInstance->GetSubsystem<UYSMetaSubsystem>();

	if ( IsValid(Meta) == false )
	{
		return false;
	}

	return Meta->RequestSettlement();
}

bool FYSInteractionAction_PurchaseUnlock::Execute(AYSPlayerController& Controller, AActor* Target)
{
	UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return false;
	}

	UYSMetaSubsystem* Meta = GameInstance->GetSubsystem<UYSMetaSubsystem>();

	if ( IsValid(Meta) == false )
	{
		return false;
	}

	return Meta->TryPurchaseUnlock(UnlockId);
}

bool FYSInteractionAction_GrantRunEffect::Execute(AYSPlayerController& Controller, AActor* Target)
{
	AYSOutpost* Outpost = Cast<AYSOutpost>(Target);
	UGameInstance* GameInstance = Controller.GetGameInstance();
	UYSRunSubsystem* Run = GameInstance ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( IsValid(Outpost) == false || Run == nullptr || Outpost->IsCompleted() )
	{
		return false;
	}

	// 처리부터 한다. 런 중이 아니거나 이미 처리한 거점이면 효과를 주지 않는다.
	Outpost->Complete();

	if ( Outpost->IsCompleted() == false )
	{
		return false;
	}

	Run->GrantEffects(RunEffect, InstantEffect);
	return true;
}

bool FYSInteractionAction_PickUpItem::Execute(AYSPlayerController& Controller, AActor* Target)
{
	UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( GameInstance == nullptr || Items.IsEmpty() )
	{
		return false;
	}

	// 들어가는 만큼 받는다. 남은 수는 이 칸에 남는다.
	const int32 Collected = YSItem::CollectStacks(*GameInstance, Items);
	UE_LOG(LogTemp, Log, TEXT("[Item] %s — %d개 받음, 남은 줄 %d"), *GetNameSafe(Target), Collected, Items.Num());

	if ( Items.IsEmpty() && IsValid(Target) )
	{
		Target->Destroy();
	}

	// 하나라도 받았을 때만 「한 뒤 연출」을 튼다.
	return Collected > 0;
}

FText FYSInteractionAction_PickUpItem::GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const
{
	return Items.IsEmpty() ? FText::GetEmpty() : Prompt;
}

bool FYSInteractionAction_CollectZoneLoot::Execute(AYSPlayerController& Controller, AActor* Target)
{
	AYSLootChest* Chest = Cast<AYSLootChest>(Target);

	return IsValid(Chest) && Chest->Collect() > 0;
}

bool FYSInteractionAction_OpenPopup::Execute(AYSPlayerController& Controller, AActor* Target)
{
	if ( PopupClass == nullptr )
	{
		return false;
	}

	Controller.OpenPopup(PopupClass, nullptr);
	return true;
}
