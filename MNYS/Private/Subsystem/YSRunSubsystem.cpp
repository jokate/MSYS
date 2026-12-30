// Fill out your copyright notice in the Description page of Project Settings.


#include "Subsystem/YSRunSubsystem.h"

#include "YSDeveloperSettings.h"
#include "Algo/Count.h"
#include "Algo/RandomShuffle.h"
#include "Algo/Transform.h"
#include "Data/YSDataStruct.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Growth/YSGrowthSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Stage/YSShopOutpost.h"
#include "Stage/YSZoneSlot.h"
#include "Parts/YSCraftSubsystem.h"
#include "Parts/YSLootTypes.h"
#include "Parts/YSInventorySubsystem.h"
#include "Parts/YSShopTypes.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Subsystem/YSRunSaveData.h"
#include "Subsystem/YSSquadSubsystem.h"
#include "TimerManager.h"

namespace
{
	/** 구역 묶음에도 놓은 구역에도 쓴다. */
	template <typename ZoneType>
	bool HasBoss(const TArray<ZoneType>& Zones)
	{
		return Zones.ContainsByPredicate([](const ZoneType& Zone) { return Zone.Role == EYSZoneRole::Boss; });
	}
}

void UYSRunSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if ( UYSCombatEventSubsystem* CombatEvents = Collection.InitializeDependency<UYSCombatEventSubsystem>() )
	{
		ZoneClearedHandle = CombatEvents->OnZoneCleared.AddUObject(this, &ThisClass::HandleZoneCleared);
		StageClearedHandle = CombatEvents->OnStageCleared.AddUObject(this, &ThisClass::HandleStageCleared);
		SquadWipedHandle = CombatEvents->OnSquadWiped.AddUObject(this, &ThisClass::HandleSquadWiped);
	}

	if ( UYSInventorySubsystem* Inventory = Collection.InitializeDependency<UYSInventorySubsystem>() )
	{
		InventoryEditedHandle = Inventory->OnInventoryEdited.AddUObject(this, &ThisClass::HandleInventoryEdited);
	}

	if ( UYSGrowthSubsystem* Growth = Collection.InitializeDependency<UYSGrowthSubsystem>() )
	{
		GrowthEditedHandle = Growth->OnGrowthEdited.AddUObject(this, &ThisClass::HandleGrowthEdited);
	}
}

void UYSRunSubsystem::Deinitialize()
{
	if ( UYSCombatEventSubsystem* CombatEvents = GetGameInstance()->GetSubsystem<UYSCombatEventSubsystem>() )
	{
		CombatEvents->OnZoneCleared.Remove(ZoneClearedHandle);
		CombatEvents->OnStageCleared.Remove(StageClearedHandle);
		CombatEvents->OnSquadWiped.Remove(SquadWipedHandle);
	}

	if ( UYSInventorySubsystem* Inventory = GetGameInstance()->GetSubsystem<UYSInventorySubsystem>() )
	{
		Inventory->OnInventoryEdited.Remove(InventoryEditedHandle);
	}

	if ( UYSGrowthSubsystem* Growth = GetGameInstance()->GetSubsystem<UYSGrowthSubsystem>() )
	{
		Growth->OnGrowthEdited.Remove(GrowthEditedHandle);
	}

	GetGameInstance()->GetTimerManager().ClearTimer(ReturnToHQTimer);
	GetGameInstance()->GetTimerManager().ClearAllTimersForObject(this);

	Super::Deinitialize();
}

void UYSRunSubsystem::HandleInventoryEdited()
{
	RequestSave();
}

void UYSRunSubsystem::HandleGrowthEdited()
{
	RequestSave();
}

void UYSRunSubsystem::RequestSave()
{
	if ( bSaveRequested )
	{
		return;
	}

	bSaveRequested = true;
	GetGameInstance()->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FlushRequestedSave);
}

void UYSRunSubsystem::FlushRequestedSave()
{
	bSaveRequested = false;

	// 같은 프레임에 런이 끝났으면 저장 파일은 이미 지워졌다. 다시 만들지 않는다.
	if ( IsRunActive() == false )
	{
		return;
	}

	// 끼운 파츠가 최대 체력을 바꿨을 수 있다. 제단(GrantEffects)과 같이 비율을 다시 적고 저장한다.
	CaptureMembers();
	SaveRun();
}

bool UYSRunSubsystem::StartRun(const TArray<FName>& InRoster)
{
	if ( IsRunActive() )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 이미 런 중이라 다시 출격하지 않았다."));
		return false;
	}

	if ( InRoster.IsEmpty() )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 편성이 비어 있어 출격하지 않았다."));
		return false;
	}

	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const UDataTable* Table = Settings->GetStageTable();

	if ( Table == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 스테이지 정의 표가 없거나 행 구조가 FYSStageDefinition 이 아니라 런을 시작하지 못했다."));
		return false;
	}

	// 스테이지는 원작 순서대로 고정이라 표의 행 순서를 그대로 쓴다.
	const TArray<FName> Rows = Table->GetRowNames();

	StagePlans.Reset();
	ZoneStates.Reset();
	Receipt = FYSRunReceipt();

	for ( const FName& Row : Rows )
	{
		if ( StagePlans.Num() >= Settings->RunStageCount )
		{
			break;
		}

		const FYSStageDefinition* Definition = Table->FindRow<FYSStageDefinition>(Row, TEXT("StageDefinition"), false);

		if ( Definition == nullptr || Definition->StageMap.IsNull() )
		{
			continue;
		}

		FYSStagePlan& Plan = StagePlans.AddDefaulted_GetRef();
		Plan.StageRow = Row;
		Plan.StageMap = Definition->StageMap;
		Plan.ReturnCurrency = Definition->ReturnCurrency;

		UE_CLOG(HasBoss(Definition->ZoneGroups) == false, LogTemp, Warning, TEXT("[Run] 스테이지 %s 에 보스방 묶음이 없어 이 스테이지는 클리어되지 않는다."), *Row.ToString());
	}

	if ( StagePlans.IsEmpty() )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 스테이지 맵이 있는 행이 없어 런을 시작하지 못했다."));
		CurrentStageIndex = INDEX_NONE;
		return false;
	}

	Members.Reset();

	for ( const FName& Row : InRoster )
	{
		Members.AddDefaulted_GetRef().CharacterRow = Row;
	}

	// 파츠를 끼우고 출발하지 않는다 (07_RUN_GROWTH §0.5).
	GetGameInstance()->GetSubsystem<UYSInventorySubsystem>()->ResetForRun(InRoster);
	GetGameInstance()->GetSubsystem<UYSGrowthSubsystem>()->ResetForRun(Members.Num());

	CurrentStageIndex = 0;
	RunPhase = EYSRunPhase::InProgress;
	SaveRun();
	UE_LOG(LogTemp, Log, TEXT("[Run] 런 시작 — 편성 %s · 스테이지 %d개 · 첫 스테이지 %s"),
		*FString::JoinBy(InRoster, TEXT(", "), [](const FName& Row) { return Row.ToString(); }), StagePlans.Num(), *StagePlans[0].StageRow.ToString());
	OpenCurrentStage();
	return true;
}

bool UYSRunSubsystem::AdvanceStage()
{
	if ( RunPhase != EYSRunPhase::InProgress || StagePlans.IsValidIndex(CurrentStageIndex + 1) == false )
	{
		return false;
	}

	CaptureMembers();
	ReviveFirstDowned();

	++CurrentStageIndex;
	ZoneStates.Reset();
	SaveRun();
	UE_LOG(LogTemp, Log, TEXT("[Run] 다음 스테이지 %d/%d — %s"), CurrentStageIndex + 1, StagePlans.Num(), *StagePlans[CurrentStageIndex].StageRow.ToString());
	OpenCurrentStage();
	return true;
}

void UYSRunSubsystem::EndRun(EYSRunResult Result)
{
	if ( IsRunActive() == false )
	{
		return;
	}

	RunPhase = EYSRunPhase::Ended;
	DeleteSavedRun();
	UE_LOG(LogTemp, Log, TEXT("[Run] 런 끝 — %s · 스테이지 %d/%d"), *UEnum::GetDisplayValueAsText(Result).ToString(), CurrentStageIndex + 1, StagePlans.Num());

	// 결과와 상관없이 환산한다. 전멸이면 메타가 영수증째 버린다 (07_RUN_GROWTH §0.5).
	GetGameInstance()->GetSubsystem<UYSCraftSubsystem>()->FillReturnReceipt(Receipt);

	if ( UYSCombatEventSubsystem* CombatEvents = GetGameInstance()->GetSubsystem<UYSCombatEventSubsystem>() )
	{
		CombatEvents->OnRunEnded.Broadcast(Result, Receipt);
	}

	// 결산 영수증이 생기면 이 대기 대신 영수증의 본부 귀환 버튼이 ReturnToHQ 를 부른다.
	const float Delay = GetDefault<UYSDeveloperSettings>()->RunEndReturnDelay;

	if ( Delay > 0.f )
	{
		GetGameInstance()->GetTimerManager().SetTimer(ReturnToHQTimer, this, &ThisClass::ReturnToHQ, Delay, false);
	}
	else
	{
		ReturnToHQ();
	}
}

void UYSRunSubsystem::ReturnToHQ()
{
	if ( IsRunActive() )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 런 중이라 본부로 가지 않았다."));
		return;
	}

	GetGameInstance()->GetTimerManager().ClearTimer(ReturnToHQTimer);
	ResetRunData();

	const TSoftObjectPtr<UWorld>& HQMap = GetDefault<UYSDeveloperSettings>()->HQMap;

	if ( HQMap.IsNull() )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 본부 맵 설정이 비어 있어 본부로 가지 못했다."));
		return;
	}

	UGameplayStatics::OpenLevelBySoftObjectPtr(this, HQMap);
}

void UYSRunSubsystem::HandleZoneCleared(int32 SlotIndex)
{
	if ( RunPhase != EYSRunPhase::InProgress || StagePlans.IsValidIndex(CurrentStageIndex) == false )
	{
		return;
	}

	const FYSStagePlan& Plan = StagePlans[CurrentStageIndex];
	UYSCombatEventSubsystem* CombatEvents = GetGameInstance()->GetSubsystem<UYSCombatEventSubsystem>();

	if ( CombatEvents == nullptr )
	{
		return;
	}

	if ( Plan.Zones.IsValidIndex(SlotIndex) == false )
	{
		return;
	}

	const EYSZoneRole Role = Plan.Zones[SlotIndex].Role;

	if ( Role == EYSZoneRole::MidBoss )
	{
		CombatEvents->OnMidBossDefeated.Broadcast(Plan.StageRow);
	}

	if ( Role == EYSZoneRole::Boss )
	{
		CombatEvents->OnStageCleared.Broadcast(Plan.StageRow);
	}
}

bool UYSRunSubsystem::ContinueRun()
{
	if ( RunPhase != EYSRunPhase::AwaitingChoice )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 보스를 깬 뒤가 아니라 다음 스테이지로 가지 않았다."));
		return false;
	}

	RunPhase = EYSRunPhase::InProgress;
	return AdvanceStage();
}

bool UYSRunSubsystem::ReturnFromRun()
{
	if ( RunPhase != EYSRunPhase::AwaitingChoice )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 보스를 깬 뒤가 아니라 귀환하지 않았다."));
		return false;
	}

	EndRun(EYSRunResult::Returned);
	return true;
}

void UYSRunSubsystem::HandleStageCleared(FName StageRow)
{
	if ( RunPhase != EYSRunPhase::InProgress || StagePlans.IsValidIndex(CurrentStageIndex) == false )
	{
		return;
	}

	Receipt.Currency += StagePlans[CurrentStageIndex].ReturnCurrency;

	// 마지막 스테이지는 계속할 곳이 없어 선택 없이 런 클리어로 확정한다.
	if ( StagePlans.IsValidIndex(CurrentStageIndex + 1) == false )
	{
		EndRun(EYSRunResult::Cleared);
		return;
	}

	RunPhase = EYSRunPhase::AwaitingChoice;
	CaptureMembers();
	SaveRun();
	UE_LOG(LogTemp, Log, TEXT("[Run] 스테이지 %s 클리어 — 귀환 · 계속 선택 대기. 영수증 재화 %d"), *StageRow.ToString(), Receipt.Currency);
}

void UYSRunSubsystem::HandleSquadWiped()
{
	EndRun(EYSRunResult::Wiped);
}

void UYSRunSubsystem::ResetRunData()
{
	Members.Reset();
	StagePlans.Reset();
	ZoneStates.Reset();
	CurrentStageIndex = INDEX_NONE;
	RiftAlert = 0;
	RunEffects.Reset();
	GetGameInstance()->GetSubsystem<UYSInventorySubsystem>()->ResetForRun({});
	GetGameInstance()->GetSubsystem<UYSGrowthSubsystem>()->ResetForRun(0);
	Receipt = FYSRunReceipt();
}

void UYSRunSubsystem::CaptureMembers()
{
	const UYSSquadSubsystem* Squad = GetGameInstance()->GetSubsystem<UYSSquadSubsystem>();

	if ( IsValid(Squad) == false )
	{
		return;
	}

	for ( int32 Index = 0; Index < Members.Num(); ++Index )
	{
		Squad->GetMemberHpRatio(Index, Members[Index].HpRatio);
	}
}

void UYSRunSubsystem::ReviveFirstDowned()
{
	FYSRunMember* Downed = Members.FindByPredicate([](const FYSRunMember& Member) { return Member.HpRatio <= 0.f; });

	if ( Downed == nullptr )
	{
		return;
	}

	Downed->HpRatio = GetDefault<UYSDeveloperSettings>()->AdvanceReviveHpRatio;
	UE_LOG(LogTemp, Log, TEXT("[Run] 부활 — 편성 %d번 %s, 체력 %.0f%%"), UE_PTRDIFF_TO_INT32(Downed - Members.GetData()), *Downed->CharacterRow.ToString(), Downed->HpRatio * 100.f);
}

bool UYSRunSubsystem::CanRevive(int32 MemberIndex) const
{
	return IsRunActive() == false || ( Members.IsValidIndex(MemberIndex) && Members[MemberIndex].bReviveUsed == false );
}

void UYSRunSubsystem::MarkRevived(int32 MemberIndex)
{
	if ( IsRunActive() == false || Members.IsValidIndex(MemberIndex) == false )
	{
		return;
	}

	Members[MemberIndex].bReviveUsed = true;

	// 껐다 켜서 부활을 되찾지 못하게 고비를 기다리지 않고 저장한다.
	RequestSave();
}

bool UYSRunSubsystem::HasSavedRun() const
{
	return UGameplayStatics::DoesSaveGameExist(GetDefault<UYSDeveloperSettings>()->RunSaveSlotName, 0);
}

bool UYSRunSubsystem::ResumeSavedRun()
{
	if ( IsRunActive() || HasSavedRun() == false )
	{
		return false;
	}

	const FString& SlotName = GetDefault<UYSDeveloperSettings>()->RunSaveSlotName;
	const UYSRunSaveData* SaveData = Cast<UYSRunSaveData>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));

	if ( IsValid(SaveData) == false || SaveData->Version != UYSRunSaveData::CurrentVersion )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 런 저장 %s 을 읽지 못했거나 칸 모양이 달라 버렸다."), *SlotName);
		DeleteSavedRun();
		return false;
	}

	const bool bActivePhase = SaveData->RunPhase == EYSRunPhase::InProgress || SaveData->RunPhase == EYSRunPhase::AwaitingChoice;

	if ( bActivePhase == false || SaveData->StagePlans.IsValidIndex(SaveData->CurrentStageIndex) == false || SaveData->StagePlans[SaveData->CurrentStageIndex].StageMap.IsNull() )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 런 저장 %s 에 이어 할 스테이지가 없어 버렸다."), *SlotName);
		DeleteSavedRun();
		return false;
	}

	RunPhase = SaveData->RunPhase;
	Members = SaveData->Members;
	StagePlans = SaveData->StagePlans;
	CurrentStageIndex = SaveData->CurrentStageIndex;
	ZoneStates = SaveData->ZoneStates;
	Receipt = SaveData->Receipt;
	RiftAlert = SaveData->RiftAlert;
	RunEffects = SaveData->RunEffects;

	TArray<FName> Characters;
	Algo::Transform(Members, Characters, &FYSRunMember::CharacterRow);
	GetGameInstance()->GetSubsystem<UYSInventorySubsystem>()->RestoreState(SaveData->Inventory, Characters);
	GetGameInstance()->GetSubsystem<UYSGrowthSubsystem>()->RestoreState(SaveData->Growth, Members.Num());

	UE_LOG(LogTemp, Log, TEXT("[Run] 런 이어 하기 — 스테이지 %d/%d %s · 위협도 %d · 정화한 구역 %d곳"), CurrentStageIndex + 1, StagePlans.Num(),
		*StagePlans[CurrentStageIndex].StageRow.ToString(), RiftAlert, Algo::CountIf(ZoneStates, [](const TPair<int32, FYSZoneState>& Pair) { return Pair.Value.bCleared; }));
	OpenCurrentStage();
	return true;
}

void UYSRunSubsystem::SaveRun() const
{
	if ( IsRunActive() == false )
	{
		return;
	}

	const FString& SlotName = GetDefault<UYSDeveloperSettings>()->RunSaveSlotName;
	UYSRunSaveData* SaveData = Cast<UYSRunSaveData>(UGameplayStatics::CreateSaveGameObject(UYSRunSaveData::StaticClass()));

	if ( IsValid(SaveData) == false )
	{
		return;
	}

	SaveData->Version = UYSRunSaveData::CurrentVersion;
	SaveData->RunPhase = RunPhase;
	SaveData->Members = Members;
	SaveData->StagePlans = StagePlans;
	SaveData->CurrentStageIndex = CurrentStageIndex;
	SaveData->ZoneStates = ZoneStates;
	SaveData->Receipt = Receipt;
	SaveData->RiftAlert = RiftAlert;
	SaveData->RunEffects = RunEffects;

	// 인벤토리 · 증강은 각 서브시스템이 갖고, 파일은 런 저장 하나다. 둘로 나누면 한쪽만 써진 채 꺼질 수 있다.
	SaveData->Inventory = GetGameInstance()->GetSubsystem<UYSInventorySubsystem>()->CaptureState();
	SaveData->Growth = GetGameInstance()->GetSubsystem<UYSGrowthSubsystem>()->CaptureState();

	if ( UGameplayStatics::SaveGameToSlot(SaveData, SlotName, 0) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 런 저장 %s 에 쓰지 못했다."), *SlotName);
	}
}

void UYSRunSubsystem::DeleteSavedRun() const
{
	const FString& SlotName = GetDefault<UYSDeveloperSettings>()->RunSaveSlotName;

	if ( UGameplayStatics::DoesSaveGameExist(SlotName, 0) == false )
	{
		return;
	}

	UGameplayStatics::DeleteGameInSlot(SlotName, 0);
}

bool UYSRunSubsystem::IsCurrentStage(const UWorld* World) const
{
	if ( IsRunActive() == false || World == nullptr || StagePlans.IsValidIndex(CurrentStageIndex) == false )
	{
		return false;
	}

	// PIE 월드는 경로에 UEDPIE_n_ 접두가 붙어 표의 맵 경로와 달라진다.
	return FSoftObjectPath(UWorld::RemovePIEPrefix(World->GetPathName())) == StagePlans[CurrentStageIndex].StageMap.ToSoftObjectPath();
}

TSoftObjectPtr<UWorld> UYSRunSubsystem::GetZoneLevel(const UWorld* World, int32 SlotIndex) const
{
	if ( IsCurrentStage(World) == false )
	{
		return TSoftObjectPtr<UWorld>();
	}

	const FYSStagePlan& Plan = StagePlans[CurrentStageIndex];
	return Plan.Zones.IsValidIndex(SlotIndex) ? Plan.Zones[SlotIndex].ZoneLevel : TSoftObjectPtr<UWorld>();
}

TConstArrayView<FYSZonePlacement> UYSRunSubsystem::GetZones(const UWorld* World) const
{
	if ( IsCurrentStage(World) == false )
	{
		return TConstArrayView<FYSZonePlacement>();
	}

	return StagePlans[CurrentStageIndex].Zones;
}

bool UYSRunSubsystem::RollZones(const UWorld* World, const FVector& Start)
{
	if ( IsCurrentStage(World) == false || StagePlans[CurrentStageIndex].Zones.IsEmpty() == false )
	{
		return true;
	}

	FYSStagePlan& Plan = StagePlans[CurrentStageIndex];
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const UDataTable* Table = Settings->GetStageTable();

	if ( Table == nullptr )
	{
		return false;
	}

	const FYSStageDefinition* Definition = Table->FindRow<FYSStageDefinition>(Plan.StageRow, TEXT("Zones"), false);

	if ( Definition == nullptr )
	{
		return false;
	}

	FRandomStream Stream(FMath::Rand());
	Plan.Zones = RollZonePlacements(*Definition, Start, Settings->ZonePlacementTries, Stream, [World](FVector& Location)
	{
		return AYSZoneSlot::FitToGround(*World, Location);
	});

	UE_LOG(LogTemp, Log, TEXT("[Run] 스테이지 %s 구역 %d개 — %s"), *Plan.StageRow.ToString(), Plan.Zones.Num(),
		*FString::JoinBy(Plan.Zones, TEXT(", "), [](const FYSZonePlacement& Zone) { return FString::Printf(TEXT("%s(%.0f %.0f %.0f)"), *Zone.ZoneLevel.GetAssetName(), Zone.Location.X, Zone.Location.Y, Zone.Location.Z); }));

	if ( HasBoss(Definition->ZoneGroups) && HasBoss(Plan.Zones) == false )
	{
		return false;
	}

	SaveRun();
	return true;
}

TArray<FYSZonePlacement> UYSRunSubsystem::RollZonePlacements(const FYSStageDefinition& Definition, const FVector& Start, int32 Tries, FRandomStream& Stream, TFunctionRef<bool(FVector&)> FitToGround)
{
	TArray<FYSZoneGroup> Groups = Definition.ZoneGroups;
	Groups.StableSort([](const FYSZoneGroup& A, const FYSZoneGroup& B) { return A.Role > B.Role; });

	const float MinDistanceSquared = FMath::Square(Definition.ZoneMinDistance);
	TArray<FYSZonePlacement> Placed;

	for ( FYSZoneGroup& Group : Groups )
	{
		Group.ZoneLevels.RemoveAll([](const TSoftObjectPtr<UWorld>& Level) { return Level.IsNull(); });

		if ( Group.ZoneLevels.IsEmpty() )
		{
			continue;
		}

		const int32 Count = Stream.RandRange(Group.MinCount, FMath::Max(Group.MinCount, Group.MaxCount));
		TArray<TSoftObjectPtr<UWorld>> Bag;

		for ( int32 Index = 0; Index < Count; ++Index )
		{
			if ( Bag.IsEmpty() )
			{
				Bag = Group.ZoneLevels;
				Algo::RandomShuffle(Bag, Stream);
			}

			FYSZonePlacement Zone;
			Zone.ZoneLevel = Bag.Pop();
			Zone.Role = Group.Role;
			Zone.LootRow = Group.LootRow;
			bool bPlaced = false;

			for ( int32 Try = 0; Try < Tries && bPlaced == false; ++Try )
			{
				Zone.Location.X = Stream.FRandRange(Definition.ZoneAreaMin.X, Definition.ZoneAreaMax.X);
				Zone.Location.Y = Stream.FRandRange(Definition.ZoneAreaMin.Y, Definition.ZoneAreaMax.Y);
				Zone.Location.Z = Start.Z;

				const bool bTooClose = Placed.ContainsByPredicate([&Zone, MinDistanceSquared](const FYSZonePlacement& Other)
				{
					return FVector::DistSquared2D(Zone.Location, Other.Location) < MinDistanceSquared;
				});

				if ( bTooClose || FVector::Dist2D(Zone.Location, Start) < Group.MinStartDistance )
				{
					continue;
				}

				bPlaced = FitToGround(Zone.Location);
			}

			if ( bPlaced == false )
			{
				UE_LOG(LogTemp, Warning, TEXT("[Run] 구역 %s 을 놓을 곳을 못 찾아 뺐다."), *Zone.ZoneLevel.GetAssetName());
				continue;
			}

			Placed.Add(Zone);
		}
	}

	return Placed;
}

bool FYSZoneState::RecordDefeated(FName ActorName)
{
	bool bAlreadyDefeated = false;
	DefeatedActors.Add(ActorName, &bAlreadyDefeated);

	return bAlreadyDefeated ? false : FinishGoal();
}

bool FYSZoneState::RecordObjective(FName ObjectiveName, const FYSZoneObjectiveState& NewState, bool bRequired)
{
	FYSZoneObjectiveState& Saved = Objectives.FindOrAdd(ObjectiveName);
	const bool bJustCompleted = NewState.bCompleted && Saved.bCompleted == false;
	Saved = NewState;

	return bJustCompleted && bRequired ? FinishGoal() : false;
}

bool FYSZoneState::FinishGoal()
{
	if ( bCleared )
	{
		return false;
	}

	RemainingGoals = FMath::Max(RemainingGoals - 1, 0);
	return RemainingGoals == 0;
}

void UYSRunSubsystem::SetRemainingGoals(int32 SlotIndex, int32 Count)
{
	ZoneStates.FindOrAdd(SlotIndex).RemainingGoals = Count;
}

bool UYSRunSubsystem::RecordDefeated(int32 SlotIndex, FName ActorName, const FVector& LootLocation)
{
	if ( ZoneStates.FindOrAdd(SlotIndex).RecordDefeated(ActorName) == false )
	{
		return false;
	}

	MarkZoneCleared(SlotIndex, LootLocation);
	return true;
}

bool UYSRunSubsystem::RecordObjective(int32 SlotIndex, FName ObjectiveName, const FYSZoneObjectiveState& NewState, bool bRequired, const FVector& LootLocation)
{
	if ( ZoneStates.FindOrAdd(SlotIndex).RecordObjective(ObjectiveName, NewState, bRequired) == false )
	{
		return false;
	}

	MarkZoneCleared(SlotIndex, LootLocation);
	return true;
}

void UYSRunSubsystem::MarkZoneCleared(int32 SlotIndex, const FVector& LootLocation)
{
	FYSZoneState& State = ZoneStates.FindOrAdd(SlotIndex);

	if ( State.bCleared )
	{
		return;
	}

	State.bCleared = true;

	const FYSStagePlan* Plan = StagePlans.IsValidIndex(CurrentStageIndex) ? &StagePlans[CurrentStageIndex] : nullptr;
	const FName LootRow = Plan && Plan->Zones.IsValidIndex(SlotIndex) ? Plan->Zones[SlotIndex].LootRow : NAME_None;

	// 정화 알림은 저장한 뒤에 나간다. 그때 굴리면 저장에 전리품이 빠진다.
	if ( LootRow.IsNone() == false )
	{
		State.Loot.Items = YSItem::RollLootRow(*GetGameInstance(), LootRow);
		State.Loot.Location = LootLocation;
		UE_LOG(LogTemp, Log, TEXT("[Loot] 자리 %d 정화 — %s, %d줄"), SlotIndex, *LootRow.ToString(), State.Loot.Items.Num());
	}

	CaptureMembers();
	SaveRun();
}

const FYSZoneLoot* UYSRunSubsystem::FindZoneLoot(const UWorld* World, int32 SlotIndex) const
{
	const FYSZoneState* State = ZoneStates.Find(SlotIndex);

	// 떠 있는 구역마다 매 틱 부른다. 맵 경로 비교는 전리품이 있을 때만 한다.
	if ( State == nullptr || State->Loot.Items.IsEmpty() || IsCurrentStage(World) == false )
	{
		return nullptr;
	}

	return &State->Loot;
}

int32 UYSRunSubsystem::CollectZoneLoot(const UWorld* World, int32 SlotIndex)
{
	if ( FindZoneLoot(World, SlotIndex) == nullptr )
	{
		return 0;
	}

	TArray<FYSItemStack>& Items = ZoneStates[SlotIndex].Loot.Items;
	const int32 Collected = YSItem::CollectStacks(*GetGameInstance(), Items);
	UE_LOG(LogTemp, Log, TEXT("[Loot] 자리 %d 상자 — %d개 받음, 남은 줄 %d"), SlotIndex, Collected, Items.Num());

	// 받은 것과 남은 것이 같은 저장에 들어간다.
	RequestSave();
	return Collected;
}

void UYSRunSubsystem::RollOutposts(const UWorld* World, const TArray<const AYSZoneSlot*>& Slots)
{
	if ( IsCurrentStage(World) == false || StagePlans[CurrentStageIndex].bOutpostsRolled )
	{
		return;
	}

	FYSStagePlan& Plan = StagePlans[CurrentStageIndex];
	Plan.bOutpostsRolled = true;

	const UDataTable* StageTable = GetDefault<UYSDeveloperSettings>()->GetStageTable();
	const FYSStageDefinition* Definition = StageTable ? StageTable->FindRow<FYSStageDefinition>(Plan.StageRow, TEXT("Outposts"), false) : nullptr;

	if ( Definition == nullptr || Definition->Outposts.IsEmpty() )
	{
		return;
	}

	TArray<const AYSZoneSlot*> OpenSlots;

	for ( const AYSZoneSlot* ZoneSlot : Slots )
	{
		if ( IsValid(ZoneSlot) == false )
		{
			continue;
		}

		const int32 SlotIndex = ZoneSlot->GetSlotIndex();

		if ( Plan.Zones.IsValidIndex(SlotIndex) == false || Plan.Zones[SlotIndex].Role == EYSZoneRole::Boss )
		{
			continue;
		}

		OpenSlots.Add(ZoneSlot);
	}

	if ( OpenSlots.IsEmpty() )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 스테이지 %s 에 거점을 깔 자리가 없다. 보스방은 뺀다."), *Plan.StageRow.ToString());
		return;
	}

	FRandomStream Stream(FMath::Rand());
	const TArray<const FYSOutpostQuota*> Kinds = RollOutpostKinds(*Definition, Stream);
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const float MinDistanceSquared = FMath::Square(Settings->OutpostMinDistance);
	TArray<FVector> Placed;

	for ( const FYSOutpostQuota* Kind : Kinds )
	{
		bool bPlaced = false;

		for ( int32 Try = 0; Try < Settings->OutpostPlacementTries && bPlaced == false; ++Try )
		{
			const AYSZoneSlot* ZoneSlot = OpenSlots[Stream.RandRange(0, OpenSlots.Num() - 1)];
			const FVector Point = ZoneSlot->GetRandomPoint(Stream);

			const bool bTooClose = Placed.ContainsByPredicate([&Point, MinDistanceSquared](const FVector& Other)
			{
				return FVector::DistSquared2D(Point, Other) < MinDistanceSquared;
			});

			if ( bTooClose )
			{
				continue;
			}

			FYSOutpostPlacement& Placement = Plan.Outposts.AddDefaulted_GetRef();
			Placement.OutpostRow = Kind->OutpostRow;
			Placement.SlotIndex = ZoneSlot->GetSlotIndex();
			Placement.LocalLocation = ZoneSlot->GetActorTransform().InverseTransformPosition(Point);
			Placed.Add(Point);
			bPlaced = true;

			if ( Kind->LootRow.IsNone() == false )
			{
				Placement.Stock = YSItem::RollLootRow(*GetGameInstance(), Kind->LootRow);
			}
		}

		UE_CLOG(bPlaced == false, LogTemp, Warning, TEXT("[Run] 거점 %s 을 최소 거리 안에서 깔 곳을 못 찾아 뺐다."), *Kind->OutpostRow.ToString());
	}

	UE_LOG(LogTemp, Log, TEXT("[Run] 스테이지 %s 거점 %d개 — %s"), *Plan.StageRow.ToString(), Plan.Outposts.Num(),
		*FString::JoinBy(Plan.Outposts, TEXT(", "), [](const FYSOutpostPlacement& Placement) { return FString::Printf(TEXT("%s@%d"), *Placement.OutpostRow.ToString(), Placement.SlotIndex); }));
	SaveRun();
}

TArray<const FYSOutpostQuota*> UYSRunSubsystem::RollOutpostKinds(const FYSStageDefinition& Definition, FRandomStream& Stream)
{
	TArray<int32> Counts;
	int32 Total = 0;
	int32 Capacity = 0;

	for ( const FYSOutpostQuota& Quota : Definition.Outposts )
	{
		Counts.Add(Quota.MinCount);
		Total += Quota.MinCount;
		Capacity += FMath::Max(Quota.MaxCount, Quota.MinCount);
	}

	const int32 TotalMin = FMath::Max(Definition.OutpostTotalMin, Total);
	const int32 TotalMax = FMath::Clamp(Definition.OutpostTotalMax, TotalMin, FMath::Max(Capacity, TotalMin));
	const int32 Target = Stream.RandRange(TotalMin, TotalMax);

	while ( Total < Target )
	{
		float WeightSum = 0.f;

		for ( int32 Index = 0; Index < Counts.Num(); ++Index )
		{
			WeightSum += Counts[Index] < Definition.Outposts[Index].MaxCount ? Definition.Outposts[Index].Weight : 0.f;
		}

		if ( WeightSum <= 0.f )
		{
			break;
		}

		float Pick = Stream.FRandRange(0.f, WeightSum);

		for ( int32 Index = 0; Index < Counts.Num(); ++Index )
		{
			const float Weight = Counts[Index] < Definition.Outposts[Index].MaxCount ? Definition.Outposts[Index].Weight : 0.f;

			if ( Weight <= 0.f || Pick > Weight )
			{
				Pick -= Weight;
				continue;
			}

			++Counts[Index];
			++Total;
			break;
		}
	}

	TArray<const FYSOutpostQuota*> Required;
	TArray<const FYSOutpostQuota*> Extra;

	for ( int32 Index = 0; Index < Counts.Num(); ++Index )
	{
		for ( int32 Count = 0; Count < Counts[Index]; ++Count )
		{
			TArray<const FYSOutpostQuota*>& Bucket = Count < Definition.Outposts[Index].MinCount ? Required : Extra;
			Bucket.Add(&Definition.Outposts[Index]);
		}
	}

	// 자리가 모자라면 뒤에서부터 빠진다. 최소 개수 몫을 앞에 두고, 몫 안에서는 섞어 한 종류만 밀리지 않게 한다.
	auto Shuffle = [&Stream](TArray<const FYSOutpostQuota*>& Kinds)
	{
		for ( int32 Index = Kinds.Num() - 1; Index > 0; --Index )
		{
			Kinds.Swap(Index, Stream.RandRange(0, Index));
		}
	};

	Shuffle(Required);
	Shuffle(Extra);
	Required.Append(Extra);

	return Required;
}

const TArray<FYSOutpostPlacement>* UYSRunSubsystem::GetOutposts(const UWorld* World) const
{
	if ( IsCurrentStage(World) == false )
	{
		return nullptr;
	}

	return &StagePlans[CurrentStageIndex].Outposts;
}

bool UYSRunSubsystem::CompleteOutpost(const UWorld* World, int32 OutpostIndex)
{
	if ( RunPhase != EYSRunPhase::InProgress || IsCurrentStage(World) == false )
	{
		return false;
	}

	TArray<FYSOutpostPlacement>& Outposts = StagePlans[CurrentStageIndex].Outposts;

	if ( Outposts.IsValidIndex(OutpostIndex) == false || Outposts[OutpostIndex].bCompleted )
	{
		return false;
	}

	FYSOutpostPlacement& Placement = Outposts[OutpostIndex];
	Placement.bCompleted = true;

	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetOutpostTable();
	const FYSOutpostDefinition* Definition = Table ? Table->FindRow<FYSOutpostDefinition>(Placement.OutpostRow, TEXT("CompleteOutpost"), false) : nullptr;
	const int32 Increase = Definition ? Definition->ThreatIncrease : 0;

	UE_CLOG(Definition == nullptr, LogTemp, Warning, TEXT("[Run] 거점 종류 표에 %s 행이 없어 위협도를 올리지 않았다."), *Placement.OutpostRow.ToString());
	UE_LOG(LogTemp, Log, TEXT("[Run] 거점 %d (%s) 처리 — 위협도 +%d"), OutpostIndex, *Placement.OutpostRow.ToString(), Increase);

	if ( Increase > 0 )
	{
		SetRiftAlert(RiftAlert + Increase);
	}

	CaptureMembers();
	SaveRun();
	return true;
}

const TArray<FYSItemStack>* UYSRunSubsystem::FindOutpostStock(const UWorld* World, int32 OutpostIndex) const
{
	const TArray<FYSOutpostPlacement>* Outposts = GetOutposts(World);
	return Outposts && Outposts->IsValidIndex(OutpostIndex) ? &(*Outposts)[OutpostIndex].Stock : nullptr;
}

EYSBuyBlock UYSRunSubsystem::GetOutpostBuyBlock(const UWorld* World, int32 OutpostIndex, int32 StockIndex) const
{
	const TArray<FYSItemStack>* Stock = FindOutpostStock(World, OutpostIndex);

	if ( RunPhase != EYSRunPhase::InProgress || Stock == nullptr || Stock->IsValidIndex(StockIndex) == false )
	{
		return EYSBuyBlock::NotForSale;
	}

	return YSItem::GetBuyBlock(*GetGameInstance(), (*Stock)[StockIndex].Item);
}

bool UYSRunSubsystem::BuyOutpostStock(const UWorld* World, int32 OutpostIndex, int32 StockIndex)
{
	if ( GetOutpostBuyBlock(World, OutpostIndex, StockIndex) != EYSBuyBlock::None )
	{
		return false;
	}

	TArray<FYSItemStack>& Stock = StagePlans[CurrentStageIndex].Outposts[OutpostIndex].Stock;
	FYSItemStack& Line = Stock[StockIndex];

	if ( YSItem::BuyOne(*GetGameInstance(), Line.Item) == false )
	{
		return false;
	}

	UE_LOG(LogTemp, Log, TEXT("[Shop] 거점 %d — %s 구매"), OutpostIndex, *Line.Item.RowName.ToString());

	if ( --Line.Amount <= 0 )
	{
		Stock.RemoveAt(StockIndex);
	}

	// 받은 것, 낸 재화, 남은 매물이 같은 저장에 들어간다.
	RequestSave();
	return true;
}

void UYSRunSubsystem::GrantEffects(TSoftClassPtr<UGameplayEffect> RunEffect, TSubclassOf<UGameplayEffect> InstantEffect)
{
	UYSSquadSubsystem* Squad = GetGameInstance()->GetSubsystem<UYSSquadSubsystem>();

	if ( RunPhase != EYSRunPhase::InProgress || IsValid(Squad) == false )
	{
		return;
	}

	if ( RunEffect.IsNull() == false )
	{
		RunEffects.Add(RunEffect);

		// 대원 스탯 컴포넌트가 받아 런 출처를 다시 건다. 쓰러져 숨은 폰도 컴포넌트가 있어 같이 받는다.
		OnRunEffectsChanged.Broadcast();
	}

	Squad->ApplyEffectToMembers(InstantEffect);
	UE_LOG(LogTemp, Log, TEXT("[Run] 효과 받음 — 런 효과 %s (%d개째) · 한 번 %s"), *RunEffect.ToString(), RunEffects.Num(), *GetNameSafe(InstantEffect));

	// 효과가 최대치를 바꿨을 수 있다. 이어 가는 체력 비율을 다시 적어야 이어 하기에서 값이 어긋나지 않는다.
	CaptureMembers();
	SaveRun();
}

void UYSRunSubsystem::SetRiftAlert(int32 Value)
{
	RiftAlert = FMath::Max(Value, 0);
	UE_LOG(LogTemp, Log, TEXT("[Run] 위협도 %d"), RiftAlert);
}

float UYSRunSubsystem::GetRiftAlertHpScale() const
{
	return 1.f + RiftAlert * GetDefault<UYSDeveloperSettings>()->RiftAlertHpCoefficient;
}

float UYSRunSubsystem::GetRiftAlertDamageScale() const
{
	return 1.f + RiftAlert * GetDefault<UYSDeveloperSettings>()->RiftAlertDamageCoefficient;
}

void UYSRunSubsystem::OpenCurrentStage() const
{
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, StagePlans[CurrentStageIndex].StageMap);
}

#if !UE_BUILD_SHIPPING
namespace YSRunTest
{
	UWorld* FindGameWorld(UWorld* World)
	{
		if (IsValid(World) && World->IsGameWorld())
		{
			return World;
		}

		// 에디터 콘솔에서 치면 에디터 월드가 온다. 도는 PIE 월드로 보낸다.
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if ((Context.WorldType == EWorldType::PIE || Context.WorldType == EWorldType::Game) && IsValid(Context.World()))
			{
				return Context.World();
			}
		}

		return nullptr;
	}

	void SetRiftAlert(const TArray<FString>& Args, UWorld* InWorld)
	{
		UWorld* World = FindGameWorld(InWorld);
		UGameInstance* GameInstance = IsValid(World) ? World->GetGameInstance() : nullptr;
		UYSRunSubsystem* Run = IsValid(GameInstance) ? GameInstance->GetSubsystem<UYSRunSubsystem>() : nullptr;

		if (IsValid(Run) == false || Args.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("[Run] 위협도 설정 실패 — 도는 게임 월드가 없거나 값이 없다. 예: YS.Run.RiftAlert 5"));
			return;
		}

		Run->SetRiftAlert(FCString::Atoi(*Args[0]));
	}

	FAutoConsoleCommandWithWorldAndArgs Command(
		TEXT("YS.Run.RiftAlert"),
		TEXT("시험용으로 위협도를 바꾼다. 그 뒤에 스폰한 종 행 몬스터부터 배율이 걸린다. 예: YS.Run.RiftAlert 5"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetRiftAlert));

	void ContinueRun(UWorld* InWorld)
	{
		UWorld* World = FindGameWorld(InWorld);

		if (IsValid(World) == false || IsValid(World->GetGameInstance()) == false)
		{
			return;
		}

		UYSRunSubsystem* Run = World->GetGameInstance()->GetSubsystem<UYSRunSubsystem>();

		if (IsValid(Run) == false)
		{
			return;
		}

		Run->ContinueRun();
	}

	void ReturnFromRun(UWorld* InWorld)
	{
		UWorld* World = FindGameWorld(InWorld);

		if (IsValid(World) == false || IsValid(World->GetGameInstance()) == false)
		{
			return;
		}

		UYSRunSubsystem* Run = World->GetGameInstance()->GetSubsystem<UYSRunSubsystem>();

		if (IsValid(Run) == false)
		{
			return;
		}

		Run->ReturnFromRun();
	}

	void Shop(const TArray<FString>& Args, UWorld* InWorld)
	{
		UWorld* World = FindGameWorld(InWorld);

		if (IsValid(World) == false)
		{
			return;
		}

		TActorIterator<AYSShopOutpost> It(World);

		if (!It)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Shop] 떠 있는 상점이 없다. 상점이 있는 구역에 가까이 간다."));
			return;
		}

		if (Args.IsEmpty() == false)
		{
			const int32 StockIndex = FCString::Atoi(*Args[0]);
			const EYSBuyBlock Block = It->GetBuyBlock(StockIndex);
			const bool bBought = It->Buy(StockIndex);
			UE_LOG(LogTemp, Log, TEXT("[Shop] %d번 구매 %s — %s"), StockIndex, bBought ? TEXT("성공") : TEXT("실패"), *UEnum::GetValueAsString(Block));
		}

		UE_LOG(LogTemp, Log, TEXT("[Shop] 가진 재화 %d"), World->GetGameInstance()->GetSubsystem<UYSInventorySubsystem>()->GetRunCurrency());

		const TConstArrayView<FYSItemStack> Stock = It->GetStock();

		for (int32 Index = 0; Index < Stock.Num(); ++Index)
		{
			const FYSItemDefinition* Definition = Stock[Index].Item.GetRow<FYSItemDefinition>(TEXT("Shop"));
			UE_LOG(LogTemp, Log, TEXT("[Shop] %d: %s x%d — %d — %s"), Index, *Stock[Index].Item.RowName.ToString(), Stock[Index].Amount, Definition ? Definition->ShopPrice : 0, *UEnum::GetValueAsString(It->GetBuyBlock(Index)));
		}
	}

	void AddCurrency(const TArray<FString>& Args, UWorld* InWorld)
	{
		const UWorld* World = FindGameWorld(InWorld);

		if (IsValid(World) && Args.IsEmpty() == false)
		{
			World->GetGameInstance()->GetSubsystem<UYSInventorySubsystem>()->AddRunCurrency(FCString::Atoi(*Args[0]));
		}
	}

	FAutoConsoleCommandWithWorldAndArgs AddCurrencyCommand(
		TEXT("YS.Run.AddCurrency"),
		TEXT("시험용. 런 재화를 더한다. 예: YS.Run.AddCurrency 500"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&AddCurrency));

	FAutoConsoleCommandWithWorldAndArgs ShopCommand(
		TEXT("YS.Run.Shop"),
		TEXT("시험용. 떠 있는 상점의 매물을 로그에 적는다. 순번을 주면 그 매물을 산다. 상호작용 조건은 보지 않는다. 예: YS.Run.Shop 0"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Shop));

	FAutoConsoleCommandWithWorld ContinueCommand(
		TEXT("YS.Run.Continue"),
		TEXT("시험용. 보스를 깬 뒤 선택 대기면 다음 스테이지로 간다."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&ContinueRun));

	FAutoConsoleCommandWithWorld ReturnCommand(
		TEXT("YS.Run.Return"),
		TEXT("시험용. 보스를 깬 뒤 선택 대기면 귀환해 영수증을 미정산으로 남긴다."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&ReturnFromRun));
}
#endif
