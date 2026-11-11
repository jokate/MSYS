// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystem/YSMetaSubsystem.h"

#include "YSDeveloperSettings.h"
#include "Data/YSDataStruct.h"
#include "Engine/DataTable.h"
#include "Subsystem/YSCombatEventSubsystem.h"

void UYSMetaSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Unlocked.Append(GetDefault<UYSDeveloperSettings>()->StartingUnlocks);

	if ( UYSCombatEventSubsystem* CombatEvents = Collection.InitializeDependency<UYSCombatEventSubsystem>() )
	{
		StageClearedHandle = CombatEvents->OnStageCleared.AddUObject(this, &ThisClass::HandleStageCleared);
		MidBossDefeatedHandle = CombatEvents->OnMidBossDefeated.AddUObject(this, &ThisClass::HandleMidBossDefeated);
	}
}

void UYSMetaSubsystem::Deinitialize()
{
	if ( UYSCombatEventSubsystem* CombatEvents = GetGameInstance()->GetSubsystem<UYSCombatEventSubsystem>() )
	{
		CombatEvents->OnStageCleared.Remove(StageClearedHandle);
		CombatEvents->OnMidBossDefeated.Remove(MidBossDefeatedHandle);
	}

	Super::Deinitialize();
}

int32 UYSMetaSubsystem::GetSortieRosterLimit() const
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	return IsUnlocked(Settings->CrewUnlockId) ? Settings->MaxSortieRosterSize : Settings->PreCrewSortieRosterSize;
}

void UYSMetaSubsystem::HandleStageCleared(FName StageRow)
{
	UnlockMatching(EYSUnlockCondition::StageCleared, StageRow);
}

void UYSMetaSubsystem::HandleMidBossDefeated(FName StageRow)
{
	UnlockMatching(EYSUnlockCondition::MidBossDefeated, StageRow);
}

void UYSMetaSubsystem::UnlockMatching(EYSUnlockCondition Condition, FName StageRow)
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetUnlockTable();

	if ( Table == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Meta] 해금 표가 없거나 행 구조가 FYSUnlockDefinition 이 아니라 스테이지 %s 의 해금을 보지 못했다."), *StageRow.ToString());
		return;
	}

	Table->ForeachRow<FYSUnlockDefinition>(TEXT("Unlock"), [this, Condition, StageRow](const FName& RowName, const FYSUnlockDefinition& Definition)
	{
		if ( Definition.Condition == Condition && Definition.StageRow == StageRow )
		{
			Unlock(RowName);
		}
	});
}

void UYSMetaSubsystem::Unlock(FName UnlockId)
{
	bool bAlreadyUnlocked = false;
	Unlocked.Add(UnlockId, &bAlreadyUnlocked);

	if ( bAlreadyUnlocked )
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Meta] 해금 %s"), *UnlockId.ToString());
	Save();

	if ( UYSCombatEventSubsystem* CombatEvents = GetGameInstance()->GetSubsystem<UYSCombatEventSubsystem>() )
	{
		CombatEvents->OnUnlocked.Broadcast(UnlockId);
	}
}
