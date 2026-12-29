// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "YSRosterPreviewActor.generated.h"

class UAnimSequenceBase;
class UCameraComponent;
class USkeletalMeshComponent;
struct FYSCharacterInfo;

/** 편성 화면이 보여 주는 모델과 카메라. 폰을 스폰하지 않고 폰 클래스의 메시만 빌린다. */
UCLASS()
class MNYS_API AYSRosterPreviewActor : public AActor
{
	GENERATED_BODY()

public :
	AYSRosterPreviewActor();

	/** 모델을 바꾸고 준비 모션부터 튼다. */
	void ShowCharacter(const FYSCharacterInfo& Info);

private :
	void PlayIdle();

	UPROPERTY(VisibleAnywhere, Category = "YS | Roster")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "YS | Roster")
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	UPROPERTY(VisibleAnywhere, Category = "YS | Roster")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> IdleAnimation;

	FTimerHandle ReadyTimerHandle;
};
