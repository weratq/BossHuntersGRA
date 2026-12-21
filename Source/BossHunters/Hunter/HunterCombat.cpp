#include "Hunter/HunterCombat.h"
#include "Ability/BasePlayerAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "NativeGameplayTags.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace Hunter
{
    UE_DEFINE_GAMEPLAY_TAG_STATIC(BoltCD, "Class.Hunter.Cooldown.Bolt");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(MarkCD, "Class.Hunter.Cooldown.Mark");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(BindingCD, "Class.Hunter.Cooldown.Binding");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(RiftCD, "Class.Hunter.Cooldown.Rift");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(ResonanceCD, "Class.Hunter.Cooldown.Resonance");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Resonating, "Class.Hunter.Resonating");
    constexpr float ResonanceSeconds = 6.f;
    UE_DEFINE_GAMEPLAY_TAG_STATIC(GlobalCD, "Class.Hunter.Cooldown.Global");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Mark, "Class.Hunter.Mark");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Slow, "Class.Hunter.Slow");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Immune, "Class.Hunter.SlowImmune");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Amount, "Data.Hunter.Amount");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Physical, "Damage.Type.Physical");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Magical, "Damage.Type.Magical");

    struct FShot
    {
        TSubclassOf<UHunterAbility> Ability;
        FGameplayTagContainer Tags;
        float Mana, Cooldown, Speed, Range, PhysicalDamage, MagicDamage, MarkBonus;
    };

    const FShot& Get(EHunterShot Type)
    {
        static const FShot Shots[] = {
            {UHunterRuneBolt::StaticClass(), FGameplayTagContainer(BoltCD), 0, .75f, 3500, 3000, 11, 0, 5},
            {UHunterMagicMark::StaticClass(), FGameplayTagContainer(MarkCD), 20, 10, 3200, 3000, 0, 8, 0},
            {UHunterBindingShot::StaticClass(), FGameplayTagContainer(BindingCD), 25, 9, 3000, 2800, 12, 0, 0},
            {UHunterRiftArrow::StaticClass(), FGameplayTagContainer(RiftCD), 50, 35, 4000, 4000, 16, 14, 10},
            {UHunterResonance::StaticClass(), FGameplayTagContainer(ResonanceCD), 20, 15, 0, 0, 0, 0, 0}
        };
        return Shots[FMath::Min<int32>(static_cast<uint8>(Type), 4)];
    }

    using FStats = UBasePlayerAttributeSet;
    UAbilitySystemComponent* ASC(AActor* Actor)
    {
        return IsValid(Actor) ? UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Actor) : nullptr;
    }

    const FStats* Living(UAbilitySystemComponent* System)
    {
        const FStats* Stats = IsValid(System) ? System->GetSet<FStats>() : nullptr;
        return Stats && Stats->GetHealth() > 0 ? Stats : nullptr;
    }

    FGameplayEffectModifierMagnitude ByCaller()
    {
        FSetByCallerFloat Caller;
        Caller.DataTag = Amount;
        return FGameplayEffectModifierMagnitude(Caller);
    }

    template<class T>
    void Apply(UAbilitySystemComponent* From, UAbilitySystemComponent* To, float Value,
        const FGameplayTagContainer& Tags = {}, float Phys = 0, float Magic = 0)
    {
        FGameplayEffectSpecHandle Spec = From->MakeOutgoingSpec(T::StaticClass(), 1, From->MakeEffectContext());
        if (!Spec.IsValid()) return;
        Spec.Data->SetSetByCallerMagnitude(Amount, Value);
        Spec.Data->DynamicGrantedTags.AppendTags(Tags);
        if (Phys > 0) Spec.Data->AddDynamicAssetTag(Physical);
        if (Magic > 0) Spec.Data->AddDynamicAssetTag(Magical);
        const auto ActiveHandle = From->ApplyGameplayEffectSpecToTarget(*Spec.Data, To);
        if constexpr (std::is_same_v<T, UHunterMarkEffect> || std::is_same_v<T, UHunterSlowEffect>)
        {
            if (auto* Removed = To->OnGameplayEffectRemoved_InfoDelegate(ActiveHandle))
            {
                auto& Health = To->GetGameplayAttributeValueChangeDelegate(FStats::GetHealthAttribute());
                const auto Listener = Health.AddWeakLambda(To, [To, ActiveHandle](const FOnAttributeChangeData& Change)
                {
                    if (Change.NewValue <= 0.f) To->RemoveActiveGameplayEffect(ActiveHandle);
                });
                Removed->AddWeakLambda(To, [To, Listener](const FGameplayEffectRemovalInfo&)
                {
                    To->GetGameplayAttributeValueChangeDelegate(FStats::GetHealthAttribute()).Remove(Listener);
                });
            }
        }
    }

    bool OwnMark(UAbilitySystemComponent* From, UAbilitySystemComponent* To)
    {
        FGameplayEffectQuery Query;
        Query.EffectDefinition = UHunterMarkEffect::StaticClass();
        for (auto Handle : To->GetActiveEffects(Query))
        {
            const auto* Active = To->GetActiveGameplayEffect(Handle);
            if (Active && !Active->bIsInhibited &&
                Active->Spec.GetContext().GetOriginalInstigatorAbilitySystemComponent() == From)
                return true;
        }
        return false;
    }
}

UHunterDamageEffect::UHunterDamageEffect()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    auto& Mod = Modifiers.AddDefaulted_GetRef();
    Mod.Attribute = Hunter::FStats::GetDamageAttribute();
    Mod.ModifierOp = EGameplayModOp::Additive;
    Mod.ModifierMagnitude = Hunter::ByCaller();
}

UHunterManaEffect::UHunterManaEffect()
{
    DurationPolicy = EGameplayEffectDurationType::Instant;
    auto& Mod = Modifiers.AddDefaulted_GetRef();
    Mod.Attribute = Hunter::FStats::GetManaAttribute();
    Mod.ModifierOp = EGameplayModOp::Additive;
    Mod.ModifierMagnitude = Hunter::ByCaller();
}

UHunterCooldownEffect::UHunterCooldownEffect()
{
    DurationPolicy = EGameplayEffectDurationType::HasDuration;
    DurationMagnitude = Hunter::ByCaller();
}

UHunterMarkEffect::UHunterMarkEffect()
{
    DurationPolicy = EGameplayEffectDurationType::HasDuration;
    DurationMagnitude = FScalableFloat(6.f);
    PRAGMA_DISABLE_DEPRECATION_WARNINGS
    StackingType = EGameplayEffectStackingType::AggregateBySource;
    PRAGMA_ENABLE_DEPRECATION_WARNINGS
    StackLimitCount = 1;
    StackDurationRefreshPolicy = EGameplayEffectStackingDurationPolicy::RefreshOnSuccessfulApplication;
}

UHunterSlowEffect::UHunterSlowEffect()
{
    DurationPolicy = EGameplayEffectDurationType::HasDuration;
    DurationMagnitude = FScalableFloat(2.f);
    PRAGMA_DISABLE_DEPRECATION_WARNINGS
    StackingType = EGameplayEffectStackingType::AggregateByTarget;
    PRAGMA_ENABLE_DEPRECATION_WARNINGS
    StackLimitCount = 1;
    StackDurationRefreshPolicy = EGameplayEffectStackingDurationPolicy::RefreshOnSuccessfulApplication;
    auto& Mod = Modifiers.AddDefaulted_GetRef();
    Mod.Attribute = Hunter::FStats::GetMovementSpeedAttribute();
    Mod.ModifierOp = EGameplayModOp::MultiplyAdditive;
    Mod.ModifierMagnitude = FScalableFloat(.7f);
}

UHunterCombatComponent::UHunterCombatComponent()
{
    SetIsReplicatedByDefault(true);
    ProjectileClass = AHunterProjectile::StaticClass();
}

void UHunterCombatComponent::BeginPlay()
{
    Super::BeginPlay();
    if (GetOwner()->HasAuthority())
    {
        UpdateBinding();
        auto& Timers = GetWorld()->GetTimerManager();
        Timers.SetTimer(BindingTimer, this, &UHunterCombatComponent::UpdateBinding, .25f, true);
        Timers.SetTimer(RegenTimer, this, &UHunterCombatComponent::RegenMana, 1.f, true);
    }
}

void UHunterCombatComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorld()->GetTimerManager().ClearTimer(BindingTimer);
    GetWorld()->GetTimerManager().ClearTimer(RegenTimer);
    ReleaseAbilities();
    Super::EndPlay(Reason);
}

void UHunterCombatComponent::ReleaseAbilities()
{
    if (auto* System = BoundASC.Get())
        for (auto Handle : Granted) System->ClearAbility(Handle);
    Granted.Reset();
    BoundASC.Reset();
}

void UHunterCombatComponent::UpdateBinding()
{
    auto* System = Hunter::ASC(GetOwner());
    if (System && System->GetAvatarActor() != GetOwner()) System = nullptr;
    if (BoundASC.Get() == System) return;
    ReleaseAbilities();
    if (!System) return;
    BoundASC = System;
    for (EHunterShot Type : {EHunterShot::RuneBolt, EHunterShot::MagicMark,
        EHunterShot::BindingShot, EHunterShot::RiftArrow, EHunterShot::Resonance})
    {
        Granted.Add(System->GiveAbility(FGameplayAbilitySpec(Hunter::Get(Type).Ability, 1, INDEX_NONE, this)));
    }
    if (const auto* Stats = System->GetSet<Hunter::FStats>())
    {
        if (Stats->GetMana() < Stats->GetMaxMana())
            Hunter::Apply<UHunterManaEffect>(System, System, Stats->GetMaxMana() - Stats->GetMana());
    }
}

void UHunterCombatComponent::RegenMana()
{
    auto* System = BoundASC.Get();
    if (const auto* Stats = Hunter::Living(System))
    {
        const float Missing = Stats->GetMaxMana() - Stats->GetMana();
        if (Missing > 0 && System->GetAvatarActor() == GetOwner())
            Hunter::Apply<UHunterManaEffect>(System, System, FMath::Min(5.f, Missing));
    }
}

bool UHunterCombatComponent::FireHunterShot(EHunterShot Shot)
{
    auto* Pawn = Cast<APawn>(GetOwner());
    auto* System = Hunter::ASC(Pawn);
    if (!Pawn || !Pawn->IsLocallyControlled() || !System || System->GetAvatarActor() != Pawn)
        return false;
    
    const auto Class = Hunter::Get(Shot).Ability;
    FGameplayAbilitySpecHandle Selected;
    for (const auto& Spec : System->GetActivatableAbilities())
    {
        if (Spec.SourceObject.Get() == this && Spec.Ability && Spec.Ability->GetClass() == Class.Get())
        {
            Selected = Spec.Handle;
            break;
        }
    }
    return Selected.IsValid() && System->TryActivateAbility(Selected, true);
}

void UHunterCombatComponent::GetHunterShotInfo(EHunterShot Shot, float& ManaCost, float& Cooldown, float& Remaining) const
{
    const auto& Data = Hunter::Get(Shot);
    ManaCost = Data.Mana;
    Cooldown = Data.Cooldown;
    Remaining = 0;
    if (auto* System = Hunter::ASC(GetOwner()))
    {
        auto Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Data.Tags);
        for (float Time : System->GetActiveEffectsTimeRemaining(Query))
            Remaining = FMath::Max(Remaining, Time);
    }
}

void UHunterCombatComponent::ShowShot_Implementation(EHunterShot Shot)
{
    if (GetNetMode() != NM_DedicatedServer) OnHunterFired.Broadcast(Shot);
}

void UHunterCombatComponent::ShowImpact_Implementation(EHunterShot Shot, FVector_NetQuantize Point,
    FVector_NetQuantizeNormal Normal)
{
    if (GetNetMode() != NM_DedicatedServer) OnHunterImpact.Broadcast(Shot, Point, Normal);
}

UHunterAbility::UHunterAbility()
{
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

const FGameplayTagContainer* UHunterAbility::GetCooldownTags() const
{
    return &Hunter::Get(Shot).Tags;
}

bool UHunterAbility::CheckCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
    FGameplayTagContainer* FailureTags) const
{
    auto* System = Info ? Info->AbilitySystemComponent.Get() : nullptr;
    const auto* Stats = Hunter::Living(System);
    static const auto Frozen = FGameplayTag::RequestGameplayTag(TEXT("Class.Mage.Frozen"), false);
    return Stats && Stats->GetMana() >= Hunter::Get(Shot).Mana &&
        !System->HasMatchingGameplayTag(Hunter::GlobalCD) &&
        !(Frozen.IsValid() && System->HasMatchingGameplayTag(Frozen));
}

void UHunterAbility::ApplyCost(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
    FGameplayAbilityActivationInfo Activation) const
{
    auto* System = Info->AbilitySystemComponent.Get();
    const float Cost = Hunter::Get(Shot).Mana;
    if (Cost > 0) Hunter::Apply<UHunterManaEffect>(System, System, -Cost);
}

void UHunterAbility::ApplyCooldown(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
    FGameplayAbilityActivationInfo Activation) const
{
    auto* System = Info->AbilitySystemComponent.Get();
    const auto& Data = Hunter::Get(Shot);
    Hunter::Apply<UHunterCooldownEffect>(System, System, Data.Cooldown, Data.Tags);
    Hunter::Apply<UHunterCooldownEffect>(System, System, .35f, FGameplayTagContainer(Hunter::GlobalCD));
}

void UHunterAbility::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
    FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
    auto* Pawn = Cast<ACharacter>(Info->AvatarActor.Get());
    auto* Combat = Pawn ? Pawn->FindComponentByClass<UHunterCombatComponent>() : nullptr;
    if (!Combat || !Pawn->HasAuthority() || !Pawn->GetController() || (Shot != EHunterShot::Resonance && !Combat->ProjectileClass) ||
        GetSourceObject(Handle, Info) != Combat)
    {
        EndAbility(Handle, Info, Activation, true, true);
        return;
    }
    
    if (Shot == EHunterShot::Resonance)
    {
        const bool bCommitted = CommitAbility(Handle, Info, Activation);
        if (bCommitted)
        {
            auto* System = Info->AbilitySystemComponent.Get();
            Hunter::Apply<UHunterCooldownEffect>(System, System, Hunter::ResonanceSeconds,
                FGameplayTagContainer(Hunter::Resonating));
        }
        EndAbility(Handle, Info, Activation, true, !bCommitted);
        return;
    }

    const FVector Eye = Pawn->GetPawnViewLocation();
    const FRotator Aim = Pawn->GetController()->GetControlRotation();
    const FVector Forward = Aim.Vector();
    FVector Sight = Eye;
    if (const auto* Camera = Pawn->FindComponentByClass<UCameraComponent>())
    {
        const FVector Offset = Camera->GetComponentLocation() - Eye;
        Sight += FVector::VectorPlaneProject(Offset, Forward);
    }
    FVector Goal = Sight + Forward * Hunter::Get(Shot).Range;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(HunterAim), false, Pawn);
    UWorld* World = Pawn->GetWorld();
    FHitResult Hit;
    if (World->LineTraceSingleByChannel(Hit, Sight, Goal, ECC_Visibility, Params))
        Goal = Hit.ImpactPoint;
        
    if (World->LineTraceSingleByObjectType(Hit, Sight, Goal, FCollisionObjectQueryParams(ECC_Pawn), Params))
        Goal = Hit.ImpactPoint;
    FVector Start = Eye + Forward * 55 + FRotationMatrix(Aim).GetUnitAxis(EAxis::Y) * 18 - FVector(0,0,15);
    if (FVector::DotProduct(Goal - Start, Forward) <= 0 ||
        World->SweepSingleByObjectType(Hit, Eye, Start, FQuat::Identity,
            FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(7), Params) ||
        World->SweepSingleByChannel(Hit, Eye, Start, FQuat::Identity, ECC_Visibility,
            FCollisionShape::MakeSphere(7), Params))
        Start = Eye;
    const FTransform Transform((Goal - Start).GetSafeNormal(UE_SMALL_NUMBER, Forward).Rotation(), Start);
    auto* Bolt = World->SpawnActorDeferred<AHunterProjectile>(Combat->ProjectileClass, Transform,
        Pawn, Pawn, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Bolt || !CommitAbility(Handle, Info, Activation))
    {
        if (Bolt) Bolt->Destroy();
        EndAbility(Handle, Info, Activation, true, true);
        return;
    }
    Bolt->Shot = Shot;
    Bolt->FinishSpawning(Transform);
    Combat->ShowShot(Shot);
    EndAbility(Handle, Info, Activation, true, false);
}

AHunterProjectile::AHunterProjectile()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    bReplicates = true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(40);
    PrimaryActorTick.bCanEverTick = true;
}

void AHunterProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AHunterProjectile, Shot, COND_InitialOnly);
}

void AHunterProjectile::BeginPlay()
{
    Super::BeginPlay();
    SetActorEnableCollision(false);
    SetActorTickEnabled(HasAuthority());
    if (HasAuthority())
    {
        Source = Hunter::ASC(GetInstigator());
        DistanceLeft = Hunter::Get(Shot).Range;
        SetLifeSpan(3);
    }
}

void AHunterProjectile::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!HasAuthority()) return;
    if (!Source.IsValid() || !IsValid(GetInstigator()) || Source->GetAvatarActor() != GetInstigator())
    {
        Destroy();
        return;
    }

    const float Step = FMath::Min(DistanceLeft, DeltaSeconds * Hunter::Get(Shot).Speed);
    const FVector Start = GetActorLocation();
    const FVector End = Start + GetActorForwardVector() * Step;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(HunterFlight), false, GetInstigator());
    Params.AddIgnoredActor(this);
    FHitResult Hit;
    const auto Shape = FCollisionShape::MakeSphere(7);
    const bool bBlocked = GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity,
        ECC_Visibility, Shape, Params);
    FHitResult PawnHit;
    const bool bPawn = GetWorld()->SweepSingleByObjectType(PawnHit, Start, End, FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn), Shape, Params);
    if (bPawn && (!bBlocked || PawnHit.Time < Hit.Time)) Hit = PawnHit;
    if (bBlocked || bPawn)
    {
        Impact(Hit);
        Destroy();
        return;
    }
    SetActorLocation(End);
    DistanceLeft -= Step;
    if (DistanceLeft <= 0) Destroy();
}

void AHunterProjectile::Impact(const FHitResult& Hit)
{
    auto* From = Source.Get();
    auto* Shooter = GetInstigator();
    auto* Primary = Hit.GetActor();
    if (auto* Combat = Shooter->FindComponentByClass<UHunterCombatComponent>())
        Combat->ShowImpact(Shot, Hit.ImpactPoint, Hit.ImpactNormal);

    auto TargetSystem = [From, Shooter](AActor* Actor) -> UAbilitySystemComponent*
    {
        if (!IsValid(Actor) || !Actor->IsA<APawn>() || Actor == Shooter ||
            Actor->IsOwnedBy(Shooter) || Actor->GetInstigator() == Shooter) return nullptr;
        auto* System = Hunter::ASC(Actor);
        return System != From && Hunter::Living(System) && System->GetAvatarActor() == Actor ? System : nullptr;
    };

    if (auto* To = TargetSystem(Primary))
    {
        const auto& Data = Hunter::Get(Shot);
        const bool bEligible = Shot == EHunterShot::RiftArrow || From->HasMatchingGameplayTag(Hunter::Resonating);
        const float Magic = Data.MagicDamage +
            (bEligible && Data.MarkBonus > 0 && Hunter::OwnMark(From, To) ? Data.MarkBonus : 0.f);
        Hunter::Apply<UHunterDamageEffect>(From, To, Data.PhysicalDamage + Magic, {}, Data.PhysicalDamage, Magic);
        if (TargetSystem(Primary))
        {
            if (Shot == EHunterShot::MagicMark)
                Hunter::Apply<UHunterMarkEffect>(From, To, 0, FGameplayTagContainer(Hunter::Mark));
            if (Shot == EHunterShot::BindingShot && !To->HasMatchingGameplayTag(Hunter::Immune))
                Hunter::Apply<UHunterSlowEffect>(From, To, 0, FGameplayTagContainer(Hunter::Slow));
        }
    }

    if (Shot != EHunterShot::RiftArrow || !Source.IsValid()) return;
    const FVector Center = Hit.Location;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(HunterSplash), false, Shooter);
    if (IsValid(Primary) && Primary->IsA<APawn>()) Params.AddIgnoredActor(Primary);
    TArray<FOverlapResult> Hits;
    GetWorld()->OverlapMultiByObjectType(Hits, Center, FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(350), Params);
    TSet<UAbilitySystemComponent*> Seen;
    for (const auto& Result : Hits)
    {
        auto* Actor = Result.GetActor();
        auto* To = TargetSystem(Actor);
        if (!To || Actor == Primary || Seen.Contains(To)) continue;
        FHitResult Block;
        if (GetWorld()->LineTraceSingleByChannel(Block, Center, Actor->GetActorLocation(), ECC_Visibility, Params)
            && Block.GetActor() != Actor) continue;
        Seen.Add(To);
        Hunter::Apply<UHunterDamageEffect>(From, To, 15, {}, 0, 15);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AI/BHBaseAiChar.h"
#include "Player/PlayerStateBase.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHunterCombatTest, "BossHunters.Hunter.Combat",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHunterCombatTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Base PlayerState ASC replicates without Hunter overrides"),
        GetDefault<APlayerStateBase>()->AbilitySystemComponent->GetIsReplicated());
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World)) return false;
    auto Spawn = [World](double X)
    {
        auto* Pawn = World->SpawnActor<ABHBaseAiChar>(FVector(X,0,0), FRotator::ZeroRotator);
        auto* System = Hunter::ASC(Pawn);
        if (System)
        {
            System->InitAbilityActorInfo(Pawn, Pawn);
            System->InitStats(Hunter::FStats::StaticClass(), nullptr);
        }
        return System;
    };
    auto* A = Spawn(0);
    auto* B = Spawn(500);
    auto* Target = Spawn(1000);
    const auto* Stats = Hunter::Living(Target);
    if (A && B && Stats)
    {
        Hunter::Apply<UHunterMarkEffect>(A, Target, 0, FGameplayTagContainer(Hunter::Mark));
        TestTrue(TEXT("Own mark"), Hunter::OwnMark(A, Target));
        TestFalse(TEXT("Foreign mark"), Hunter::OwnMark(B, Target));
        Hunter::Apply<UHunterMarkEffect>(B, Target, 0, FGameplayTagContainer(Hunter::Mark));
        TestTrue(TEXT("Independent marks"), Hunter::OwnMark(A, Target) && Hunter::OwnMark(B, Target));
        Hunter::Apply<UHunterSlowEffect>(A, Target, 0, FGameplayTagContainer(Hunter::Slow));
        Hunter::Apply<UHunterSlowEffect>(B, Target, 0, FGameplayTagContainer(Hunter::Slow));
        TestEqual(TEXT("Slow does not stack"), Stats->GetMovementSpeed(), 420.f, .01f);
        Hunter::Apply<UHunterDamageEffect>(A, Target, 16);
        TestEqual(TEXT("Damage processed once"), Stats->GetHealth(), 84.f);
        Hunter::Apply<UHunterManaEffect>(Target, Target, -20);
        TestEqual(TEXT("Mana cost"), Stats->GetMana(), 80.f);
        const auto& Data = Hunter::Get(EHunterShot::RiftArrow);
        Hunter::Apply<UHunterCooldownEffect>(Target, Target, Data.Cooldown, Data.Tags);
        TestTrue(TEXT("Cooldown applied"), Target->HasAllMatchingGameplayTags(Data.Tags));
        Hunter::Apply<UHunterDamageEffect>(A, Target, 100);
        TestFalse(TEXT("No marks after death"), Target->HasMatchingGameplayTag(Hunter::Mark));
        TestEqual(TEXT("No slow after death"), Stats->GetMovementSpeed(), 600.f);
        TestTrue(TEXT("Cooldown survives death"), Target->HasMatchingGameplayTag(Hunter::RiftCD));
        
        auto Shoot = [World, A](EHunterShot Type)
        {
            FActorSpawnParameters Params;
            Params.Instigator = Cast<APawn>(A->GetAvatarActor());
            auto* Bolt = World->SpawnActor<AHunterProjectile>(FVector(75,0,0), FRotator::ZeroRotator, Params);
            Bolt->Shot = Type;
            Bolt->DispatchBeginPlay();
            Bolt->Tick(.2f);
        };
        const auto* Other = B->GetSet<Hunter::FStats>();
        Shoot(EHunterShot::MagicMark);
        TestTrue(TEXT("Mark projectile hit"), Hunter::OwnMark(A, B));
        Shoot(EHunterShot::RuneBolt);
        TestEqual(TEXT("Mark alone grants no bolt bonus"), Other->GetHealth(), 81.f);
        Hunter::Apply<UHunterCooldownEffect>(A, A, Hunter::ResonanceSeconds, FGameplayTagContainer(Hunter::Resonating));
        Shoot(EHunterShot::RuneBolt);
        TestEqual(TEXT("Active resonance adds five damage"), Other->GetHealth(), 65.f);
        A->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Hunter::Resonating));
        Shoot(EHunterShot::BindingShot);
        TestEqual(TEXT("Binding projectile slows"), Other->GetMovementSpeed(), 420.f, .01f);
        Shoot(EHunterShot::RiftArrow);
        TestEqual(TEXT("Primary receives no splash"), Other->GetHealth(), 13.f);
        
        auto* Pawn = A->GetAvatarActor();
        const auto External = A->GiveAbility(FGameplayAbilitySpec(UHunterRuneBolt::StaticClass(), 1, INDEX_NONE, Pawn));
        auto* Combat = NewObject<UHunterCombatComponent>(Pawn);
        Combat->RegisterComponent();
        Pawn->DispatchBeginPlay();
        TestEqual(TEXT("Component grants exactly five abilities"), A->GetActivatableAbilities().Num(), 6);
        Combat->DestroyComponent();
        TestEqual(TEXT("Only external grant remains"), A->GetActivatableAbilities().Num(), 1);
        TestNotNull(TEXT("External handle preserved"), A->FindAbilitySpecFromHandle(External));
    }
    else AddError(TEXT("Missing test ASC or attributes"));
    World->DestroyWorld(false);
    return true;
}
#endif
