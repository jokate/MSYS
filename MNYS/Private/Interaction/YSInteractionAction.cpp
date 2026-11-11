// Fill out your copyright notice in the Description page of Project Settings.


#include "Interaction/YSInteractionAction.h"

#include "Character/YSPlayerController.h"
#include "Engine/GameInstance.h"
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

void FYSInteractionAction_ToggleRosterMember::Execute(AYSPlayerController& Controller, AActor* Target) const
{
	Controller.ToggleSortieRosterMember(CharacterRow);
}

FText FYSInteractionAction_ToggleRosterMember::GetPrompt(const AYSPlayerController& Controller, const FText& Prompt) const
{
	return Controller.GetSortieRoster().Contains(CharacterRow) ? RemovePrompt : Prompt;
}
