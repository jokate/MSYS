// Fill out your copyright notice in the Description page of Project Settings.


#include "Framework/YSGameModeBase.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GenericTeamAgentInterface.h"
#include "YSBattleActor.h"
#include "YSDeveloperSettings.h"
#include "Engine/DataTable.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "Stage/YSLootChest.h"
#include "Stage/YSOutpost.h"
#include "Stage/YSZoneObjectiveComponent.h"
#include "Stage/YSZoneSlot.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Subsystem/YSRunSubsystem.h"
#include "Subsystem/YSSquadSubsystem.h"

namespace
{
	// CustomTimeDilation 이 0 이면 이동 계산에서 0 으로 나누는 경로가 생긴다. 멈춤은 이 값으로 대신한다.
	constexpr float MinTimeDilation = 0.0001f;

	// 상자를 구역 벽에서 이만큼 띄운다(cm).
	constexpr float LootChestWallMargin = 100.f;

	/** 위에서 아래로 쏴서 바닥을 찾는다. 폰에 맞지 않게 지형만 본다. */
	bool FindGround(const UWorld& World, const FVector& Point, FVector& Ground)
	{
		const FVector TraceOffset(0.f, 0.f, GetDefault<UYSDeveloperSettings>()->OutpostGroundTraceHeight);
		FHitResult Hit;

		if ( World.LineTraceSingleByObjectType(Hit, Point + TraceOffset, Point - TraceOffset, FCollisionObjectQueryParams(ECC_WorldStatic)) == false )
		{
			return false;
		}

		Ground = Hit.ImpactPoint;
		return true;
	}
}

bool FYSTimeDilationFactor::AppliesTo(const AActor* Actor) const
{
	if ( Scope == EYSTimeDilationScope::All )
	{
		return true;
	}

	const AActor* Owner = ScopeOwner.Get();

	if ( Scope == EYSTimeDilationScope::Participants )
	{
		return Actor == Owner || ScopeActors.Contains(Actor);
	}

	if ( IsValid(Owner) == false || Actor == Owner )
	{
		return false;
	}

	const IGenericTeamAgentInterface* TeamAgent = Cast<const IGenericTeamAgentInterface>(Owner);

	if ( TeamAgent == nullptr )
	{
		return false;
	}

	return TeamAgent->GetTeamAttitudeTowards(*Actor) != ETeamAttitude::Friendly;
}

void AYSGameModeBase::SetTimeDilation()
{
	for (TWeakObjectPtr<AActor> TimeDilationTarget : TimeDilationActors )
	{
		AActor* TimeDilationActor = TimeDilationTarget.Get();

		if ( IsValid(TimeDilationActor) == false )
		{
			continue;
		}

		// 액터마다 자기에게 해당하는 가장 최근 요청을 쓴다.
		float Dilation = 1.f;

		for ( int32 Index = TimeDilationFactors.Num() - 1; Index >= 0; --Index )
		{
			if ( TimeDilationFactors[Index].AppliesTo(TimeDilationActor) )
			{
				Dilation = TimeDilationFactors[Index].TimeDilation;
				break;
			}
		}

		TimeDilationActor->CustomTimeDilation = FMath::Max(Dilation, MinTimeDilation);
	}
}

void AYSGameModeBase::RegisterTimeDilation(UObject* Object, float TimeDilation, EYSTimeDilationScope Scope, AActor* ScopeOwner, const TArray<AActor*>& ScopeActors)
{
	if ( Object == nullptr )
		return;

	FYSTimeDilationFactor NewFactor;
	NewFactor.DilationCaller = Object;
	NewFactor.TimeDilation = TimeDilation;
	NewFactor.Scope = Scope;
	NewFactor.ScopeOwner = ScopeOwner;

	for ( AActor* ScopeActor : ScopeActors )
	{
		NewFactor.ScopeActors.Add(ScopeActor);
	}

	TimeDilationFactors.Add(NewFactor);

	SetTimeDilation();
}

void AYSGameModeBase::RemoveTimeDilation(UObject* Object)
{
	if ( Object == nullptr )
		return;

	TimeDilationFactors.RemoveAll([Object](const FYSTimeDilationFactor& Factor) { return Factor == Object; });

	SetTimeDilation();
}

void AYSGameModeBase::StartTimedDilation(float TimeDilation, float Duration, EYSTimeDilationScope Scope, AActor* ScopeOwner, const TArray<AActor*>& ScopeActors)
{
	UWorld* World = GetWorld();

	if ( Duration <= 0.f || IsValid(World) == false )
	{
		return;
	}

	// 요청마다 키가 달라야 한 요청의 해제가 다른 요청을 걷어내지 않는다. 팩터가 강참조로 붙들어 해제 전에는 사라지지 않는다.
	UObject* Caller = NewObject<UYSTimeDilationKey>(this);
	RegisterTimeDilation(Caller, TimeDilation, Scope, ScopeOwner, ScopeActors);

	// 월드 타이머는 액터 시간 배율을 받지 않아 정지 중에도 제때 풀린다.
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakCaller = TWeakObjectPtr<UObject>(Caller)]()
	{
		RemoveTimeDilation(WeakCaller.Get());
	}), Duration, false);
}

void AYSGameModeBase::BeginPlay()
{
	Super::BeginPlay();

	SpawnZoneSlots();

	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(this) )
	{
		ActorDefeatedHandle = CombatEvents->OnActorDefeated.AddUObject(this, &AYSGameModeBase::RecordZoneActorDefeated);
		ZoneObjectiveChangedHandle = CombatEvents->OnZoneObjectiveChanged.AddUObject(this, &AYSGameModeBase::RecordZoneObjective);
	}

	SpawnRunSquad();
}

void AYSGameModeBase::SpawnZoneSlots()
{
	UWorld* World = GetWorld();
	UYSRunSubsystem* Run = UGameInstance::GetSubsystem<UYSRunSubsystem>(GetGameInstance());

	if ( Run == nullptr || Run->IsCurrentStage(World) == false )
	{
		return;
	}

	AController* PC = World->GetFirstPlayerController();
	const AActor* Start = nullptr;
	FVector StartLocation = FVector::ZeroVector;

	if ( IsValid(PC) )
	{
		Start = FindPlayerStart(PC);
	}

	if ( IsValid(Start) )
	{
		StartLocation = Start->GetActorLocation();
	}

	if ( Run->RollZones(World, StartLocation) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Stage] 보스방을 놓지 못해 깰 수 없는 스테이지라 출격 실패로 런을 끝낸다."));
		Run->EndRun(EYSRunResult::SortieFailed);
		return;
	}

	TArray<const AYSZoneSlot*> SpawnedSlots;
	const TConstArrayView<FYSZonePlacement> Zones = Run->GetZones(World);

	for ( int32 Index = 0; Index < Zones.Num(); ++Index )
	{
		const FTransform SpawnTransform(Zones[Index].Location);
		AYSZoneSlot* ZoneSlot = World->SpawnActorDeferred<AYSZoneSlot>(AYSZoneSlot::StaticClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

		if ( ZoneSlot == nullptr )
		{
			continue;
		}

		ZoneSlot->InitSlot(Index);
		ZoneSlot->FinishSpawning(SpawnTransform);
		ZoneSlots.Add(ZoneSlot);
		SpawnedSlots.Add(ZoneSlot);
	}

	Run->RollOutposts(World, SpawnedSlots);
}

UClass* AYSGameModeBase::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	const UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( Run != nullptr && Run->IsCurrentStage(GetWorld()) && Cast<APlayerController>(InController) != nullptr )
	{
		return nullptr;
	}

	return Super::GetDefaultPawnClassForController_Implementation(InController);
}

void AYSGameModeBase::SpawnRunSquad()
{
	UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;
	UYSSquadSubsystem* Squad = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSSquadSubsystem>() : nullptr;

	if ( Run == nullptr || Squad == nullptr || Run->IsCurrentStage(GetWorld()) == false )
	{
		return;
	}

	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetCharacterTable();

	if ( Table == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 캐릭터 표가 없거나 행 구조가 FYSCharacterInfo 가 아니라 스쿼드를 채우지 못했다."));
		Run->EndRun(EYSRunResult::SortieFailed);
		return;
	}

	TArray<FYSCharacterInfo> Definitions;
	TArray<float> HpRatios;

	for ( const FYSRunMember& Member : Run->GetMembers() )
	{
		// 행이 없어도 빈 정의로 자리를 채운다. 스쿼드의 대원 번호가 편성 번호와 같아야 체력을 되돌려 적는다.
		FYSCharacterInfo& Definition = Definitions.AddDefaulted_GetRef();
		HpRatios.Add(Member.HpRatio);

		const FYSCharacterInfo* Info = Table->FindRow<FYSCharacterInfo>(Member.CharacterRow, TEXT("RunSquad"), false);

		if ( Info == nullptr )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Run] 캐릭터 표에 편성 행 %s 이 없어 뺐다."), *Member.CharacterRow.ToString());
			continue;
		}

		Definition = *Info;
	}

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AActor* Start = PC ? FindPlayerStart(PC) : nullptr;
	Squad->InitializeSquad(Definitions, Start ? Start->GetActorTransform() : FTransform::Identity, HpRatios);

	UE_LOG(LogTemp, Log, TEXT("[Run] 스쿼드 %d명 스폰 (편성 %d명)"), Squad->GetSlotCount(), Run->GetMembers().Num());

	if ( Squad->GetSlotCount() == 0 )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Run] 띄운 대원이 없어 출격 실패로 런을 끝낸다."));
		Run->EndRun(EYSRunResult::SortieFailed);
	}
}

void AYSGameModeBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(this) )
	{
		CombatEvents->OnActorDefeated.Remove(ActorDefeatedHandle);
		CombatEvents->OnZoneObjectiveChanged.Remove(ZoneObjectiveChangedHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void AYSGameModeBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	SetTimeDilation();
	UpdateZoneStreaming();
	UpdateZoneBoundaries();
}

void AYSGameModeBase::RecordZoneActorDefeated(AActor* Actor)
{
	UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( IsValid(Actor) == false || Run == nullptr )
	{
		return;
	}

	const int32 SlotIndex = FindZoneSlotIndex(Actor);

	// 런이나 스테이지가 끝나 비워진 구역 상태를 다시 만들지 않는다.
	if ( Run->FindZoneState(SlotIndex) == nullptr )
	{
		return;
	}

	if ( SlotIndex == INDEX_NONE )
	{
		return;
	}

	FYSLoadedZone& Zone = LoadedZones[SlotIndex];

	// 놓인 적은 처치 뒤 파괴될 때 한 번 더 온다. 먼저 죽은 적의 시체 자리로 덮지 않는다.
	if ( Run->FindZoneState(SlotIndex)->DefeatedActors.Contains(Actor->GetFName()) == false )
	{
		Zone.LastDefeatedLocation = Actor->GetActorLocation();
	}

	if ( Zone.CountedActors.Contains(Actor->GetFName()) == false )
	{
		return;
	}

	if ( Run->RecordDefeated(SlotIndex, Actor->GetFName(), Zone.LastDefeatedLocation.Get(Actor->GetActorLocation())) == false )
	{
		return;
	}

	HandleZoneCleared(SlotIndex);
}

void AYSGameModeBase::RecordZoneObjective(const UYSZoneObjectiveComponent& Objective)
{
	UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;
	const int32 SlotIndex = FindZoneSlotIndex(Objective.GetOwner());

	if ( Run == nullptr || SlotIndex == INDEX_NONE )
	{
		return;
	}

	const FName ObjectiveName = Objective.GetObjectiveName();

	if ( LoadedZones[SlotIndex].CountedActors.Contains(ObjectiveName) == false )
	{
		// 구역이 세기 전에 끝난 목표는 ApplyZoneState 가 세면서 받는다.
		UE_CLOG(LoadedZones[SlotIndex].bStateApplied, LogTemp, Warning, TEXT("[Stage] 자리 %d 의 목표 %s 은 구역 레벨에 놓인 액터가 아니라 세지 않았다."), SlotIndex, *ObjectiveName.ToString());
		return;
	}

	// 런이나 스테이지가 끝나 비워진 구역 상태를 다시 만들지 않는다.
	if ( Run->FindZoneState(SlotIndex) == nullptr )
	{
		return;
	}

	if ( Objective.IsBegun() && Objective.IsRequired() )
	{
		LoadedZones[SlotIndex].bActivated = true;
	}

	FYSZoneObjectiveState NewState;
	NewState.bCompleted = Objective.IsCompleted();
	NewState.Progress = Objective.GetProgress();

	// 처치 없이 끝난 목표는 목표 액터 자리에 놓는다.
	const FVector LootLocation = LoadedZones[SlotIndex].LastDefeatedLocation.Get(Objective.GetOwner()->GetActorLocation());

	if ( Run->RecordObjective(SlotIndex, ObjectiveName, NewState, Objective.IsRequired(), LootLocation) == false )
	{
		return;
	}

	HandleZoneCleared(SlotIndex);
}

bool AYSGameModeBase::IsZoneStatePending(const AActor* Actor) const
{
	const int32 SlotIndex = FindZoneSlotIndex(Actor);
	return SlotIndex != INDEX_NONE && LoadedZones[SlotIndex].bStateApplied == false;
}

bool AYSGameModeBase::IsPlayerInZone(const AActor* Actor) const
{
	const AYSZoneSlot* ZoneSlot = FindZoneSlot(FindZoneSlotIndex(Actor));
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = IsValid(PC) ? PC->GetPawn() : nullptr;

	if ( ZoneSlot == nullptr || IsValid(Pawn) == false )
	{
		return false;
	}

	return ZoneSlot->IsInside(Pawn->GetActorLocation(), Pawn->GetSimpleCollisionRadius());
}

FVector AYSGameModeBase::ClampToZone(const AActor* Actor, const FVector& Ground, float Radius) const
{
	const AYSZoneSlot* ZoneSlot = FindZoneSlot(FindZoneSlotIndex(Actor));

	if ( ZoneSlot == nullptr || ZoneSlot->IsInside(Ground, Radius) )
	{
		return Ground;
	}

	const FVector Clamped = ZoneSlot->ClampInside(Ground, Radius);
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const FVector SearchExtent(Radius, Radius, GetDefault<UYSDeveloperSettings>()->SpawnGroundTraceHeight);
	FNavLocation NavPoint;

	if ( IsValid(Navigation) && Navigation->ProjectPointToNavigation(Clamped, NavPoint, SearchExtent) )
	{
		return NavPoint.Location;
	}

	return Clamped;
}

const AYSZoneSlot* AYSGameModeBase::FindZoneSlot(int32 SlotIndex) const
{
	for ( const TWeakObjectPtr<AYSZoneSlot>& ZoneSlot : ZoneSlots )
	{
		if ( ZoneSlot.IsValid() && ZoneSlot->GetSlotIndex() == SlotIndex )
		{
			return ZoneSlot.Get();
		}
	}

	return nullptr;
}

int32 AYSGameModeBase::FindZoneSlotIndex(const AActor* Actor) const
{
	if ( IsValid(Actor) == false )
	{
		return INDEX_NONE;
	}

	const ULevel* Level = Actor->GetLevel();

	for ( const TPair<int32, FYSLoadedZone>& Pair : LoadedZones )
	{
		if ( Pair.Value.Streaming != nullptr && Pair.Value.Streaming->GetLoadedLevel() == Level )
		{
			return Pair.Key;
		}
	}

	return INDEX_NONE;
}

void AYSGameModeBase::HandleZoneCleared(int32 SlotIndex) const
{
	const FGameplayTag Cue = GetDefault<UYSDeveloperSettings>()->ZoneClearedCue;
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(PC ? PC->GetPawn() : nullptr);

	if ( Cue.IsValid() == false )
	{
		static bool bWarned = false;
		UE_CLOG(bWarned == false, LogTemp, Warning, TEXT("[Stage] 「상황 종료」 큐 태그가 비어 있어 자리 %d 정화에 큐를 내지 않았다."), SlotIndex);
		bWarned = true;
	}
	else if ( IsValid(ASC) )
	{
		ASC->ExecuteGameplayCue(Cue, ASC->MakeEffectContext());
	}

	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(this) )
	{
		CombatEvents->OnZoneCleared.Broadcast(SlotIndex);
	}
}

void AYSGameModeBase::UpdateZoneStreaming()
{
	UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;

	if ( ZoneSlots.IsEmpty() || IsValid(Pawn) == false )
	{
		return;
	}

	const UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const FVector PlayerLocation = Pawn->GetActorLocation();

	for ( const TWeakObjectPtr<AYSZoneSlot>& WeakSlot : ZoneSlots )
	{
		const AYSZoneSlot* ZoneSlot = WeakSlot.Get();

		if ( ZoneSlot == nullptr )
		{
			continue;
		}

		const int32 SlotIndex = ZoneSlot->GetSlotIndex();
		const float Distance = ZoneSlot->GetDistanceTo(PlayerLocation);
		FYSLoadedZone* Loaded = LoadedZones.Find(SlotIndex);

		if ( Loaded == nullptr )
		{
			const TSoftObjectPtr<UWorld> Zone = Run ? Run->GetZoneLevel(World, SlotIndex) : TSoftObjectPtr<UWorld>();

			if ( Distance > Settings->ZoneLoadDistance || Zone.IsNull() )
			{
				continue;
			}

			bool bSuccess = false;
			const ULevelStreamingDynamic::FLoadLevelInstanceParams Params(World, Zone.ToString(), ZoneSlot->GetActorTransform());
			ULevelStreamingDynamic* Streaming = ULevelStreamingDynamic::LoadLevelInstance(Params, bSuccess);

			if ( bSuccess == false )
			{
				UE_LOG(LogTemp, Warning, TEXT("[Stage] 자리 %d 에 구역 %s 을 띄우지 못했다."), SlotIndex, *Zone.ToString());
			}

			FYSLoadedZone& NewZone = LoadedZones.Add(SlotIndex);
			NewZone.Streaming = bSuccess ? Streaming : nullptr;
			continue;
		}

		if ( Distance > Settings->ZoneUnloadDistance )
		{
			if ( Loaded->Streaming != nullptr )
			{
				Loaded->Streaming->SetIsRequestingUnloadAndRemoval(true);
			}

			// 자리를 먼저 지워야 내려가는 동안의 처치와 목표 완료가 런에 적히지 않는다.
			LoadedZones.Remove(SlotIndex);
			continue;
		}

		if ( Loaded->bStateApplied == false && Loaded->Streaming != nullptr && Loaded->Streaming->IsLevelVisible() )
		{
			ApplyZoneState(SlotIndex, *Loaded);
			SpawnZoneOutposts(*ZoneSlot, Loaded->Streaming->GetLoadedLevel());
			Loaded->bStateApplied = true;
		}

		// 막 정화한 구역도 다시 띄운 구역도 여기서만 놓는다.
		if ( Loaded->bStateApplied && Loaded->bLootSpawned == false )
		{
			Loaded->bLootSpawned = SpawnLootChest(*ZoneSlot, Loaded->Streaming->GetLoadedLevel());
		}
	}
}

void AYSGameModeBase::UpdateZoneBoundaries()
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( Run == nullptr || IsValid(Pawn) == false )
	{
		return;
	}

	for ( const TWeakObjectPtr<AYSZoneSlot>& WeakSlot : ZoneSlots )
	{
		AYSZoneSlot* ZoneSlot = WeakSlot.Get();

		if ( ZoneSlot == nullptr )
		{
			continue;
		}

		const int32 SlotIndex = ZoneSlot->GetSlotIndex();
		const FYSZoneState* State = Run->FindZoneState(SlotIndex);

		if ( Run->GetZoneLevel(GetWorld(), SlotIndex).IsNull() || ( State != nullptr && State->bCleared ) )
		{
			ZoneSlot->SetBoundaryState(EYSZoneBoundaryState::Hidden);
			continue;
		}

		FYSLoadedZone* Loaded = LoadedZones.Find(SlotIndex);

		const bool bEntered = Loaded != nullptr && Loaded->bLocked == false && ZoneSlot->IsInside(Pawn->GetActorLocation(), Pawn->GetSimpleCollisionRadius());

		if ( bEntered && ( Loaded->bActivated || HasPlacedEnemy(*Loaded) ) )
		{
			LockZone(SlotIndex, *Loaded);
		}

		if ( Loaded == nullptr || Loaded->bLocked == false )
		{
			ZoneSlot->SetBoundaryState(EYSZoneBoundaryState::Open);
			continue;
		}

		ZoneSlot->SetBoundaryState(EYSZoneBoundaryState::Locked);
		KeepInsideZone(*ZoneSlot, *Loaded, Pawn);
	}
}

void AYSGameModeBase::LockZone(int32 SlotIndex, FYSLoadedZone& Zone) const
{
	Zone.bLocked = true;
	UE_LOG(LogTemp, Log, TEXT("[Stage] 자리 %d 구역을 닫았다."), SlotIndex);

	for ( AActor* Enemy : CollectZoneEnemies(Zone) )
	{
		const FVector HalfHeight(0.f, 0.f, Enemy->GetSimpleCollisionHalfHeight());
		const FVector Ground = Enemy->GetActorLocation() - HalfHeight;
		const FVector Inside = ClampToZone(Enemy, Ground, Enemy->GetSimpleCollisionRadius());

		if ( Inside == Ground )
		{
			continue;
		}

		// 자리가 없어 못 옮기면 KeepInsideZone 이 겹치더라도 당긴다.
		const bool bMoved = Enemy->TeleportTo(Inside + HalfHeight, Enemy->GetActorRotation());
		UE_LOG(LogTemp, Log, TEXT("[Stage] 구역 밖의 %s 을 안으로 옮겼다. (성공 %d)"), *Enemy->GetName(), bMoved);
	}
}

void AYSGameModeBase::KeepInsideZone(const AYSZoneSlot& ZoneSlot, const FYSLoadedZone& Zone, APawn* Player) const
{
	TArray<AActor*> Actors = CollectZoneEnemies(Zone);
	Actors.Add(Player);

	for ( AActor* Actor : Actors )
	{
		const FVector Location = Actor->GetActorLocation();
		const float Radius = Actor->GetSimpleCollisionRadius();

		if ( ZoneSlot.IsInside(Location, Radius) )
		{
			continue;
		}

		Actor->SetActorLocation(ZoneSlot.ClampInside(Location, Radius), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

TArray<AActor*> AYSGameModeBase::CollectZoneEnemies(const FYSLoadedZone& Zone) const
{
	TArray<AActor*> Enemies;
	const ULevel* Level = Zone.Streaming ? Zone.Streaming->GetLoadedLevel() : nullptr;

	if ( Level == nullptr )
	{
		return Enemies;
	}

	for ( AActor* Actor : Level->Actors )
	{
		const IYSBattleActor* BattleActor = Cast<IYSBattleActor>(Actor);

		if ( IsValid(Actor) && BattleActor != nullptr && BattleActor->IsDead() == false )
		{
			Enemies.Add(Actor);
		}
	}

	return Enemies;
}

bool AYSGameModeBase::HasPlacedEnemy(const FYSLoadedZone& Zone) const
{
	return CollectZoneEnemies(Zone).ContainsByPredicate([&Zone](const AActor* Enemy) { return Zone.CountedActors.Contains(Enemy->GetFName()); });
}

void AYSGameModeBase::ApplyZoneState(int32 SlotIndex, FYSLoadedZone& Zone)
{
	const ULevel* Level = Zone.Streaming ? Zone.Streaming->GetLoadedLevel() : nullptr;
	UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( Run == nullptr || Level == nullptr )
	{
		return;
	}

	const FYSZoneState* State = Run->FindZoneState(SlotIndex);

	// 지우거나 목표를 복원하는 동안 레벨의 액터 배열이 바뀔 수 있어 먼저 모은다.
	TArray<AActor*> Defeated;
	TArray<UYSZoneObjectiveComponent*> Objectives;
	int32 RemainingGoals = 0;

	for ( AActor* Actor : Level->Actors )
	{
		if ( IsValid(Actor) == false )
		{
			continue;
		}

		if ( State != nullptr && State->DefeatedActors.Contains(Actor->GetFName()) )
		{
			Defeated.Add(Actor);
			continue;
		}

		if ( UYSZoneObjectiveComponent* Objective = Actor->FindComponentByClass<UYSZoneObjectiveComponent>() )
		{
			const FYSZoneObjectiveState* Saved = State ? State->Objectives.Find(Actor->GetFName()) : nullptr;
			const bool bCompleted = Saved != nullptr && Saved->bCompleted;
			Objectives.Add(Objective);
			Zone.CountedActors.Add(Actor->GetFName());

			if ( Objective->IsRequired() && bCompleted == false )
			{
				++RemainingGoals;
			}
		}

		const IYSBattleActor* BattleActor = Cast<IYSBattleActor>(Actor);

		if ( BattleActor != nullptr && BattleActor->IsDead() == false )
		{
			Zone.CountedActors.Add(Actor->GetFName());
			// 떨어져 사라지면 HP 0 신호가 오지 않는다. 처치로 적지 않으면 구역이 안 깨진다.
			Actor->OnDestroyed.AddUniqueDynamic(this, &AYSGameModeBase::RecordZoneActorDefeated);
			++RemainingGoals;
		}
	}

	for ( AActor* Actor : Defeated )
	{
		Actor->Destroy();
	}

	Run->SetRemainingGoals(SlotIndex, RemainingGoals);

	// 복원 알림을 받은 쪽이 목표를 바로 끝낼 수 있어 다 센 뒤에 돌려준다.
	for ( UYSZoneObjectiveComponent* Objective : Objectives )
	{
		RestoreZoneObjective(SlotIndex, Objective);
	}
}

void AYSGameModeBase::RestoreZoneObjective(int32 SlotIndex, UYSZoneObjectiveComponent* Objective)
{
	// 앞 목표를 돌려주다 런이 끝나면 구역 상태가 비워진다. 목표마다 다시 찾는다.
	const UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;
	const FYSZoneState* State = Run ? Run->FindZoneState(SlotIndex) : nullptr;

	if ( IsValid(Objective) == false || State == nullptr )
	{
		return;
	}

	Objective->Restore(State->Objectives.FindRef(Objective->GetObjectiveName()), State->bCleared);

	// 구역이 세기 전에 시작하거나 끝난 목표를 여기서 적는다. 이미 적은 목표는 두 번 세지 않는다.
	if ( Objective->IsBegun() || Objective->IsCompleted() )
	{
		RecordZoneObjective(*Objective);
	}
}

void AYSGameModeBase::SpawnZoneOutposts(const AYSZoneSlot& ZoneSlot, ULevel* Level)
{
	UWorld* World = GetWorld();
	const UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;
	const TArray<FYSOutpostPlacement>* Outposts = Run ? Run->GetOutposts(World) : nullptr;
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const UDataTable* Table = Settings->GetOutpostTable();

	if ( World == nullptr || Level == nullptr || Outposts == nullptr )
	{
		return;
	}

	if ( Table == nullptr )
	{
		UE_CLOG(Outposts->IsEmpty() == false, LogTemp, Warning, TEXT("[Stage] 거점 종류 표가 없거나 행 구조가 FYSOutpostDefinition 이 아니라 거점을 띄우지 못했다."));
		return;
	}

	for ( int32 Index = 0; Index < Outposts->Num(); ++Index )
	{
		const FYSOutpostPlacement& Placement = (*Outposts)[Index];

		if ( Placement.SlotIndex != ZoneSlot.GetSlotIndex() )
		{
			continue;
		}

		// 상점은 첫 구매로 처리된다. 매물이 남았으면 다시 놓는다.
		if ( Placement.bCompleted && Placement.Stock.IsEmpty() )
		{
			continue;
		}

		const FYSOutpostDefinition* Definition = Table->FindRow<FYSOutpostDefinition>(Placement.OutpostRow, TEXT("SpawnZoneOutposts"), false);
		UClass* OutpostClass = Definition ? Definition->OutpostClass.LoadSynchronous() : nullptr;

		if ( OutpostClass == nullptr )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Stage] 거점 종류 %s 의 행이나 액터가 비어 거점 %d 을 띄우지 못했다."), *Placement.OutpostRow.ToString(), Index);
			continue;
		}

		// 위치는 구역 레벨이 뜨기 전에 뽑았다.
		const FVector Point = ZoneSlot.GetActorTransform().TransformPosition(Placement.LocalLocation);
		FVector Ground;

		if ( FindGround(*World, Point, Ground) == false )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Stage] 거점 %d (%s) 아래에 바닥이 없어 띄우지 못했다. 자리 %d"), Index, *Placement.OutpostRow.ToString(), Placement.SlotIndex);
			continue;
		}

		FActorSpawnParameters Params;
		Params.OverrideLevel = Level;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.bDeferConstruction = true;

		const FTransform SpawnTransform(ZoneSlot.GetActorRotation(), Ground);
		AYSOutpost* Outpost = World->SpawnActor<AYSOutpost>(OutpostClass, SpawnTransform, Params);

		if ( Outpost == nullptr )
		{
			continue;
		}

		Outpost->InitOutpost(Index, Placement);
		Outpost->FinishSpawning(SpawnTransform);
	}
}

bool AYSGameModeBase::SpawnLootChest(const AYSZoneSlot& ZoneSlot, ULevel* Level) const
{
	UWorld* World = GetWorld();
	const int32 SlotIndex = ZoneSlot.GetSlotIndex();
	const UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;
	const FYSZoneLoot* Loot = Run ? Run->FindZoneLoot(World, SlotIndex) : nullptr;

	if ( World == nullptr || Level == nullptr || Loot == nullptr )
	{
		return false;
	}

	UClass* ChestClass = GetDefault<UYSDeveloperSettings>()->LootChestClass.LoadSynchronous();

	if ( ChestClass == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Loot] 전리품 상자 설정이 비어 자리 %d 에 상자를 놓지 못했다."), SlotIndex);
		return true;
	}

	// 떨어져 죽은 적의 높이는 지형 아래라 자리 높이에서 바닥을 다시 찾는다.
	FVector Ground = ZoneSlot.ClampInside(Loot->Location, LootChestWallMargin);
	Ground.Z = ZoneSlot.GetActorLocation().Z;

	if ( FindGround(*World, Ground, Ground) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Loot] 자리 %d 의 상자 아래에 바닥이 없어 자리 높이에 놓는다."), SlotIndex);
	}

	FActorSpawnParameters Params;
	Params.OverrideLevel = Level;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.bDeferConstruction = true;

	const FTransform SpawnTransform(ZoneSlot.GetActorRotation(), Ground);
	AYSLootChest* Chest = World->SpawnActor<AYSLootChest>(ChestClass, SpawnTransform, Params);

	if ( Chest != nullptr )
	{
		Chest->InitChest(SlotIndex);
		Chest->FinishSpawning(SpawnTransform);
	}

	return true;
}
