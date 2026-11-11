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
	UFUNCTION(BlueprintCallable, Category = "YS | Playback Graph")
	static FString ExportGraphJson(UYSPlaybackGraphAsset* Asset);

	// 전부 검사해 오류가 없을 때만 그래프를 통째로 다시 쓰고 컴파일한다. 덮기 전 내용은 Saved/PlaybackGraphBackup/ 에 남는다.
	UFUNCTION(BlueprintCallable, Category = "YS | Playback Graph")
	static FString ApplyGraphJson(UYSPlaybackGraphAsset* Asset, const FString& Json);

	// 그래프를 건드리지 않고 지금 컴파일 산출물의 노드 · 경로 · 조건 수와 내용 요약값(digest)을 돌려준다.
	UFUNCTION(BlueprintCallable, Category = "YS | Playback Graph")
	static FString GetCompileResult(UYSPlaybackGraphAsset* Asset);
};
