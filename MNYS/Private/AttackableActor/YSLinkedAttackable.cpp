// Fill out your copyright notice in the Description page of Project Settings.


#include "AttackableActor/YSLinkedAttackable.h"

#include "Ability/YSGameplayAbility.h"

void AYSLinkedAttackable::SetPoolActive(bool bActive)
{
	// 부모가 꺼질 때 컨텍스트를 놓으므로 그 전에 뺀다.
	if ( bActive == false && HitContext.IsValid() )
	{
		HitContext->OnOwnerEndedEvent.Remove(OwnerEndedHandle);
		OwnerEndedHandle.Reset();
	}

	Super::SetPoolActive(bActive);

	// 회피로 끊긴 스킬은 취소가 아니라 정상 종료로 닫힌다. 해제 명령은 취소에만 오므로 종료 알림을 듣는다.
	if ( bActive && HitContext.IsValid() )
	{
		OwnerEndedHandle = HitContext->OnOwnerEndedEvent.AddUObject(this, &AYSLinkedAttackable::HandleOwnerEnded);
	}
}

void AYSLinkedAttackable::HandleOwnerEnded()
{
	ReturnToPoolAfter(0.f);
}
