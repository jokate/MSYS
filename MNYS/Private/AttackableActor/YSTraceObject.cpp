// Fill out your copyright notice in the Description page of Project Settings.


#include "AttackableActor/YSTraceObject.h"
#include "AttackableActor/YSBlockingActor.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Ability/YSGameplayAbility.h"
#include "DrawDebugHelpers.h"
#include "GenericTeamAgentInterface.h"
#include "YSBattleActor.h"
#include "YSDeveloperSettings.h"
#include "Character/AttributeSet/YSCharacterAttributeSetBase.h"
#include "Character/Components/YSCameraManageComponent.h"
#include "General/YSGameplayTag.h"
#include "Library/YSBlueprintFunctionLibrary.h"

UYSTraceObject* UYSTraceObject::Create(UObject* InOuter, AActor* InOwnerActor, AActor* InInstigator, const FYSTraceConfig& InConfig,
	float InEffectScale, const TSharedPtr<FYSAbilityHitContext>& InHitContext)
{
	UYSTraceObject* TraceObject = NewObject<UYSTraceObject>(InOuter);
	TraceObject->OwnerActor  = InOwnerActor;
	TraceObject->Instigator = InInstigator;
	TraceObject->TraceConfig = InConfig;
	TraceObject->EffectScale = InEffectScale;
	TraceObject->HitContext = InHitContext;
	const EYSHitTrait NodeTraits = InHitContext.IsValid() ? InHitContext->GetHitTraits() : EYSHitTrait::None;
	TraceObject->HitTraits = NodeTraits | static_cast<EYSHitTrait>(InConfig.HitTraits);
	TraceObject->RemainHitProcessCount = InConfig.LimitHitCount;
	return TraceObject;
}

void UYSTraceObject::Start()
{
	if ( TraceConfig.bTraceOnce == false )
		return;

	_TraceByConfig();
	_End();
}

void UYSTraceObject::Tick(float DeltaTime)
{
	// 트레이싱 비용이 있어 히트카운트가 소진되면 처리하지 않는다.
	if ( bEnded || IsHitCountDepleted() )
		return; 
	
	_TraceByConfig();
}

void UYSTraceObject::Stop()
{
	bEnded = true;
	OnTraceEnded.Clear();
}

void UYSTraceObject::_End()
{
	if ( bEnded )
		return;

	bEnded = true;
	OnTraceEnded.Broadcast();
}

void UYSTraceObject::ResetHitState()
{
	TracedActors.Reset();
	HitTimeMap.Reset();
	JustAvoidGrantedActors.Reset();
	bHasPreviousLocation = false;
	PreviousLocation     = FVector::ZeroVector;
	RemainHitProcessCount = TraceConfig.LimitHitCount;
}

bool UYSTraceObject::DecreaseHitProcessCount()
{
	--RemainHitProcessCount;
	return IsHitCountDepleted();
}

bool UYSTraceObject::IsHitCountDepleted() const
{
	if ( TraceConfig.LimitHitCount <= 0)
	{
		return false;
	}
	
	return RemainHitProcessCount <= 0;
}

void UYSTraceObject::_TraceByConfig()
{
	if (!IsValid(OwnerActor))
		return;
	
	UWorld* World = OwnerActor->GetWorld();
	if (!IsValid(World))
		return;

	USkeletalMeshComponent* Mesh = OwnerActor->FindComponentByClass<USkeletalMeshComponent>();

	FVector Location      = OwnerActor->GetActorLocation();
	FTransform Transform  = OwnerActor->GetActorTransform();

	if (TraceConfig.SocketName != NAME_None)
	{
		if (IsValid(Mesh))
		{		
			Transform = Mesh->GetSocketTransform(TraceConfig.SocketName);
			Location  = Transform.GetLocation();
		}
	}
	else if (TraceConfig.RelativeLocation != FVector::ZeroVector)
	{
		Location = Transform.TransformPosition(TraceConfig.RelativeLocation);
	}

	const FVector Start = bHasPreviousLocation ? PreviousLocation : Location;

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(OwnerActor);

	for ( const TWeakObjectPtr<AActor>& Ignored : HitPayload.IgnoredActors )
	{
		if ( Ignored.IsValid() )
		{
			Params.AddIgnoredActor(Ignored.Get());
		}
	}

	TArray<FHitResult> RawHits;
	bool  bHit    = false;
	FVector LineEnd = Location;

	switch (TraceConfig.Shape)
	{
	case EYSTraceShape::Box:
		bHit = World->SweepMultiByProfile(RawHits, Start, Location, Transform.GetRotation(),
			TraceConfig.CollisionProfile,
			FCollisionShape::MakeBox(TraceConfig.Extent), Params);
		break;

	case EYSTraceShape::Sphere:
		bHit = World->SweepMultiByProfile(RawHits, Start, Location, FQuat::Identity,
			TraceConfig.CollisionProfile,
			FCollisionShape::MakeSphere(TraceConfig.Extent.X), Params);
		break;

	case EYSTraceShape::Capsule:
		bHit = World->SweepMultiByProfile(RawHits, Start, Location, Transform.GetRotation(),
			TraceConfig.CollisionProfile,
			FCollisionShape::MakeCapsule(TraceConfig.Extent.X, TraceConfig.Extent.Y), Params);
		break;

	case EYSTraceShape::Line:
		LineEnd = Location + Transform.GetUnitAxis(EAxis::X) * TraceConfig.Extent.X;
		bHit    = World->LineTraceMultiByProfile(RawHits, Location, LineEnd,
			TraceConfig.CollisionProfile, Params);
		break;
	}

	FVector Direction = (Start - Location).GetSafeNormal();
	EffectRotation = Direction.ToOrientationRotator();
	
	PreviousLocation     = Location;
	bHasPreviousLocation = true;
	
	const float  CurrentTime = World->GetTimeSeconds();
	TArray<FHitResult> ValidHits;
	int32 BlockedCount = 0;

	// 투사체 · 장판은 그 액터 자리에서, 근접은 휘두른 이의 자리에서 온다.
	const AActor* HitSource = ( IsValid(OwnerActor) && OwnerActor != Instigator ) ? OwnerActor.Get() : Instigator.Get();
	const FVector HitSourceLocation = IsValid(HitSource) ? HitSource->GetActorLocation() : Location;
	
	if (bHit)
	{
		for (const FHitResult& Hit : RawHits)
		{
			AActor* HitActor = Hit.GetActor();
			if (!IsValid(HitActor)) continue;
			
			if (TraceConfig.bContinuousHit)
			{
				if (const float* LastHitTime = HitTimeMap.Find(HitActor))
				{
					if (CurrentTime - *LastHitTime < TraceConfig.HitTimeCheck) continue;
				}
				
				HitTimeMap.Add(HitActor, CurrentTime);
			}
			else
			{
				if (TracedActors.Contains(HitActor)) continue;
				TracedActors.Add(HitActor);
			}

			// 막혔으면 위 기록이 남아 이번 판정 동안 다시 맞지 않는다.
			if (AYSBlockingActor::FindBlocker(HitActor, HitSourceLocation))
			{
				++BlockedCount;
				continue;
			}

			ValidHits.Add(Hit);
		}
	}

#if ENABLE_DRAW_DEBUG
	if (TraceConfig.bDebugDraw)
	{
		const FColor ShapeColor = ValidHits.Num() > 0 ? FColor::Red
		                        : bHit               ? FColor::Orange
		                                             : FColor::Green;
		const float Duration  = TraceConfig.DebugDrawDuration;
		const FQuat Rotation  = Transform.GetRotation();

		switch (TraceConfig.Shape)
		{
		case EYSTraceShape::Box:
			DrawDebugBox(World, Start,    TraceConfig.Extent, Rotation, ShapeColor, false, Duration);
			if (!Start.Equals(Location))
				DrawDebugBox(World, Location, TraceConfig.Extent, Rotation, ShapeColor, false, Duration);
			DrawDebugLine(World, Start, Location, ShapeColor, false, Duration, 0, 1.f);
			break;

		case EYSTraceShape::Sphere:
			DrawDebugSphere(World, Start,    TraceConfig.Extent.X, 12, ShapeColor, false, Duration);
			if (!Start.Equals(Location))
				DrawDebugSphere(World, Location, TraceConfig.Extent.X, 12, ShapeColor, false, Duration);
			DrawDebugLine(World, Start, Location, ShapeColor, false, Duration, 0, 1.f);
			break;

		case EYSTraceShape::Capsule:
			DrawDebugCapsule(World, Start,    TraceConfig.Extent.Y, TraceConfig.Extent.X, Rotation, ShapeColor, false, Duration);
			if (!Start.Equals(Location))
				DrawDebugCapsule(World, Location, TraceConfig.Extent.Y, TraceConfig.Extent.X, Rotation, ShapeColor, false, Duration);
			DrawDebugLine(World, Start, Location, ShapeColor, false, Duration, 0, 1.f);
			break;

		case EYSTraceShape::Line:
			DrawDebugLine(World, Location, LineEnd, ShapeColor, false, Duration, 0, 2.f);
			break;
		}

		for (const FHitResult& Hit : ValidHits)
		{
			DrawDebugSphere(World, Hit.ImpactPoint, 5.f, 8, FColor::Yellow, false, FMath::Max(Duration, 0.1f));
		}
	}
#endif

	// 막은 것도 맞힌 수에 든다. 투사체는 방패에 막혀 사라진다.
	for (int32 Index = 0; Index < BlockedCount; ++Index)
	{
		if (DecreaseHitProcessCount())
		{
			_End();
			return;
		}
	}

	if (ValidHits.Num() > 0)
	{
		_ProcessValidHit(ValidHits);
	}
}

void UYSTraceObject::_ProcessValidHit(const TArray<FHitResult>& InProcessedHits)
{
	if (!IsValid(Instigator))
		return;

	TArray<FHitResult> ValidHits;
	bool bDepleted = false;

	for (const FHitResult& HitResult : InProcessedHits)
	{
		AActor* HitActor = HitResult.GetActor();
		if (!IsValid(HitActor))
			continue;

		// 연속 히트가 저스트 창 안에서 HitTimeCheck 마다 GE 를 다시 걸지 않게 대상별 기록을 넘긴다.
		if (!UYSBlueprintFunctionLibrary::ApplyHitToTarget(OwnerActor, Instigator, HitActor, TraceConfig.DamageRow, EffectScale * HitPayload.DamageScale,
			HitResult, EffectRotation, &JustAvoidGrantedActors, HitTraits, &HitPayload.Effects))
			continue;

		ValidHits.Add(HitResult);
		
		if ( DecreaseHitProcessCount() )
		{
			bDepleted = true;
			break;
		}
	}

	// 임팩트는 이번 판정 1회에 한 번. 대상 루프 안에서 걸면 맞은 수만큼 겹친다.
	if ( ValidHits.Num() > 0 )
	{
		TArray<AActor*> HitActors;
		FVector HitPointSum = FVector::ZeroVector;

		for ( const FHitResult& ValidHit : ValidHits )
		{
			HitActors.AddUnique(ValidHit.GetActor());
			HitPointSum += ValidHit.ImpactPoint;
		}

		UYSBlueprintFunctionLibrary::PlayHitImpact(Instigator, HitActors, TraceConfig.DamageRow, HitPointSum / ValidHits.Num());
	}

	// 끝 방송은 '맞혔다' 뒤에. 먼저 하면 태스크가 EndTask 돼 마지막 타격이 어빌리티에 닿지 못한다.
	if ( ValidHits.Num() > 0 )
	{
		if ( const TSharedPtr<FYSAbilityHitContext> PinnedHitContext = HitContext.Pin() )
		{
			PinnedHitContext->ReportHit(this, ValidHits);
		}
	}

	if ( bDepleted )
	{
		_End();
	}
}
