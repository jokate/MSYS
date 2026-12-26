// Fill out your copyright notice in the Description page of Project Settings.


#include "Stage/YSZoneObjectiveComponent.h"

#include "Engine/World.h"
#include "Framework/YSGameModeBase.h"
#include "GameFramework/Actor.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Subsystem/YSRunSubsystem.h"

UYSZoneObjectiveComponent::UYSZoneObjectiveComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UYSZoneObjectiveComponent::Begin()
{
	if ( bBegun || bCompleted || bZoneCleared )
	{
		return;
	}

	bBegun = true;
	NotifyChanged();
}

void UYSZoneObjectiveComponent::Complete()
{
	if ( bCompleted )
	{
		return;
	}

	bCompleted = true;
	NotifyChanged();
}

void UYSZoneObjectiveComponent::SetProgress(int32 Value)
{
	if ( bCompleted || Progress == Value )
	{
		return;
	}

	Progress = Value;
	NotifyChanged();
}

bool UYSZoneObjectiveComponent::IsZoneStatePending() const
{
	const AYSGameModeBase* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AYSGameModeBase>() : nullptr;
	return IsValid(GameMode) && GameMode->IsZoneStatePending(GetOwner());
}

bool UYSZoneObjectiveComponent::IsPlayerInZone() const
{
	const AYSGameModeBase* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AYSGameModeBase>() : nullptr;
	return IsValid(GameMode) && GameMode->IsPlayerInZone(GetOwner());
}

FVector UYSZoneObjectiveComponent::ClampToZone(const FVector& Ground, float Radius) const
{
	const AYSGameModeBase* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<AYSGameModeBase>() : nullptr;
	return IsValid(GameMode) ? GameMode->ClampToZone(GetOwner(), Ground, Radius) : Ground;
}

FName UYSZoneObjectiveComponent::GetObjectiveName() const
{
	return GetOwner() ? GetOwner()->GetFName() : NAME_None;
}

void UYSZoneObjectiveComponent::Restore(const FYSZoneObjectiveState& Saved, bool bInZoneCleared)
{
	bCompleted = bCompleted || Saved.bCompleted;
	Progress = Saved.Progress;
	bZoneCleared = bInZoneCleared;
	OnRestored.Broadcast();
}

void UYSZoneObjectiveComponent::NotifyChanged() const
{
	const UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(this);

	if ( CombatEvents == nullptr )
	{
		return;
	}

	CombatEvents->OnZoneObjectiveChanged.Broadcast(*this);
}
