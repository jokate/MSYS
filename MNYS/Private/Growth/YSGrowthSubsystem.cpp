#include "Growth/YSGrowthSubsystem.h"

#include "Algo/Count.h"
#include "Character/YSMonster.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "HAL/IConsoleManager.h"
#include "Subsystem/YSCombatEventSubsystem.h"
#include "Subsystem/YSSquadSubsystem.h"
#include "YSDeveloperSettings.h"

void UYSGrowthSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if ( UYSCombatEventSubsystem* CombatEvents = Collection.InitializeDependency<UYSCombatEventSubsystem>() )
	{
		ActorDefeatedHandle = CombatEvents->OnActorDefeated.AddUObject(this, &ThisClass::HandleActorDefeated);
		ZoneClearedHandle = CombatEvents->OnZoneCleared.AddUObject(this, &ThisClass::HandleZoneCleared);
	}
}

void UYSGrowthSubsystem::Deinitialize()
{
	if ( UYSCombatEventSubsystem* CombatEvents = GetGameInstance()->GetSubsystem<UYSCombatEventSubsystem>() )
	{
		CombatEvents->OnActorDefeated.Remove(ActorDefeatedHandle);
		CombatEvents->OnZoneCleared.Remove(ZoneClearedHandle);
	}

	Super::Deinitialize();
}

void UYSGrowthSubsystem::ResetForRun(int32 MemberCount)
{
	// 대원 폰은 스테이지를 열 때 새로 서면서 효과를 읽는다. 여기서 대원마다 알리지 않는다. 파츠와 같다.
	State.Members.Reset();
	State.Members.SetNum(FMath::Max(MemberCount, 0));
	OnGrowthChanged.Broadcast();
}

void UYSGrowthSubsystem::RestoreState(const FYSGrowthSaveState& Saved, int32 MemberCount)
{
	State = Saved;
	State.Members.SetNum(FMath::Max(MemberCount, 0));

	// 저장한 뒤 카드 표에서 빠진 행은 버린다. 제시한 카드가 다 빠졌으면 다시 뽑는다.
	const auto IsMissing = [this](const FName& Row) { return FindCard(Row) == nullptr; };

	for ( FYSMemberGrowth& Growth : State.Members )
	{
		Growth.PickedCards.RemoveAll(IsMissing);
		Growth.OfferedCards.RemoveAll(IsMissing);
		RollOffer(Growth);
	}

	// 이어 하는 중이라 저장 알림(OnGrowthEdited)은 내지 않는다.
	OnGrowthChanged.Broadcast();
}

void UYSGrowthSubsystem::HandleActorDefeated(AActor* Defeated)
{
	const AYSMonster* Monster = Cast<AYSMonster>(Defeated);
	const UYSSquadSubsystem* Squad = GetGameInstance()->GetSubsystem<UYSSquadSubsystem>();

	if ( Monster == nullptr || Squad == nullptr )
	{
		return;
	}

	const float BenchShare = GetDefault<UYSDeveloperSettings>()->BenchExperienceShare;

	// 처치한 순간 필드에 있는 대원이 다 받고, 후방은 나눠 받는다. 쓰러진 대원은 받지 않는다.
	for ( int32 Member = 0; Member < State.Members.Num(); ++Member )
	{
		float HpRatio = 0.f;

		if ( Squad->GetMemberHpRatio(Member, HpRatio) && HpRatio > 0.f )
		{
			AddExperience(Member, Member == Squad->GetActiveMember() ? Monster->Experience : FMath::RoundToInt32(Monster->Experience * BenchShare));
		}
	}
}

void UYSGrowthSubsystem::HandleZoneCleared(int32 SlotIndex)
{
	// 정화 저장이 마지막 처치의 경험치보다 먼저 써진다. 다음 틱에 한 번 더 저장하게 한다.
	OnGrowthEdited.Broadcast();
}

void UYSGrowthSubsystem::AddExperience(int32 Member, int32 Amount)
{
	if ( State.Members.IsValidIndex(Member) == false )
	{
		return;
	}

	FYSMemberGrowth& Growth = State.Members[Member];
	const int32 OldLevel = Growth.Level;
	Growth.Experience += FMath::Max(Amount, 0);

	while ( Growth.Experience >= GetRequiredExperience(Growth.Level) )
	{
		Growth.Experience -= GetRequiredExperience(Growth.Level);
		++Growth.Level;
		++Growth.PendingChoices;
	}

	if ( Growth.Level == OldLevel )
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[Growth] 대원 %d 레벨 %d → %d · 고를 횟수 %d"), Member, OldLevel, Growth.Level, Growth.PendingChoices);
	RollOffer(Growth);
	NotifyEdited();
}

int32 UYSGrowthSubsystem::GetRequiredExperience(int32 Level)
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	return FMath::Max(Settings->FirstLevelExperience + Settings->LevelExperienceStep * ( Level - 1 ), 1);
}

bool UYSGrowthSubsystem::HasPendingChoice(int32 Member) const
{
	const FYSMemberGrowth* Growth = GetMember(Member);
	return Growth != nullptr && Growth->PendingChoices > 0;
}

int32 UYSGrowthSubsystem::FindPendingMember(int32 From, int32 Step) const
{
	const int32 Count = State.Members.Num();

	for ( int32 Offset = 0; Offset < Count; ++Offset )
	{
		const int32 Member = ( ( From + Offset * Step ) % Count + Count ) % Count;

		if ( HasPendingChoice(Member) )
		{
			return Member;
		}
	}

	return INDEX_NONE;
}

bool UYSGrowthSubsystem::PickCard(int32 Member, FName CardRow)
{
	if ( HasPendingChoice(Member) == false || State.Members[Member].OfferedCards.Contains(CardRow) == false )
	{
		return false;
	}

	FYSMemberGrowth& Growth = State.Members[Member];
	Growth.PickedCards.Add(CardRow);
	Growth.SkipCount = 0;
	UE_LOG(LogTemp, Log, TEXT("[Growth] 대원 %d 카드 %s 고름 (%d장째)"), Member, *CardRow.ToString(), Growth.PickedCards.Num());

	// 스탯을 먼저 다시 건다. 그 뒤 저장이 바뀐 최대 체력으로 비율을 적는다.
	OnMemberCardsChanged.Broadcast(Member);
	FinishChoice(Growth);
	return true;
}

bool UYSGrowthSubsystem::SkipOffer(int32 Member)
{
	if ( HasPendingChoice(Member) == false )
	{
		return false;
	}

	FYSMemberGrowth& Growth = State.Members[Member];
	const int32 LastStep = FMath::Max(GetDefault<UYSDeveloperSettings>()->CardGradeOdds.Num() - 1, 0);
	Growth.SkipCount = FMath::Min(Growth.SkipCount + 1, LastStep);
	UE_LOG(LogTemp, Log, TEXT("[Growth] 대원 %d 넘김 — 확률 단계 %d/%d"), Member, Growth.SkipCount, LastStep);

	FinishChoice(Growth);
	return true;
}

void UYSGrowthSubsystem::FinishChoice(FYSMemberGrowth& Growth)
{
	--Growth.PendingChoices;
	Growth.OfferedCards.Reset();
	RollOffer(Growth);
	NotifyEdited();
}

void UYSGrowthSubsystem::RollOffer(FYSMemberGrowth& Growth) const
{
	if ( Growth.PendingChoices <= 0 || Growth.OfferedCards.IsEmpty() == false )
	{
		return;
	}

	TMap<EYSCardGrade, TArray<FName>> Pool = BuildPool(Growth);
	const int32 OfferCount = GetDefault<UYSDeveloperSettings>()->CardOfferCount;

	while ( Growth.OfferedCards.Num() < OfferCount && Pool.IsEmpty() == false )
	{
		const EYSCardGrade Grade = RollGrade(Growth.SkipCount, Pool);
		TArray<FName>& Cards = Pool[Grade];
		const int32 Index = FMath::RandHelper(Cards.Num());

		Growth.OfferedCards.Add(Cards[Index]);
		Cards.RemoveAtSwap(Index);

		if ( Cards.IsEmpty() )
		{
			Pool.Remove(Grade);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[Growth] 제시 — %s"), *FString::JoinBy(Growth.OfferedCards, TEXT(", "), [](const FName& Row) { return Row.ToString(); }));
}

TMap<EYSCardGrade, TArray<FName>> UYSGrowthSubsystem::BuildPool(const FYSMemberGrowth& Growth) const
{
	TMap<EYSCardGrade, TArray<FName>> Pool;
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetGrowthCardTable();

	if ( Table == nullptr )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Growth] 카드 표가 없거나 행 구조가 FYSGrowthCardDefinition 이 아니라 카드를 뽑지 못했다."));
		return Pool;
	}

	for ( const FName& Row : Table->GetRowNames() )
	{
		const FYSGrowthCardDefinition* Card = FindCard(Row);

		if ( Card && Algo::Count(Growth.PickedCards, Row) < Card->MaxPicks )
		{
			Pool.FindOrAdd(Card->Grade).Add(Row);
		}
	}

	return Pool;
}

EYSCardGrade UYSGrowthSubsystem::RollGrade(int32 SkipCount, const TMap<EYSCardGrade, TArray<FName>>& Pool) const
{
	const TArray<FYSCardGradeOdds>& Odds = GetDefault<UYSDeveloperSettings>()->CardGradeOdds;
	const FYSCardGradeOdds Step = Odds.IsValidIndex(SkipCount) ? Odds[SkipCount] : FYSCardGradeOdds();

	// 남은 카드가 있는 등급끼리만 견준다. 다 고른 등급의 몫은 남은 등급이 비율대로 나눠 갖는다.
	float Total = 0.f;

	for ( const TPair<EYSCardGrade, TArray<FName>>& Pair : Pool )
	{
		Total += Step.Weights.FindRef(Pair.Key);
	}

	float Roll = FMath::FRand() * Total;
	EYSCardGrade Result = Pool.CreateConstIterator()->Key;

	for ( const TPair<EYSCardGrade, TArray<FName>>& Pair : Pool )
	{
		const float Weight = Step.Weights.FindRef(Pair.Key);

		if ( Weight <= 0.f )
		{
			continue;
		}

		Result = Pair.Key;

		if ( Roll < Weight )
		{
			break;
		}

		Roll -= Weight;
	}

	return Result;
}

void UYSGrowthSubsystem::GetMemberEffects(int32 Member, TArray<TSubclassOf<UGameplayEffect>>& OutEffects) const
{
	const FYSMemberGrowth* Growth = GetMember(Member);

	if ( Growth == nullptr )
	{
		return;
	}

	for ( const FName& Row : Growth->PickedCards )
	{
		if ( const FYSGrowthCardDefinition* Card = FindCard(Row) )
		{
			OutEffects.Add(Card->Effect.LoadSynchronous());
		}
	}
}

const FYSGrowthCardDefinition* UYSGrowthSubsystem::FindCard(FName CardRow) const
{
	const UDataTable* Table = GetDefault<UYSDeveloperSettings>()->GetGrowthCardTable();
	return Table ? Table->FindRow<FYSGrowthCardDefinition>(CardRow, TEXT("GrowthCard"), false) : nullptr;
}

void UYSGrowthSubsystem::NotifyEdited()
{
	OnGrowthChanged.Broadcast();
	OnGrowthEdited.Broadcast();
}

#if !UE_BUILD_SHIPPING
namespace YSGrowthTest
{
	void Run(const TArray<FString>& Args, UWorld* World)
	{
		const UGameInstance* GameInstance = IsValid(World) ? World->GetGameInstance() : nullptr;
		UYSGrowthSubsystem* Growth = GameInstance ? GameInstance->GetSubsystem<UYSGrowthSubsystem>() : nullptr;

		if ( Growth == nullptr || Args.Num() < 2 )
		{
			UE_LOG(LogTemp, Warning, TEXT("[Growth] 런 중에 친다. 예: YS.Growth xp 0 100 (대원 0 에게 100) · YS.Growth pick 0 2 (대원 0 이 카드 2) · YS.Growth skip 0"));
			return;
		}

		const int32 Member = FCString::Atoi(*Args[1]);
		const int32 Value = Args.IsValidIndex(2) ? FCString::Atoi(*Args[2]) : 0;
		const FYSMemberGrowth* Current = Growth->GetMember(Member);

		if ( Args[0] == TEXT("xp") )
		{
			Growth->AddExperience(Member, Value);
		}
		else if ( Args[0] == TEXT("skip") )
		{
			Growth->SkipOffer(Member);
		}
		else if ( Args[0] == TEXT("pick") && Current && Current->OfferedCards.IsValidIndex(Value) )
		{
			Growth->PickCard(Member, FName(Current->OfferedCards[Value]));
		}
	}

	FAutoConsoleCommandWithWorldAndArgs Command(
		TEXT("YS.Growth"),
		TEXT("시험용. xp <대원> <양> · pick <대원> <카드 번호> · skip <대원>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
#endif
