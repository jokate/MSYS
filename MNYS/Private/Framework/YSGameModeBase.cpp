// Fill out your copyright notice in the Description page of Project Settings.


#include "Framework/YSGameModeBase.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "EngineUtils.h"
#include "GenericTeamAgentInterface.h"
#include "YSBattleActor.h"
#include "YSDeveloperSettings.h"
#include "Engine/DataTable.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "GameFramework/PlayerController.h"
#include "Stage/YSMonsterSpawner.h"
#include "Stage/YSOutpost.h"
#include "Stage/YSZoneSlot.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Subsystem/YSRunSubsystem.h"
#include "Subsystem/YSSquadSubsystem.h"

namespace
{
	// CustomTimeDilation 이 0 이면 이동 계산에서 0 으로 나누는 경로가 생긴다. 멈춤은 이 값으로 대신한다.
	constexpr float MinTimeDilation = 0.0001f;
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

	TArray<const AYSZoneSlot*> FoundSlots;

	for ( TActorIterator<AYSZoneSlot> It(GetWorld()); It; ++It )
	{
		ZoneSlots.Add(*It);
		FoundSlots.Add(*It);
	}

	if ( UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr )
	{
		Run->RollOutposts(GetWorld(), FoundSlots);
	}

	if ( UYSCombatEventSubsystem* CombatEvents = UYSCombatEventSubsystem::Get(this) )
	{
		ActorDefeatedHandle = CombatEvents->OnActorDefeated.AddUObject(this, &AYSGameModeBase::RecordZoneActorDefeated);
	}

	SpawnRunSquad();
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
	}

	Super::EndPlay(EndPlayReason);
}

void AYSGameModeBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	SetTimeDilation();
	UpdateZoneStreaming();
}

void AYSGameModeBase::RecordZoneActorDefeated(AActor* Actor)
{
	UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( IsValid(Actor) == false || Run == nullptr )
	{
		return;
	}

	const ULevel* Level = Actor->GetLevel();

	for ( const TPair<int32, FYSLoadedZone>& Pair : LoadedZones )
	{
		if ( Pair.Value.Streaming != nullptr && Pair.Value.Streaming->GetLoadedLevel() == Level )
		{
			if ( Run->RecordDefeated(Pair.Key, Actor->GetFName()) )
			{
				HandleZoneCleared(Pair.Key);
			}
			return;
		}
	}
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

			LoadedZones.Remove(SlotIndex);
			continue;
		}

		if ( Loaded->bStateApplied == false && Loaded->Streaming != nullptr && Loaded->Streaming->IsLevelVisible() )
		{
			ApplyZoneState(SlotIndex, Loaded->Streaming->GetLoadedLevel());
			SpawnZoneOutposts(*ZoneSlot, Loaded->Streaming->GetLoadedLevel());
			Loaded->bStateApplied = true;
		}
	}
}

void AYSGameModeBase::ApplyZoneState(int32 SlotIndex, const ULevel* Level) const
{
	UYSRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSRunSubsystem>() : nullptr;

	if ( Run == nullptr || Level == nullptr )
	{
		return;
	}

	const FYSZoneState* State = Run->FindZoneState(SlotIndex);

	// 지우는 동안 레벨의 액터 배열이 바뀌지 않게 먼저 모은다.
	TArray<AActor*> Defeated;
	int32 RemainingEnemies = 0;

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

		const AYSMonsterSpawner* Spawner = Cast<AYSMonsterSpawner>(Actor);

		// 스폰된 몬스터는 레벨에 없어 처치 기록으로 못 지운다. 깬 구역에 적이 다시 나오지 않게 스폰 액터를 지운다.
		if ( Spawner != nullptr && State != nullptr && State->bCleared )
		{
			Defeated.Add(Actor);
			continue;
		}

		// 아직 안 나온 몬스터를 빼고 세면 첫 단계만 잡아도 구역이 클리어된다.
		if ( Spawner != nullptr )
		{
			RemainingEnemies += Spawner->GetPendingCount();
			continue;
		}

		const IYSBattleActor* BattleActor = Cast<IYSBattleActor>(Actor);

		if ( BattleActor != nullptr && BattleActor->IsDead() == false )
		{
			++RemainingEnemies;
		}
	}

	for ( AActor* Actor : Defeated )
	{
		Actor->Destroy();
	}

	Run->SetRemainingEnemies(SlotIndex, RemainingEnemies);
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

	const FVector TraceOffset(0.f, 0.f, Settings->OutpostGroundTraceHeight);

	for ( int32 Index = 0; Index < Outposts->Num(); ++Index )
	{
		const FYSOutpostPlacement& Placement = (*Outposts)[Index];

		if ( Placement.SlotIndex != ZoneSlot.GetSlotIndex() || Placement.bCompleted )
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

		// 위치는 구역 레벨이 뜨기 전에 뽑았다. 위에서 아래로 쏴서 바닥에 올린다. 폰에 맞지 않게 지형만 본다.
		const FVector Point = ZoneSlot.GetActorTransform().TransformPosition(Placement.LocalLocation);
		FHitResult Hit;

		if ( World->LineTraceSingleByObjectType(Hit, Point + TraceOffset, Point - TraceOffset, FCollisionObjectQueryParams(ECC_WorldStatic)) == false )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Stage] 거점 %d (%s) 아래에 바닥이 없어 띄우지 못했다. 자리 %d"), Index, *Placement.OutpostRow.ToString(), Placement.SlotIndex);
			continue;
		}

		FActorSpawnParameters Params;
		Params.OverrideLevel = Level;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.bDeferConstruction = true;

		const FTransform SpawnTransform(ZoneSlot.GetActorRotation(), Hit.ImpactPoint);
		AYSOutpost* Outpost = World->SpawnActor<AYSOutpost>(OutpostClass, SpawnTransform, Params);

		if ( Outpost == nullptr )
		{
			continue;
		}

		Outpost->InitOutpost(Index, Placement.OutpostRow);
		Outpost->FinishSpawning(SpawnTransform);
	}
}
