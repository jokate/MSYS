// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "General/YSEnum.h"

class UYSAbilityPlaybackBase;
struct FYSPlaybackContext;
struct FYSPlaybackRoute;

/** 상태 기계가 노드 배열 · 컨텍스트를 얻고, 노드 출입을 알리는 곳. 어빌리티가 구현한다. 자동 테스트는 가짜를 넣는다. */
class MNYS_API FYSPlaybackHost
{
public :
	virtual ~FYSPlaybackHost() = default;

	virtual const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& GetPlaybackNodes() = 0;
	virtual TSharedPtr<FYSPlaybackContext> GetPlaybackContextForMachine() const = 0;

	/** Play 직전. 진입 시 커밋을 여기서 한다. */
	virtual void OnPlaybackEntering(UYSAbilityPlaybackBase& Node) {}

	/** Play 직후. 일이 시작됐는지 여기서 센다. */
	virtual void OnPlaybackEntered(UYSAbilityPlaybackBase& Node) {}

	/** EndPlay 직후. */
	virtual void OnPlaybackExited(UYSAbilityPlaybackBase& Node) {}

	/** 체인 종료 경로를 탔다. 어빌리티를 끝낸다. 노드 정리는 Stop 이 한다. */
	virtual void OnPlaybackChainFinished() = 0;
};

/**
 * 플레이백 계층 상태 기계. 평면 노드 배열 위에서 부모 번호로 계층을 본다.
 * 활성 사슬은 바깥 묶음부터 잎까지다. 잎이 지금 노드다.
 * 전이는 공통 조상 아래를 잎→부모로 끝내고 부모→목적지로 켠다. 목적지가 묶음이면 진입 경로로 자식을 고른다.
 * 이벤트는 잎 → 안쪽 묶음 → 바깥 묶음 순서로 받는다.
 */
struct MNYS_API FYSPlaybackMachine
{
public :
	static constexpr int32 MaxDepth = 8;

	void SetHost(FYSPlaybackHost* InHost) { Host = InHost; }

	/** 이 노드로 들어갈 수 있는가. Transition 이 쓰는 경로 고르기와 같은 코드다. 조건을 소비하지 않고 상태도 안 바꾼다. */
	static bool CanEnter(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, int32 Index, const TSharedPtr<FYSPlaybackContext>& Context);
	bool CanEnter(int32 Index) const;

	/** 이 노드로 간다. 들어갈 수 없으면 지금 상태 그대로 false. 지금 노드가 없을 때 못 들어가면 체인을 끝낸다. */
	bool Transition(int32 Index);

	/** 체인 종료 경로. 어빌리티에 알린다. */
	void Finish();

	/** 활성 사슬을 잎부터 모두 끝낸다. 모션 워프도 푼다. 전이 도중에 불려도 된다. */
	void Stop();

	/** 이어하기. 이 잎을 Play 없이 지금 노드로 두고 이 입력으로 경로를 본다. 조상은 켜지 않은 것으로 둔다. */
	bool Resume(int32 Index, const FGameplayTag& InputTag, EYSInputPhase InputPhase);

	bool HandleInput(const FGameplayTag& InputTag, EYSInputPhase InputPhase);
	void HandleInputWindowClosed();
	bool IsInLateInput() const;
	void OnHit(const TArray<FHitResult>& HitResults);
	void HandleContextTagChanged();

	UYSAbilityPlaybackBase* GetCurrent() const;
	int32 GetCurrentIndex() const { return ActiveChain.Num() > 0 ? ActiveChain.Last() : INDEX_NONE; }
	const TArray<int32>& GetActiveChain() const { return ActiveChain; }

	/** 전이 · 종료 · 정지마다 오른다. 노드가 행동이나 태스크를 돌린 사이 전이가 있었는지 이것으로 안다. */
	int32 GetEpoch() const { return Epoch; }

private :
	struct FEntryStep
	{
		int32 GroupIndex = INDEX_NONE;
		const FYSPlaybackRoute* Route = nullptr;
	};

	static bool ResolveEntry(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, int32 Index, const TSharedPtr<FYSPlaybackContext>& Context, int32 Depth, TArray<FEntryStep>* OutSteps);
	static bool IsRoutePassable(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, const FYSPlaybackRoute& Route, const TSharedPtr<FYSPlaybackContext>& Context, int32 Depth);
	static bool IsAncestorOf(const TArray<TObjectPtr<UYSAbilityPlaybackBase>>& Nodes, int32 Ancestor, int32 Index);

	UYSAbilityPlaybackBase* GetNode(int32 Index) const;
	int32 FindExitBoundary(int32 Target) const;
	void ExitAbove(int32 KeepCount);
	bool EnterNode(int32 Index, const TSharedPtr<FYSPlaybackContext>& Context, int32 StartEpoch);

	FYSPlaybackHost* Host = nullptr;

	TArray<int32> ActiveChain;
	int32 Epoch = 0;

	// 전이 안에서 다시 전이가 일어난 깊이. 즉시 분기가 서로를 부르는 고리를 끊는다.
	int32 Depth = 0;
};
