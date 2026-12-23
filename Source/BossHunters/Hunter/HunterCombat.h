#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Components/ActorComponent.h"
#include "GameplayEffect.h"
#include "HunterCombat.generated.h"

UENUM(BlueprintType)
enum class EHunterShot : uint8
{
    RuneBolt, MagicMark, BindingShot, RiftArrow, Resonance
};

UCLASS()
class BOSSHUNTERS_API UHunterDamageEffect : public UGameplayEffect
{
    GENERATED_BODY()
public:
    UHunterDamageEffect();
};

UCLASS()
class BOSSHUNTERS_API UHunterManaEffect : public UGameplayEffect
{
    GENERATED_BODY()
public:
    UHunterManaEffect();
};

UCLASS()
class BOSSHUNTERS_API UHunterCooldownEffect : public UGameplayEffect
{
    GENERATED_BODY()
public:
    UHunterCooldownEffect();
};

UCLASS()
class BOSSHUNTERS_API UHunterMarkEffect : public UGameplayEffect
{
    GENERATED_BODY()
public:
    UHunterMarkEffect();
};

UCLASS()
class BOSSHUNTERS_API UHunterSlowEffect : public UGameplayEffect
{
    GENERATED_BODY()
public:
    UHunterSlowEffect();
};

UCLASS(Abstract)
class BOSSHUNTERS_API UHunterAbility : public UGameplayAbility
{
    GENERATED_BODY()
public:
    UHunterAbility();
    virtual const FGameplayTagContainer* GetCooldownTags() const override;
    virtual bool CheckCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
        FGameplayTagContainer* FailureTags = nullptr) const override;
    virtual void ApplyCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
        FGameplayAbilityActivationInfo Activation) const override;
    virtual void ApplyCooldown(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
        FGameplayAbilityActivationInfo Activation) const override;
    virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
        FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event) override;
protected:
    EHunterShot Shot = EHunterShot::RuneBolt;
};

UCLASS()
class BOSSHUNTERS_API UHunterRuneBolt : public UHunterAbility
{
    GENERATED_BODY()
};

UCLASS()
class BOSSHUNTERS_API UHunterMagicMark : public UHunterAbility
{
    GENERATED_BODY()
public:
    UHunterMagicMark() { Shot = EHunterShot::MagicMark; }
};

UCLASS()
class BOSSHUNTERS_API UHunterBindingShot : public UHunterAbility
{
    GENERATED_BODY()
public:
    UHunterBindingShot() { Shot = EHunterShot::BindingShot; }
};

UCLASS()
class BOSSHUNTERS_API UHunterResonance : public UHunterAbility
{
    GENERATED_BODY()
public:
    UHunterResonance() { Shot = EHunterShot::Resonance; }
};

UCLASS()
class BOSSHUNTERS_API UHunterRiftArrow : public UHunterAbility
{
    GENERATED_BODY()
public:
    UHunterRiftArrow() { Shot = EHunterShot::RiftArrow; }
};

UCLASS(Blueprintable)
class BOSSHUNTERS_API AHunterProjectile : public AActor
{
    GENERATED_BODY()
public:
    AHunterProjectile();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UPROPERTY(Replicated, BlueprintReadOnly, Category="Hunter")
    EHunterShot Shot = EHunterShot::RuneBolt;
private:
    float DistanceLeft = 0;
    TWeakObjectPtr<UAbilitySystemComponent> Source;
    void Impact(const FHitResult& Hit);
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHunterFired, EHunterShot, Shot);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FHunterImpact, EHunterShot, Shot, FVector, Point, FVector, Normal);

UCLASS(ClassGroup=(Hunter), meta=(BlueprintSpawnableComponent))
class BOSSHUNTERS_API UHunterCombatComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UHunterCombatComponent();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    UPROPERTY(EditDefaultsOnly, Category="Hunter")
    TSubclassOf<AHunterProjectile> ProjectileClass;

    UPROPERTY(BlueprintAssignable, Category="Hunter")
    FHunterFired OnHunterFired;
    UPROPERTY(BlueprintAssignable, Category="Hunter")
    FHunterImpact OnHunterImpact;

    UFUNCTION(BlueprintCallable, Category="Hunter")
    bool FireHunterShot(EHunterShot Shot);
    UFUNCTION(BlueprintPure, Category="Hunter")
    void GetHunterShotInfo(EHunterShot Shot, float& ManaCost, float& Cooldown, float& Remaining) const;

    UFUNCTION(NetMulticast, Unreliable)
    void ShowShot(EHunterShot Shot);
    UFUNCTION(NetMulticast, Unreliable)
    void ShowImpact(EHunterShot Shot, FVector_NetQuantize Point, FVector_NetQuantizeNormal Normal);
private:
    TWeakObjectPtr<UAbilitySystemComponent> BoundASC;
    TArray<FGameplayAbilitySpecHandle> Granted;
    FTimerHandle BindingTimer;
    FTimerHandle RegenTimer;
    void UpdateBinding();
    void ReleaseAbilities();
    void RegenMana();
};
