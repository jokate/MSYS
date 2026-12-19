// Fill out your copyright notice in the Description page of Project Settings.


#include "Interaction/YSInteractionAction.h"

#include "Character/YSPlayerController.h"
#include "Engine/GameInstance.h"
#include "Stage/YSOutpost.h"
#include "Subsystem/YSMetaSubsystem.h"
#include "Subsystem/YSRunSubsystem.h"

void FYSInteractionAction_Sortie::Execute(AYSPlayerController& Controller, AActor* Target) const
{
	UGameInstance* GameInstance = Controller.GetGameInstance();
	UYSRunSubsystem* Run = GameInstance ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( Run == nullptr )
	{
		return;
	}

	Run->StartRun(Controller.GetSortieRoster());
}

void FYSInteractionAction_ResumeRun::Execute(AYSPlayerController& Controller, AActor* Target) const
{
	UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return;
	}

	UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>();

	if ( IsValid(Run) == false )
	{
		return;
	}

	Run->ResumeSavedRun();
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

void FYSInteractionAction_ToggleRosterMember::Execute(AYSPlayerController& Controller, AActor* Target) const
{
	Controller.ToggleSortieRosterMember(CharacterRow);
}

FText FYSInteractionAction_ToggleRosterMember::GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const
{
	return Controller.GetSortieRoster().Contains(CharacterRow) ? RemovePrompt : Prompt;
}

void FYSInteractionAction_ContinueRun::Execute(AYSPlayerController& Controller, AActor* Target) const
{
	UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return;
	}

	UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>();

	if ( IsValid(Run) == false )
	{
		return;
	}

	Run->ContinueRun();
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

void FYSInteractionAction_ReturnFromRun::Execute(AYSPlayerController& Controller, AActor* Target) const
{
	UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return;
	}

	UYSRunSubsystem* Run = GameInstance->GetSubsystem<UYSRunSubsystem>();

	if ( IsValid(Run) == false )
	{
		return;
	}

	Run->ReturnFromRun();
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

void FYSInteractionAction_RequestSettlement::Execute(AYSPlayerController& Controller, AActor* Target) const
{
	UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return;
	}

	UYSMetaSubsystem* Meta = GameInstance->GetSubsystem<UYSMetaSubsystem>();

	if ( IsValid(Meta) == false )
	{
		return;
	}

	Meta->RequestSettlement();
}

void FYSInteractionAction_PurchaseUnlock::Execute(AYSPlayerController& Controller, AActor* Target) const
{
	UGameInstance* GameInstance = Controller.GetGameInstance();

	if ( IsValid(GameInstance) == false )
	{
		return;
	}

	UYSMetaSubsystem* Meta = GameInstance->GetSubsystem<UYSMetaSubsystem>();

	if ( IsValid(Meta) == false )
	{
		return;
	}

	Meta->TryPurchaseUnlock(UnlockId);
}

void FYSInteractionAction_GrantRunEffect::Execute(AYSPlayerController& Controller, AActor* Target) const
{
	AYSOutpost* Outpost = Cast<AYSOutpost>(Target);
	UGameInstance* GameInstance = Controller.GetGameInstance();
	UYSRunSubsystem* Run = GameInstance ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( IsValid(Outpost) == false || Run == nullptr || Outpost->IsCompleted() )
	{
		return;
	}

	// 처리부터 한다. 런 중이 아니거나 이미 처리한 거점이면 효과를 주지 않는다.
	Outpost->Complete();

	if ( Outpost->IsCompleted() == false )
	{
		return;
	}

	Run->GrantEffects(RunEffect, InstantEffect);
}
