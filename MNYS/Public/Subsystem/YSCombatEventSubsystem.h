// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "YSCombatEventSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnManualTargetSwitched, AActor* /*NewTarget*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FYSOnCombatPhaseChanged, AActor* /*PhaseOwner*/, int32 /*NewPhase*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnActorDefeated, AActor* /*Defeated*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnZoneCleared, int32 /*SlotIndex*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnJustAvoided, AActor* /*Avoider*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FYSOnAttackTelegraphBegan, AActor* /*Attacker*/, bool /*bUnjustable*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnAttackTelegraphEnded, AActor* /*Attacker*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnDamageTaken, AActor* /*Target*/);
DECLARE_MULTICAST_DELEGATE(FYSOnSquadWiped);
DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnStageCleared, FName /*StageRow*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnMidBossDefeated, FName /*StageRow*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FYSOnUnlocked, FName /*UnlockId*/);

enum class EYSRunResult : uint8;
struct FYSRunReceipt;
DECLARE_MULTICAST_DELEGATE_TwoParams(FYSOnRunEnded, EYSRunResult /*Result*/, const FYSRunReceipt& /*Receipt*/);

/** 전투 알림 허브. 컴포넌트 · 서브시스템끼리 서로를 찾아 부르지 않고 여기 델리게이트로만 알린다. */
UCLASS()
class MNYS_API UYSCombatEventSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public :
	static UYSCombatEventSubsystem* Get(const UObject* WorldContextObject);

	// 플레이어가 Q/E 로 타겟을 바꿨을 때. 첫 잡기도 포함한다.
	FYSOnManualTargetSwitched OnManualTargetSwitched;

	// 페이즈가 오른 직후. 듣는 쪽이 PhaseOwner 로 자기 액터인지 가린다.
	FYSOnCombatPhaseChanged OnPhaseChanged;

	// 플레이어 대원이 아닌 전투 액터의 HP 가 0 이 된 직후. 대원의 HP 0 은 다운이라 여기로 오지 않는다.
	FYSOnActorDefeated OnActorDefeated;

	// 구역의 남은 적이 0 이 되어 정화된 직후. 키는 구역 자리 번호.
	FYSOnZoneCleared OnZoneCleared;

	// 저스트 회피가 성공한 직후. 같은 저스트 창에서는 한 번.
	FYSOnJustAvoided OnJustAvoided;

	// 공격 예고 구간이 시작 · 끝난 직후. 피아를 가리지 않는다. 끝은 몽타주가 끊겨도 온다.
	FYSOnAttackTelegraphBegan OnAttackTelegraphBegan;
	FYSOnAttackTelegraphEnded OnAttackTelegraphEnded;

	// 피해가 들어간 직후. 피아를 가리지 않는다. 무적으로 버려진 피해는 오지 않는다.
	FYSOnDamageTaken OnDamageTaken;

	// 스쿼드 전원이 다운됐을 때 한 번.
	FYSOnSquadWiped OnSquadWiped;

	// 보스방 구역을 깼을 때. 키는 스테이지 정의 표 행.
	FYSOnStageCleared OnStageCleared;

	// 중보스 자리 구역을 깼을 때. 키는 스테이지 정의 표 행.
	FYSOnMidBossDefeated OnMidBossDefeated;

	// 해금 ID 가 처음 열린 직후.
	FYSOnUnlocked OnUnlocked;

	// 런이 끝난 직후, 본부로 가기 전에 한 번. 결과는 런 클리어 · 귀환 · 전멸 · 출격 실패. 영수증은 그 런에서 얻은 것.
	FYSOnRunEnded OnRunEnded;
};
