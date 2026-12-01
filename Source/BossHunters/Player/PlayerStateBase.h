// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "AbilitySystemComponent.h"
#include "PlayerStateBase.generated.h"

class UBasePlayerAttributeSet;
/**
 * 
 */
UCLASS()
class BOSSHUNTERS_API APlayerStateBase : public APlayerState
{
	GENERATED_BODY()
	
	APlayerStateBase();
	
public:
	UPROPERTY(BlueprintReadWrite,EditAnywhere)
	UAbilitySystemComponent* AbilitySystemComponent;
	
	UPROPERTY(BlueprintReadWrite,EditAnywhere)
	UBasePlayerAttributeSet* BasePlayerAttributeSet;

protected:
	virtual void BeginPlay() override;

	FDelegateHandle MovementSpeedDeligateHandle;
	
	virtual void MovementSpeedChanged(const FOnAttributeChangeData& Data);
};
