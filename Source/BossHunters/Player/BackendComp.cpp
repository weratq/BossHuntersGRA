// Fill out your copyright notice in the Description page of Project Settings.


#include "BackendComp.h"

#include "HttpModule.h"
#include "Backend/GetServerStatusAsync.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"


// Sets default values for this component's properties
UBackendComp::UBackendComp()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}

void UBackendComp::GetServersStatus()
{
	
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(TEXT("95.179.142.246:8000/servers/status"));
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(	TEXT("Accept"),	TEXT("application/json"));
	Request->OnProcessRequestComplete().BindLambda([this](FHttpRequestPtr Request,
	FHttpResponsePtr Response,	bool bWasSuccessful)
	{
		if (!bWasSuccessful || !Response.IsValid())
		{
			UE_LOG(LogTemp,	Error,TEXT("HTTP request failed"));
			return;
		}
		const int32 StatusCode = Response->GetResponseCode();
		const FString ResponseBody = Response->GetContentAsString();
		UE_LOG(	LogTemp,Log,TEXT("Status: %d, Body: %s"),StatusCode,*ResponseBody);
		FMyHttpResponce MyResp;
		MyResp.ResponceCode = Response->GetResponseCode();
		MyResp.Body = Response->GetContentAsString();
		this->OnSucsess.Broadcast(MyResp);
	}
	);
	Request->ProcessRequest();

}

void UBackendComp::RegisterServer(FString ServerID, int PlayerCount, int MaxPlayers)
{
	if(GetOwnerRole() != ROLE_Authority) {return;}

	int lPort = GetWorld()->URL.Port;
	FString Adress = GetWorld()->URL.Host;

	UE_LOG(LogTemp, Warning, TEXT("HOST: %s, PORT: %d"), *Adress, lPort);

	
	/*
	 {
	"server_id": "server-1",
	"ip": "172.20.0.3",
	"port": 7777,
	"player_count": 24,
	"max_players": 100
	}
	*/
	// Создание объекта
	TSharedPtr<FJsonObject> MyJson = MakeShareable(new FJsonObject());
	MyJson->SetStringField(TEXT("server_id"), ServerID);
	MyJson->SetStringField(TEXT("ip"), "95.179.142.246");
	MyJson->SetNumberField(TEXT("port"), lPort);
	MyJson->SetNumberField(TEXT("player_count"), PlayerCount);
	MyJson->SetNumberField(TEXT("max_players"), MaxPlayers);

	
	// Сериализация в строку
	FString MyJsonFString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&MyJsonFString);
	FJsonSerializer::Serialize(MyJson.ToSharedRef(), Writer);
	
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(TEXT("95.179.142.246:8000/servers/register"));
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(	TEXT("Accept"),	TEXT("application/json"));
	Request->SetHeader(TEXT("Content-Type"),TEXT("application/json"));


	Request->SetContentAsString(MyJsonFString);
	
	Request->OnProcessRequestComplete().BindLambda([this](FHttpRequestPtr Request,
	FHttpResponsePtr Response,	bool bWasSuccessful)
	{
		if (!bWasSuccessful || !Response.IsValid())
		{
			UE_LOG(LogTemp,	Error,TEXT("HTTP request failed"));
			return;
		}
		const int32 StatusCode = Response->GetResponseCode();
		const FString ResponseBody = Response->GetContentAsString();
		UE_LOG(	LogTemp,Log,TEXT("Status: %d, Body: %s"),StatusCode,*ResponseBody);
		FMyHttpResponce MyResp;
		MyResp.ResponceCode = Response->GetResponseCode();
		MyResp.Body = Response->GetContentAsString();
		this->OnSucsess.Broadcast(MyResp);
	}
	);
	Request->ProcessRequest();

	
	
}


// Called when the game starts
void UBackendComp::BeginPlay()
{
	Super::BeginPlay();

	// ...
	
}


// Called every frame
void UBackendComp::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

