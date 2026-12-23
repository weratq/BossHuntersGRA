#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Hunter/HunterCombat.h"
#include "HunterPresentation.generated.h"

class UInputMappingContext;
class UNiagaraSystem;
class UNiagaraComponent;
class UCameraComponent;

UCLASS(Abstract, Blueprintable)
class BOSSHUNTERS_API UHunterPanel : public UUserWidget
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintImplementableEvent, Category="Hunter|HUD")
    void RefreshPanel(UHunterCombatComponent* Combat, float Mana);

    UFUNCTION(BlueprintCallable, Category="Hunter|HUD")
    void UpdateSlot(FName SlotId, float Mana, float Cost, float Cooldown, float Remaining);
};

USTRUCT(BlueprintType)
struct FHunterVisual
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hunter")
    TObjectPtr<UAnimMontage> Montage;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hunter")
    TObjectPtr<UNiagaraSystem> Flash;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hunter")
    TObjectPtr<UNiagaraSystem> Hit;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hunter")
    TObjectPtr<USoundBase> Sound;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hunter")
    float Pitch = 1.f;
};

UCLASS(ClassGroup=(Hunter), meta=(BlueprintSpawnableComponent))
class BOSSHUNTERS_API UHunterLoadoutComponent : public UHunterCombatComponent
{
    GENERATED_BODY()
public:
    UHunterLoadoutComponent();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Tick) override;

    UPROPERTY(EditDefaultsOnly, Category="Hunter|Controls")
    TObjectPtr<UInputMappingContext> Controls;
    UPROPERTY(EditDefaultsOnly, Category="Hunter|Controls")
    float AimFOV = 65;
    UPROPERTY(EditDefaultsOnly, Category="Hunter|HUD")
    TSubclassOf<UHunterPanel> PanelClass;
    UPROPERTY(EditDefaultsOnly, Category="Hunter|Art")
    TMap<EHunterShot,FHunterVisual> Visuals;
    UPROPERTY(EditDefaultsOnly, Category="Hunter|Art")
    TObjectPtr<UNiagaraSystem> MarkFX;
    UPROPERTY(EditDefaultsOnly, Category="Hunter|Art")
    TObjectPtr<UNiagaraSystem> SlowFX;

    UFUNCTION(BlueprintCallable, Category="Hunter|Controls")
    void SetTriggerHeld(bool Held);
    UFUNCTION(BlueprintCallable, Category="Hunter|Controls")
    void SetAiming(bool Aiming);
    UFUNCTION(BlueprintCallable, Category="Hunter|Controls")
    void RequestShot(EHunterShot Shot);
    UFUNCTION(BlueprintCallable, Category="Hunter|Art")
    void PlayRecoil(EHunterShot Shot);
    UFUNCTION(BlueprintCallable, Category="Hunter|Art")
    void FlashCrossbow(EHunterShot Shot);
    UFUNCTION(BlueprintCallable, Category="Hunter|Art")
    void PlayImpact(EHunterShot Shot, FVector Point, FVector Normal);

private:
    void SyncLocalPlayer();
    void ResetLocalPlayer();
    bool CanUseInput() const;
    void UpdateStatuses();
    TWeakObjectPtr<APlayerController> LocalPC;
    TWeakObjectPtr<UCameraComponent> Camera;
    UPROPERTY(Transient)
    TObjectPtr<UHunterPanel> Panel;
    TWeakObjectPtr<UUserWidget> OldBar;
    ESlateVisibility OldVisibility = ESlateVisibility::Visible;
    TMap<TWeakObjectPtr<AActor>,TWeakObjectPtr<UNiagaraComponent>> Marks, Slows;
    FTimerHandle SyncTimer;
    float RestFOV = 90;
    double NextScan = 0;
    bool bHeld = false;
    bool bAiming = false;
};
