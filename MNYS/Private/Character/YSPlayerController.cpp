// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/YSPlayerController.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "YSDeveloperSettings.h"
#include "Character/Components/YSCameraManageComponent.h"
#include "Character/Components/YSCombatTargetComponent.h"
#include "Character/Components/YSTargetingComponent.h"
#include "Character/Components/YSTargetingComponent.h"
#include "Engine/DataTable.h"
#include "Camera/PlayerCameraManager.h"
#include "Interface/YSInteractableObject.h"
#include "Interaction/YSInteractionCondition.h"
#include "Subsystem/YSMetaSubsystem.h"
#include "TimerManager.h"
#include "UI/YSCombatHUDComponent.h"
#include "UI/YSCombatHUDWidget.h"
#include "UI/YSPopupWidget.h"

class UEnhancedInputLocalPlayerSubsystem;

AYSPlayerController::AYSPlayerController(const FObjectInitializer& ObjectInitializer)
{
	LockOnComponent = CreateDefaultSubobject<UYSCameraManageComponent>(TEXT("LockOnComponent"));
	TargetingComponent = CreateDefaultSubobject<UYSTargetingComponent>(TEXT("TargetingComponent"));
	CombatTargetComponent = CreateDefaultSubobject<UYSCombatTargetComponent>(TEXT("CombatTargetComponent"));
	CombatHUDComponent = CreateDefaultSubobject<UYSCombatHUDComponent>(TEXT("CombatHUDComponent"));
}

void AYSPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(UIInputMappingContext, 0);
	}

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);

	if ( EnhancedInput != nullptr && InteractAction != nullptr )
	{
		EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &ThisClass::Interact);
	}

	for ( const TPair<TObjectPtr<UInputAction>, TSubclassOf<UYSPopupWidget>>& Pair : PopupActions )
	{
		const UInputAction* Action = Pair.Key;

		if ( EnhancedInput != nullptr && Action != nullptr )
		{
			EnhancedInput->BindAction(Action, ETriggerEvent::Started, this, &ThisClass::OpenPopup, Pair.Value, Action);
		}
	}
}

void AYSPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	UpdateInteractPrompt();
}

namespace YSInteract
{
	/** 로그에 적을 대상의 액터. 컴포넌트면 그 주인이다. */
	const AActor* GetActor(const UObject* Object)
	{
		const AActor* Actor = Cast<AActor>(Object);
		return Actor ? Actor : Object ? Object->GetTypedOuter<AActor>() : nullptr;
	}
}

void AYSPlayerController::Interact()
{
	TArray<TScriptInterface<IYSInteractableObject>> Targets;
	GetInteractTargets(Targets);

	if ( Targets.IsEmpty() )
	{
		return;
	}

	Targets[0]->Interact(*this);
}

void AYSPlayerController::GetInteractTargets(TArray<TScriptInterface<IYSInteractableObject>>& OutTargets) const
{
	const APawn* ControlledPawn = GetPawn();

	if ( ControlledPawn == nullptr )
	{
		return;
	}

	TArray<UPrimitiveComponent*> Overlaps;
	ControlledPawn->GetOverlappingComponents(Overlaps);

	for ( UPrimitiveComponent* Overlap : Overlaps )
	{
		if ( IsValid(Overlap) && Overlap->Implements<UYSInteractableObject>() )
		{
			OutTargets.Add(TScriptInterface<IYSInteractableObject>(Overlap));
		}
	}

	const FVector PawnLocation = ControlledPawn->GetActorLocation();

	OutTargets.Sort([&PawnLocation](const TScriptInterface<IYSInteractableObject>& A, const TScriptInterface<IYSInteractableObject>& B)
	{
		return FVector::DistSquared(PawnLocation, A->GetInteractLocation()) < FVector::DistSquared(PawnLocation, B->GetInteractLocation());
	});
}

void AYSPlayerController::UpdateInteractPrompt()
{
	TArray<TScriptInterface<IYSInteractableObject>> Targets;
	GetInteractTargets(Targets);

	const UObject* Target = Targets.IsEmpty() ? nullptr : Targets[0].GetObject();
	const FText Prompt = Target ? Targets[0]->GetPrompt(*this) : FText::GetEmpty();
	FText Key;

	const UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());

	if ( Target != nullptr && Subsystem != nullptr && InteractAction != nullptr )
	{
		const TArray<FKey> Keys = Subsystem->QueryKeysMappedToAction(InteractAction);
		Key = Keys.IsEmpty() ? FText::GetEmpty() : Keys[0].GetDisplayName(false);
	}

	if ( Target == ShownPromptTarget.Get() && Prompt.EqualTo(ShownPrompt) && Key.EqualTo(ShownPromptKey) )
	{
		return;
	}

	ShownPromptTarget = Target;
	ShownPrompt = Prompt;
	ShownPromptKey = Key;

	UE_LOG(LogTemp, Log, TEXT("[Interaction] 안내 %s : [%s] %s"), *GetNameSafe(YSInteract::GetActor(Target)), *Key.ToString(), *Prompt.ToString());

	UYSCombatHUDWidget* HUDWidget = CombatHUDComponent ? CombatHUDComponent->GetHUDWidget() : nullptr;

	if ( IsValid(HUDWidget) )
	{
		HUDWidget->SetInteractPrompt(Key, Prompt);
	}
}

bool AYSPlayerController::CanAddToSortieRoster(FName CharacterRow) const
{
	const UYSDeveloperSettings* Settings = GetDefault<UYSDeveloperSettings>();
	const UDataTable* Table = Settings->GetCharacterTable();
	const UYSMetaSubsystem* Meta = GetGameInstance() ? GetGameInstance()->GetSubsystem<UYSMetaSubsystem>() : nullptr;

	return Table != nullptr && Table->FindRow<FYSCharacterInfo>(CharacterRow, TEXT("SortieRoster"), false) != nullptr
		&& Meta != nullptr && Meta->IsUnlocked(CharacterRow)
		&& SortieRoster.Contains(CharacterRow) == false
		&& SortieRoster.Num() < Settings->MaxSortieRosterSize;
}

void AYSPlayerController::ToggleSortieRosterMember(FName CharacterRow)
{
	if ( SortieRoster.Remove(CharacterRow) > 0 )
	{
		UE_LOG(LogTemp, Log, TEXT("[Roster] %s 뺌. 편성 %d명"), *CharacterRow.ToString(), SortieRoster.Num());
		return;
	}

	if ( CanAddToSortieRoster(CharacterRow) == false )
	{
		UE_LOG(LogTemp, Warning, TEXT("[Roster] %s 을 편성에 넣지 못한다. 표 · 해금 · 상한을 본다."), *CharacterRow.ToString());
		return;
	}

	SortieRoster.Add(CharacterRow);
	UE_LOG(LogTemp, Log, TEXT("[Roster] %s 넣음. 편성 %d명"), *CharacterRow.ToString(), SortieRoster.Num());
}

void AYSPlayerController::AddYawInput(float Val)
{
	/* 컨트롤 로테이션 관련해서 문제가 좀 있을 수 있음 ( 락온 자체가 조금 느낌이 쎄 하단 말이지 )
	if ( IsValid(LockOnComponent) && IsValid(LockOnComponent->GetCurrentTarget()))
	{
		if ( Val <= LockOnBreakThreshold )
		{
			return;
		}
	}
	*/
	
	
	Super::AddYawInput(Val);
}

void AYSPlayerController::OpenPopup(TSubclassOf<UYSPopupWidget> PopupClass, const UInputAction* OpenAction)
{
	if ( CombatHUDComponent == nullptr || PopupClass == nullptr )
	{
		return;
	}

	// 조건은 클래스 기본값에서 읽는다. 막히면 팝업을 만들지 않는다.
	if ( const FYSInteractionCondition* Unmet = PopupClass.GetDefaultObject()->FindUnmetOpenCondition(*this) )
	{
		UE_LOG(LogTemp, Log, TEXT("[Popup] %s : 조건 %s 이 거짓이라 열지 않았다."), *GetNameSafe(PopupClass), *Unmet->BlockedPrompt.ToString());
		return;
	}

	CombatHUDComponent->PushPopup(PopupClass, OpenAction);
}

void AYSPlayerController::FadeToViewTarget(AActor* NewTarget, float FadeTime, FSimpleDelegate OnSwitched)
{
	if ( PlayerCameraManager == nullptr )
	{
		return;
	}

	const auto Switch = [this, Target = TWeakObjectPtr<AActor>(NewTarget), FadeTime, OnSwitched]()
	{
		if ( PlayerCameraManager == nullptr )
		{
			return;
		}

		if ( Target.IsValid() )
		{
			SetViewTarget(Target.Get());
			PlayerCameraManager->SetGameCameraCutThisFrame();
		}

		OnSwitched.ExecuteIfBound();
		PlayerCameraManager->StartCameraFade(1.f, 0.f, FadeTime, FLinearColor::Black);
	};

	// 덮는 중에 다시 불리면 앞의 전환을 버리고 지금 밝기에서 이어 덮는다.
	GetWorldTimerManager().ClearTimer(ViewFadeTimerHandle);

	if ( FadeTime <= 0.f )
	{
		Switch();
		return;
	}

	PlayerCameraManager->StartCameraFade(PlayerCameraManager->FadeAmount, 1.f, FadeTime, FLinearColor::Black, false, true);
	GetWorldTimerManager().SetTimer(ViewFadeTimerHandle, FTimerDelegate::CreateWeakLambda(this, Switch), FadeTime, false);
}
