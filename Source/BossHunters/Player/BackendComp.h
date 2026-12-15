// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BackendComp.generated.h"

USTRUCT(BlueprintType)
struct FMyHttpResponce
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite,VisibleAnywhere)
	int ResponceCode = 0;
	UPROPERTY(BlueprintReadWrite,VisibleAnywhere)
	FString Body;
	
	
};


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHttpResponce, FMyHttpResponce, Resp);


UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class BOSSHUNTERS_API UBackendComp : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	UBackendComp();


	UFUNCTION(BlueprintCallable)
	void GetServersStatus();

	UFUNCTION(BlueprintCallable)
	void RegisterServer(FString ServerID, int PlayerCount, int MaxPlayers);

	UPROPERTY(BlueprintAssignable)
	FOnHttpResponce OnSucsess;

protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
};
