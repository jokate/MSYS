// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "General/YSEnum.h"
#include "General/YSStruct.h"
#include "Parts/YSItemTypes.h"
#include "YSRunSubsystem.generated.h"

class AYSZoneSlot;
class UGameplayEffect;
struct FYSOutpostQuota;
struct FYSStageDefinition;
enum class EYSBuyBlock : uint8;

UENUM()
enum class EYSRunPhase : uint8
{
	None,
	InProgress		UMETA(DisplayName = "진행"),
	AwaitingChoice	UMETA(DisplayName = "귀환 · 계속 선택"),
	Ended			UMETA(DisplayName = "끝"),
};

UENUM()
enum class EYSRunResult : uint8
{
	Cleared			UMETA(DisplayName = "런 클리어"),
	Returned		UMETA(DisplayName = "귀환"),
	Wiped			UMETA(DisplayName = "전멸"),
	SortieFailed	UMETA(DisplayName = "출격 실패"),
};

USTRUCT()
struct FYSZonePlacement
{
	GENERATED_BODY()

	UPROPERTY()
	TSoftObjectPtr<UWorld> ZoneLevel;

	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	UPROPERTY()
	EYSZoneRole Role = EYSZoneRole::Normal;

	// 뽑기 표의 행. 비어 있으면 정화해도 상자가 없다.
	UPROPERTY()
	FName LootRow;
};

/** 정화한 구역에 남은 전리품. */
USTRUCT()
struct FYSZoneLoot
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FYSItemStack> Items;

	// 월드 위치. 구역 자리는 스테이지 동안 바뀌지 않는다. 바닥은 상자를 놓을 때 찾는다.
	UPROPERTY()
	FVector Location = FVector::ZeroVector;
};

USTRUCT()
struct FYSOutpostPlacement
{
	GENERATED_BODY()

	UPROPERTY()
	FName OutpostRow;

	UPROPERTY()
	int32 SlotIndex = INDEX_NONE;

	// 구역 자리 액터 기준. 구역 레벨도 자리 액터 변환으로 뜨므로 다시 띄워도 같은 곳이다.
	UPROPERTY()
	FVector LocalLocation = FVector::ZeroVector;

	UPROPERTY()
	bool bCompleted = false;

	// 거점에 남은 아이템. 남아 있으면 처리한 뒤에도 거점이 다시 나온다.
	UPROPERTY()
	TArray<FYSItemStack> Stock;
};

/** 스테이지 하나의 배치. 한 번 뽑으면 다시 뽑지 않는다. */
USTRUCT()
struct FYSStagePlan
{
	GENERATED_BODY()

	UPROPERTY()
	FName StageRow;

	UPROPERTY()
	TSoftObjectPtr<UWorld> StageMap;

	// 순번이 자리 번호다. 지형과 겹치는지 봐야 해서 스테이지 맵이 처음 열릴 때 한 번 뽑는다.
	UPROPERTY()
	TArray<FYSZonePlacement> Zones;

	UPROPERTY()
	int32 ReturnCurrency = 0;

	// 구역을 놓은 뒤 한 번 뽑는다.
	UPROPERTY()
	bool bOutpostsRolled = false;

	UPROPERTY()
	TArray<FYSOutpostPlacement> Outposts;
};

USTRUCT()
struct FYSZoneObjectiveState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bCompleted = false;

	// 뜻은 목표가 정한다.
	UPROPERTY()
	int32 Progress = 0;
};

/** 구역 하나의 런 중 상태. 처치한 액터와 목표는 구역 레벨 안의 액터 이름으로 남긴다. */
USTRUCT()
struct FYSZoneState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bCleared = false;

	UPROPERTY()
	TSet<FName> DefeatedActors;

	// 키는 목표가 붙은 액터 이름. 처치 기록에 넣으면 구역을 다시 띄울 때 그 액터가 지워진다.
	UPROPERTY()
	TMap<FName, FYSZoneObjectiveState> Objectives;

	// 구역을 띄울 때마다 그 레벨에 놓인 적과 안 끝난 필요 목표로 다시 센다.
	UPROPERTY()
	int32 RemainingGoals = 0;

	UPROPERTY()
	FYSZoneLoot Loot;

	/** 처치를 남긴다. 이것으로 남은 것이 없어졌으면 true. */
	bool RecordDefeated(FName ActorName);

	/** 목표의 상태를 남긴다. 필요한 목표가 처음 끝나 남은 것이 없어졌으면 true. */
	bool RecordObjective(FName ObjectiveName, const FYSZoneObjectiveState& NewState, bool bRequired);

private :
	bool FinishGoal();
};

/** 편성한 대원 하나가 스테이지를 넘어 이어 가는 상태. */
USTRUCT()
struct FYSRunMember
{
	GENERATED_BODY()

	UPROPERTY()
	FName CharacterRow;

	// 최대 체력 대비. 0 이면 쓰러져 있다.
	UPROPERTY()
	float HpRatio = 1.f;

	// 이번 런에서 부활을 썼다. 스테이지를 넘어도 남는다.
	UPROPERTY()
	bool bReviveUsed = false;
};

/** 런 배치와 지금 스테이지의 구역 상태를 런 동안 메모리에 두고, 고비마다 런 저장 슬롯에도 쓴다. 런이 끝나면 슬롯을 지운다. */
DECLARE_MULTICAST_DELEGATE(FYSOnRunEffectsChanged);

UCLASS()
class MNYS_API UYSRunSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public :
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** 편성(캐릭터 표 행 이름)을 받고, 스테이지 정의 표의 행 순서대로 스테이지를 잡고 첫 스테이지로 간다. 편성이 비거나 런 중이면 시작하지 않는다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	bool StartRun(const TArray<FName>& InRoster);

	/** 런 끝은 여기 한 곳이다. 런 중일 때 한 번만 처리하고, 「런 끝」을 알린 뒤 본부로 간다. */
	void EndRun(EYSRunResult Result);

	/** 보스를 깬 뒤 선택을 기다릴 때만 다음 스테이지로 간다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	bool ContinueRun();

	/** 보스를 깬 뒤 선택을 기다릴 때만 영수증을 남기고 런을 끝낸다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	bool ReturnFromRun();

	UFUNCTION(BlueprintPure, Category = "YS | Run")
	bool HasSavedRun() const;

	/** 런 중이 아니고 저장한 런이 있으면 그 상태로 되돌리고 그 스테이지 맵을 연다. 칸 모양이 다르거나 맵이 비었으면 저장을 버린다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	bool ResumeSavedRun();

	/** 런 배치를 비우고 본부 맵을 연다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	void ReturnToHQ();

	EYSRunPhase GetRunPhase() const { return RunPhase; }

	bool IsAwaitingChoice() const { return RunPhase == EYSRunPhase::AwaitingChoice; }

	const TArray<FYSRunMember>& GetMembers() const { return Members; }

	/** 런 중이거나 선택 대기이고 World 가 지금 스테이지 맵이면 true. */
	bool IsCurrentStage(const UWorld* World) const;

	/** 다음 스테이지로 간다. 대원 체력은 이어 가고, 쓰러진 대원 중 편성 순서가 앞선 한 명을 부활시킨다. 지난 스테이지의 구역 상태는 버린다. 마지막 스테이지였으면 false. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	bool AdvanceStage();

	/** 지금 스테이지의 구역을 아직 안 뽑았으면 뽑아 저장한다. 보스방을 놓지 못했으면 false. */
	bool RollZones(const UWorld* World, const FVector& Start);

	/** World 가 지금 스테이지 맵이 아니면 비어 있다. */
	TConstArrayView<FYSZonePlacement> GetZones(const UWorld* World) const;

	/** 보스방부터 놓는다. FitToGround 는 그 위치에 놓을 수 있으면 높이를 맞추고 true 를 낸다. 놓을 곳을 못 찾은 구역은 빠진다. */
	static TArray<FYSZonePlacement> RollZonePlacements(const FYSStageDefinition& Definition, const FVector& Start, int32 Tries, FRandomStream& Stream, TFunctionRef<bool(FVector&)> FitToGround);

	/** 지금 스테이지에서 이 자리에 띄울 구역. 런이 없거나 World 가 지금 스테이지 맵이 아니면 비어 있다. */
	TSoftObjectPtr<UWorld> GetZoneLevel(const UWorld* World, int32 SlotIndex) const;

	const FYSZoneState* FindZoneState(int32 SlotIndex) const { return ZoneStates.Find(SlotIndex); }

	void SetRemainingGoals(int32 SlotIndex, int32 Count);

	/** 놓인 적의 처치를 남긴다. 이 처치로 구역이 클리어됐으면 true. LootLocation 은 그때 상자를 놓을 자리다. */
	bool RecordDefeated(int32 SlotIndex, FName ActorName, const FVector& LootLocation);

	/** 목표의 진행이나 완료를 남긴다. 이것으로 구역이 클리어됐으면 true. LootLocation 은 그때 상자를 놓을 자리다. */
	bool RecordObjective(int32 SlotIndex, FName ObjectiveName, const FYSZoneObjectiveState& NewState, bool bRequired, const FVector& LootLocation);

	/** 처음 클리어할 때 한 번만 전리품을 굴리고 저장한다. */
	UFUNCTION(BlueprintCallable, Category = "YS | Run")
	void MarkZoneCleared(int32 SlotIndex, const FVector& LootLocation);

	/** 구역에 남은 전리품. 다 받았거나 World 가 지금 스테이지 맵이 아니면 nullptr. */
	const FYSZoneLoot* FindZoneLoot(const UWorld* World, int32 SlotIndex) const;

	/** 구역에 남은 전리품을 들어가는 만큼 받고 받은 수를 돌려준다. 보스를 깬 뒤 선택 대기 중에도 받는다. */
	int32 CollectZoneLoot(const UWorld* World, int32 SlotIndex);

	/** 지금 스테이지의 거점을 아직 안 뽑았으면 자리 상자 안에서 뽑는다. 보스방에는 깔지 않는다. */
	void RollOutposts(const UWorld* World, const TArray<const AYSZoneSlot*>& Slots);

	/** World 가 지금 스테이지 맵이 아니면 nullptr. */
	const TArray<FYSOutpostPlacement>* GetOutposts(const UWorld* World) const;

	/** 처리하지 않은 거점이면 처리로 남기고 그 종류의 위협도 증가량만큼 올린다. */
	bool CompleteOutpost(const UWorld* World, int32 OutpostIndex);

	/** 거점에 남은 매물. World 가 지금 스테이지 맵이 아니거나 순번이 틀리면 nullptr. */
	const TArray<FYSItemStack>* FindOutpostStock(const UWorld* World, int32 OutpostIndex) const;

	/** 보스를 깬 뒤 선택 대기 중이면 NotForSale. 그때는 거점 처리가 되지 않아 위협도 없이 살 수 있다. */
	EYSBuyBlock GetOutpostBuyBlock(const UWorld* World, int32 OutpostIndex, int32 StockIndex) const;

	/** 매물 하나를 사고 목록에서 뺀다. 막혔으면 아무것도 바꾸지 않고 false. */
	bool BuyOutpostStock(const UWorld* World, int32 OutpostIndex, int32 StockIndex);

	/** 런 동안 스쿼드 전원에게 효과를 건다. RunEffect 는 적어 두고 스테이지마다 새로 생기는 대원에게도 다시 건다. InstantEffect 는 지금 대원에게 한 번만 건다. */
	void GrantEffects(TSoftClassPtr<UGameplayEffect> RunEffect, TSubclassOf<UGameplayEffect> InstantEffect);

	const TArray<TSoftClassPtr<UGameplayEffect>>& GetRunEffects() const { return RunEffects; }

	/** 런 효과 목록이 바뀌었다. 대원 스탯 컴포넌트가 구독한다. */
	FYSOnRunEffectsChanged OnRunEffectsChanged;

	/** 이번 런에 부활이 남았나. 런 밖이면 항상 true. */
	bool CanRevive(int32 MemberIndex) const;

	/** 부활을 썼다고 적고 저장한다. 런 밖이면 아무것도 하지 않는다. */
	void MarkRevived(int32 MemberIndex);

	/** 한 프레임에 여러 번 불러도 다음 틱에 한 번만 쓴다. 상자 하나에서 여러 줄을 받으면 편집 알림이 줄마다 온다. 런 밖이면 쓰지 않는다. */
	void RequestSave();

	int32 GetRiftAlert() const { return RiftAlert; }
	void SetRiftAlert(int32 Value);

	/** 위협도와 YS Developer Settings 의 계수로 낸 배율. 종 행이 있는 적에게 곱한다. */
	float GetRiftAlertHpScale() const;
	float GetRiftAlertDamageScale() const;

private :
	bool IsRunActive() const { return RunPhase == EYSRunPhase::InProgress || RunPhase == EYSRunPhase::AwaitingChoice; }

	void OpenCurrentStage() const;

	/** 종류마다 최소를 먼저 넣고 총량까지 최대가 남은 종류를 가중치로 더한 뒤 섞는다. 돌려준 포인터는 Definition 안을 가리킨다. */
	static TArray<const FYSOutpostQuota*> RollOutpostKinds(const FYSStageDefinition& Definition, FRandomStream& Stream);

	void HandleZoneCleared(int32 SlotIndex);
	void HandleStageCleared(FName StageRow);
	void HandleSquadWiped();
	void ResetRunData();

	/** 지금 떠 있는 스쿼드의 체력을 옮겨 적는다. 폰은 스테이지마다 새로 생겨서 맵이 바뀌기 전에 불러야 한다. */
	void CaptureMembers();
	void ReviveFirstDowned();

	/** 런 중일 때만 쓴다. 구역 정화 · 스테이지 진입 · 거점 처리 같은 고비에서 부른다. 처치마다 쓰지 않아 이어 하면 정화 전 처치는 되살아난다. */
	void SaveRun() const;
	void DeleteSavedRun() const;

	UPROPERTY()
	EYSRunPhase RunPhase = EYSRunPhase::None;

	FTimerHandle ReturnToHQTimer;
	FDelegateHandle ZoneClearedHandle;
	FDelegateHandle StageClearedHandle;
	FDelegateHandle SquadWipedHandle;

	void HandleInventoryEdited();
	void HandleGrowthEdited();

	void FlushRequestedSave();

	FDelegateHandle InventoryEditedHandle;
	FDelegateHandle GrowthEditedHandle;
	bool bSaveRequested = false;

	UPROPERTY()
	TArray<FYSRunMember> Members;

	UPROPERTY()
	TArray<FYSStagePlan> StagePlans;

	UPROPERTY()
	int32 CurrentStageIndex = INDEX_NONE;

	UPROPERTY()
	TMap<int32, FYSZoneState> ZoneStates;

	UPROPERTY()
	FYSRunReceipt Receipt;

	// 위협도. 타게팅의 Threat 점수와 겹치지 않게 이름을 따로 둔다.
	UPROPERTY()
	int32 RiftAlert = 0;

	// 거점에서 받은 런 한정 효과. 같은 효과를 두 번 받으면 두 번 걸린다.
	UPROPERTY()
	TArray<TSoftClassPtr<UGameplayEffect>> RunEffects;
};
