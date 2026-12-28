// Fill out your copyright notice in the Description page of Project Settings.


#include "Interaction/YSInteractableActor.h"

#include "Interaction/YSInteractableComponent.h"

AYSInteractableActor::AYSInteractableActor()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Interactable = CreateDefaultSubobject<UYSInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(RootComponent);
}
