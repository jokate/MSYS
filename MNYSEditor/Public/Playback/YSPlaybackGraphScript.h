// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "YSPlaybackGraphScript.generated.h"

class UYSPlaybackGraphAsset;

// 그래프 에디터는 손으로만 그릴 수 있어서, 에디터 Python 이 그래프를 JSON 으로 읽고 다시 쓰는 길을 둔다. 저장은 하지 않는다.
UCLASS()
class UYSPlaybackGraphScript : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// 칸 이름은 C++ 이름이고 기본값과 다른 칸만 쓴다. 첫 상태가 시작 상태다.
	// 묶음은 플레이백이 묶음인 상태이고 size 를 갖는다. 소속은 pos · size 로 정해진다. 묶음 입구는 entries 에 있고 transitions 의 from 이 될 수 있다.
	// 종료 · 유지 노드는 출발 상태마다 하나이고, 그 자리는 출발 상태의 exit_pos · stay_pos 다. 없으면 출발 상태 아래 · 위에 놓는다.
	UFUNCTION(BlueprintCallable, Category = "YS | Playback Graph")
	static FString ExportGraphJson(UYSPlaybackGraphAsset* Asset);

	// 전부 검사해 오류가 없을 때만 그래프를 통째로 다시 쓰고 컴파일한다. 덮기 전 내용은 Saved/PlaybackGraphBackup/ 에 남는다.
	UFUNCTION(BlueprintCallable, Category = "YS | Playback Graph")
	static FString ApplyGraphJson(UYSPlaybackGraphAsset* Asset, const FString& Json);

	// 그래프를 건드리지 않고 지금 컴파일 산출물의 노드 · 경로 · 조건 수와 내용 요약값(digest)을 돌려준다.
	UFUNCTION(BlueprintCallable, Category = "YS | Playback Graph")
	static FString GetCompileResult(UYSPlaybackGraphAsset* Asset);

	// 그래프 에디터를 열지 않고 다시 굽는다. 결과는 GetCompileResult 와 같은 꼴이다. 에셋이 더러워지고 저장은 하지 않는다.
	UFUNCTION(BlueprintCallable, Category = "YS | Playback Graph")
	static FString CompileGraph(UYSPlaybackGraphAsset* Asset);

	// 그래프 에디터를 열고 그래프 전체가 보이게 맞춘다. 맞춤은 다음 프레임에 적용되므로 CaptureGraph 는 다음 호출에서 부른다.
	UFUNCTION(BlueprintCallable, Category = "YS | Playback Graph")
	static FString FocusGraph(UYSPlaybackGraphAsset* Asset);

	// 열려 있는 그래프 에디터의 그래프 패널만 PNG 로 찍는다. 결과에 path · width · height 가 있다.
	UFUNCTION(BlueprintCallable, Category = "YS | Playback Graph")
	static FString CaptureGraph(UYSPlaybackGraphAsset* Asset, const FString& FilePath);
};
