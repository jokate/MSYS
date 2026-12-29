// Fill out your copyright notice in the Description page of Project Settings.

#include "Stage/YSRosterPreviewActor.h"

#include "Animation/AnimSequenceBase.h"
#include "Camera/CameraComponent.h"
#include "Character/YSCharacterBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/YSDataStruct.h"
#include "TimerManager.h"

namespace YSRosterPreview
{
	void CopyMesh(const USkeletalMeshComponent* Source, USkeletalMeshComponent& Target)
	{
		Target.EmptyOverrideMaterials();
		Target.SetSkeletalMeshAsset(Source ? Source->GetSkeletalMeshAsset() : nullptr);

		if ( Source == nullptr )
		{
			return;
		}

		Target.SetRelativeTransform(Source->GetRelativeTransform());

		for ( int32 Index = 0; Index < Source->OverrideMaterials.Num(); ++Index )
		{
			Target.SetMaterial(Index, Source->OverrideMaterials[Index]);
		}
	}
}

AYSRosterPreviewActor::AYSRosterPreviewActor()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	WeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(Mesh);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetRelativeLocationAndRotation(FVector(320.f, 0.f, 10.f), FRotator(0.f, 180.f, 0.f));
}

void AYSRosterPreviewActor::ShowCharacter(const FYSCharacterInfo& Info)
{
	const AYSCharacterBase* Default = Info.PawnClass ? Cast<AYSCharacterBase>(Info.PawnClass->GetDefaultObject()) : nullptr;
	const USkeletalMeshComponent* DefaultWeapon = Default ? Default->WeaponMeshComponent.Get() : nullptr;

	YSRosterPreview::CopyMesh(Default ? Default->GetMesh() : nullptr, *Mesh);
	YSRosterPreview::CopyMesh(DefaultWeapon, *WeaponMesh);

	if ( DefaultWeapon != nullptr )
	{
		WeaponMesh->AttachToComponent(Mesh, FAttachmentTransformRules::KeepRelativeTransform, DefaultWeapon->GetAttachSocketName());
	}

	IdleAnimation = Info.RosterIdleAnimation;
	GetWorldTimerManager().ClearTimer(ReadyTimerHandle);

	if ( Info.RosterReadyAnimation == nullptr )
	{
		PlayIdle();
		return;
	}

	// 반복하지 않으면 끝 자세로 멈춰 있다. 그 자세에서 대기 모션으로 넘긴다.
	Mesh->PlayAnimation(Info.RosterReadyAnimation, false);
	GetWorldTimerManager().SetTimer(ReadyTimerHandle, this, &ThisClass::PlayIdle, Info.RosterReadyAnimation->GetPlayLength(), false);
}

void AYSRosterPreviewActor::PlayIdle()
{
	Mesh->PlayAnimation(IdleAnimation, true);
}
