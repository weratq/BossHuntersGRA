// Fill out your copyright notice in the Description page of Project Settings.


#include "PlayerStateBase.h"
#include "AbilitySystemComponent.h"
#include "BHPlayerCharacterBase.h"
#include "Ability/BasePlayerAttributeSet.h"
#include "GameFramework/CharacterMovementComponent.h"


APlayerStateBase::APlayerStateBase()
{
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>("ASC");
	
	BasePlayerAttributeSet = CreateDefaultSubobject<UBasePlayerAttributeSet>("BasePlayerAttributeSet");
}

void APlayerStateBase::BeginPlay()
{
	Super::BeginPlay();
	
	if (AbilitySystemComponent)
	{
		MovementSpeedDeligateHandle = AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(BasePlayerAttributeSet->GetMovementSpeedAttribute()).AddUObject(this, &APlayerStateBase::MovementSpeedChanged);
	}
}

void APlayerStateBase::MovementSpeedChanged(const FOnAttributeChangeData& Data)
{
	float MovementSpeed = Data.NewValue;
	
	ACharacter* Character = Cast<ACharacter>(GetPawn());
	if (Character)
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = MovementSpeed;
	}
}



void APlayerStateBase::OnRep_PlayerName()
{
	Super::OnRep_PlayerName();
	OnPlayerNameDelegate.Broadcast();
}

void APlayerStateBase::SetNickName(FString NickName)
{
	SetPlayerName(NickName);
}

