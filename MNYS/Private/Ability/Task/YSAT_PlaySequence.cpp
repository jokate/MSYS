// Fill out your copyright notice in the Description page of Project Settings.


#include "Ability/Task/YSAT_PlaySequence.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "DefaultLevelSequenceInstanceData.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieSceneSequencePlaybackSettings.h"
#include "YSDeveloperSettings.h"

UYSAT_PlaySequence* UYSAT_PlaySequence::CreatePlaySequenceTask(UGameplayAbility* OwningAbility,
                                                               const FYSSequencePlaySettings& InSettings, AActor* Instigator, AActor* Target)
{
	UYSAT_PlaySequence* Task = NewAbilityTask<UYSAT_PlaySequence>(OwningAbility);
	Task->SequenceSettings = InSettings;
	Task->InstigatorActor = Instigator;
	Task->TargetActor = Target;
	return Task;
}

void UYSAT_PlaySequence::Activate()
{
	Super::Activate();
	
	if ( IsValid(InstigatorActor) == false )
	{
		BroadcastInterrupted(TEXT("시전자 없음"));
		return;
	}

	// 실패하면 앞 몽타주를 멈추지 않도록 로드를 먼저 한다.
	ULevelSequence* Sequence = SequenceSettings.Sequence.LoadSynchronous();
	if ( IsValid(Sequence) == false )
	{
		BroadcastInterrupted(TEXT("시퀀스 없음"));
		return;
	}

	FMovieSceneSequencePlaybackSettings Settings;
	Settings.PlayRate = SequenceSettings.PlayRate;
	Settings.bDisableCameraCuts = !SequenceSettings.bOverrideCameraBySequence;
	// bPauseAtEnd 가 꺼져 있어 끝에 닿으면 엔진이 멈추며 섹션 완료 모드대로 되돌린 뒤 OnFinished 를 쏜다. 끝나기 전에 끊기면 OnDestroy 뒤 다음 틱에 되돌린다.
	ALevelSequenceActor* SequenceActor = nullptr;
	LevelSequencePlayer = ULevelSequencePlayer::CreateLevelSequencePlayer( this, Sequence , Settings, SequenceActor);
	LevelSequenceActor = SequenceActor;

	if ( IsValid(LevelSequencePlayer) == false || IsValid(LevelSequenceActor) == false )
	{
		BroadcastInterrupted(TEXT("플레이어 생성 실패"));
		return;
	}

	if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(InstigatorActor))
	{
		ASC->CurrentMontageStop(SequenceSettings.MontageBlendOutTime);
	}

	// 몽타주 정지가 같은 어빌리티의 몽타주 태스크를 '중단'으로 끝내면 그 전환이 이 태스크까지 끝낸다. 정리는 OnDestroy 가 이미 했다.
	if ( IsValid(LevelSequencePlayer) == false || IsValid(LevelSequenceActor) == false )
	{
		return;
	}

	// 시퀀스는 시전자 로컬 공간(원점 = 시전자 위치, +X = 정면)으로 저작한다. 어태치 대신 Transform Origin 을 쓰는 건 어태치는 플레이어가 움직이면 적·카메라가 끌려가고 CMC 와 충돌하기 때문.
	LevelSequenceActor->bOverrideInstanceData = true;
	if (UDefaultLevelSequenceInstanceData* InstanceData = Cast<UDefaultLevelSequenceInstanceData>(LevelSequenceActor->DefaultInstanceData))
	{
		InstanceData->TransformOrigin = FTransform(InstigatorActor->GetActorRotation(), InstigatorActor->GetActorLocation());
	}

	const UYSDeveloperSettings* DevSettings = GetDefault<UYSDeveloperSettings>();
	LevelSequenceActor->SetBindingByTag(DevSettings->SequenceInstigatorBindingTag, { InstigatorActor });
	
	if (LevelSequenceActor->FindNamedBinding(DevSettings->SequenceTargetBindingTag).IsValid())	
	{
		if ( IsValid(TargetActor) )
		{
			UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(TargetActor);
			
			if (IsValid(TargetASC) )
			{
				TargetASC->CurrentMontageStop(SequenceSettings.MontageBlendOutTime);
			}
			
        	LevelSequenceActor->SetBindingByTag(DevSettings->SequenceTargetBindingTag, { TargetActor });	
		}
	}
	
	LevelSequencePlayer->OnFinished.AddDynamic(this, &ThisClass::OnSequenceFinished);
	LevelSequencePlayer->Play();
}

void UYSAT_PlaySequence::OnDestroy(bool bInOwnerFinished)
{
	if ( IsValid(LevelSequencePlayer) )
	{
		LevelSequencePlayer->OnFinished.RemoveAll(this);
	}

	// 애님 노티파이 안에서 바로 Stop 하면 애니 복원이 PostAnimEvaluation 재귀 check 로 크래시해, 다음 틱 액터 EndPlay 의 Stop 에 맡긴다.
	if ( IsValid(LevelSequenceActor) )
	{
		LevelSequenceActor->SetLifeSpan(0.01f);
	}

	LevelSequencePlayer = nullptr;
	LevelSequenceActor = nullptr;

	Super::OnDestroy(bInOwnerFinished);
}

void UYSAT_PlaySequence::BroadcastInterrupted(const TCHAR* Reason)
{
	UE_LOG(LogTemp, Warning, TEXT("[Sequence] %s: 시퀀스를 재생하지 못했다(%s, %s). '중단'으로 넘긴다."),
		*GetNameSafe(Ability), Reason, *SequenceSettings.Sequence.ToString());

	if ( ShouldBroadcastAbilityTaskDelegates() == false )
	{
		return;
	}

	OnSequenceInterruptedDelegate.Broadcast();
}

void UYSAT_PlaySequence::OnSequenceFinished()
{
	if ( ShouldBroadcastAbilityTaskDelegates() )
	{
		OnSequenceFinishedDelegate.Broadcast();
	}
}

