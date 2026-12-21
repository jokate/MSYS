// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystem/YSMetaSubsystem.h"

#include "YSDeveloperSettings.h"
#include "Data/YSDataStruct.h"
#include "Engine/DataTable.h"
#include "Kismet/GameplayStatics.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Subsystem/YSMetaSaveData.h"
#include "Subsystem/YSRunSubsystem.h"

void UYSMetaSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Unlocked.Append(GetDefault<UYSDeveloperSettings>()->StartingUnlocks);
	Load();

	if ( UYSCombatEventSubsystem* CombatEvents = Collection.InitializeDependency<UYSCombatEventSubsystem>() )
	{
		RunEndedHandle = CombatEvents->OnRunEnded.AddUObject(this, &ThisClass::HandleRunEnded);
	}
}

void UYSMetaSubsystem::Deinitialize()
{
	if ( UYSCombatEventSubsystem* CombatEvents = GetGameInstance()->GetSubsystem<UYSCombatEventSubsystem>() )
	{
		CombatEvents->OnRunEnded.Remove(RunEndedHandle);
	}

	Super::Deinitialize();
}

bool UYSMetaSubsystem::TryPurchaseUnlock(FName UnlockId)
{
	if ( IsUnlocked(UnlockId) )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Meta] %s 은 이미 열려 사지 않았다."), *UnlockId.ToString());
		return false;
	}

	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetUnlockTable();

	if ( IsValid(Table) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Meta] 해금 표가 없거나 행 구조가 FYSUnlockDefinition 이 아니라 %s 을 사지 않았다."), *UnlockId.ToString());
		return false;
	}

	const FYSUnlockDefinition* Definition = Table->FindRow<FYSUnlockDefinition>(UnlockId, TEXT("Unlock"), false);

	if ( Definition == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Meta] 해금 표에 %s 행이 없어 사지 않았다."), *UnlockId.ToString());
		return false;
	}

	if ( Currency < Definition->Price )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Meta] 재화 %d 로는 %s (가격 %d) 을 사지 못한다."), Currency, *UnlockId.ToString(), Definition->Price);
		return false;
	}

	Currency -= Definition->Price;
	Unlock(UnlockId);
	return true;
}

bool UYSMetaSubsystem::RequestSettlement()
{
	if ( PendingReceipt.IsEmpty() )
	{
		UE_LOG(LogTemp, Log, TEXT("[Meta] 정산할 영수증이 없다."));
		return false;
	}

	const int32 Gain = PendingReceipt.ToCurrency();
	Currency += Gain;
	UE_LOG(LogTemp, Log, TEXT("[Meta] 정산 — 재화 +%d, 잔고 %d"), Gain, Currency);
	PendingReceipt = FYSRunReceipt();
	Save();
	return true;
}

void UYSMetaSubsystem::HandleRunEnded(EYSRunResult Result, const FYSRunReceipt& Receipt)
{
	if ( Result != EYSRunResult::Returned && Result != EYSRunResult::Cleared )
	{
		UE_LOG(LogTemp, Log, TEXT("[Meta] 런이 %s 로 끝나 영수증을 버렸다."), *UEnum::GetDisplayValueAsText(Result).ToString());
		return;
	}

	// 새 레시피는 귀환하면 바로 연다 (10_UNLOCK §0.1). 정산을 기다리지 않는다.
	// 이미 연 레시피는 제작 서브시스템이 영수증 재화로 바꿔 두어 여기 오지 않는다.
	for ( const FName& Recipe : Receipt.Recipes )
	{
		Unlock(Recipe);
	}

	PendingReceipt.Append(Receipt);
	UE_LOG(LogTemp, Log, TEXT("[Meta] 영수증 보관 — 미정산 재화 %d"), PendingReceipt.Currency);
	Save();
}

void UYSMetaSubsystem::Unlock(FName UnlockId)
{
	bool bAlreadyUnlocked = false;
	Unlocked.Add(UnlockId, &bAlreadyUnlocked);

	if ( bAlreadyUnlocked )
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Meta] 해금 %s · 재화 잔고 %d"), *UnlockId.ToString(), Currency);
	Save();

	if ( UYSCombatEventSubsystem* CombatEvents = GetGameInstance()->GetSubsystem<UYSCombatEventSubsystem>() )
	{
		CombatEvents->OnUnlocked.Broadcast(UnlockId);
	}
}

void UYSMetaSubsystem::Load()
{
	const FString& SlotName = GetDefault<UYSDeveloperSettings>()->MetaSaveSlotName;

	if ( UGameplayStatics::DoesSaveGameExist(SlotName, 0) == false )
	{
		return;
	}

	const UYSMetaSaveData* SaveData = Cast<UYSMetaSaveData>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));

	if ( IsValid(SaveData) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Meta] 세이브 %s 를 읽지 못해 처음 상태로 시작한다."), *SlotName);
		return;
	}

	UE_CLOG(SaveData->Version != UYSMetaSaveData::CurrentVersion, LogTemp, Warning,
		TEXT("[Meta] 세이브 버전 %d 이 지금 버전 %d 과 다르다. 없는 칸은 기본값으로 읽는다."), SaveData->Version, UYSMetaSaveData::CurrentVersion);

	Unlocked.Append(SaveData->Unlocked);
	Currency = SaveData->Currency;
	PendingReceipt = SaveData->PendingReceipt;
	UE_LOG(LogTemp, Log, TEXT("[Meta] 세이브 읽음 — 해금 %d개, 재화 %d, 미정산 재화 %d"), Unlocked.Num(), Currency, PendingReceipt.Currency);
}

void UYSMetaSubsystem::Save() const
{
	const FString& SlotName = GetDefault<UYSDeveloperSettings>()->MetaSaveSlotName;
	UYSMetaSaveData* SaveData = Cast<UYSMetaSaveData>(UGameplayStatics::CreateSaveGameObject(UYSMetaSaveData::StaticClass()));

	if ( IsValid(SaveData) == false )
	{
		return;
	}

	SaveData->Version = UYSMetaSaveData::CurrentVersion;
	SaveData->Unlocked = Unlocked.Array();
	SaveData->Currency = Currency;
	SaveData->PendingReceipt = PendingReceipt;

	if ( UGameplayStatics::SaveGameToSlot(SaveData, SlotName, 0) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Meta] 세이브 %s 에 쓰지 못했다."), *SlotName);
	}
}
