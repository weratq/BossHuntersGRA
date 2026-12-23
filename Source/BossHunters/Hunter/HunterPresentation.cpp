#include "Hunter/HunterPresentation.h"

#include "Ability/BasePlayerAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Camera/CameraComponent.h"
#include "Components/ChildActorComponent.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

void UHunterPanel::UpdateSlot(FName SlotId, float Mana, float Cost, float Cooldown, float Remaining)
{
    Remaining = FMath::Clamp(Remaining, 0.f, Cooldown);
    auto Find = [this, SlotId](const TCHAR* Suffix)
    {
        return GetWidgetFromName(FName(*(SlotId.ToString() + Suffix)));
    };
    if (auto* Bar = Cast<UProgressBar>(Find(TEXT("_CD"))))
        Bar->SetPercent(FMath::Clamp(Remaining / FMath::Max(Cooldown, .01f), 0.f, 1.f));
    if (auto* Icon = Find(TEXT("_Icon")))
        Icon->SetRenderOpacity(Mana < Cost ? .22f : (Remaining > 0 ? .45f : 1.f));
    if (auto* Count = Cast<UTextBlock>(Find(TEXT("_Time"))))
        Count->SetText(Remaining > 0 && Cooldown >= 1 ? FText::AsNumber(FMath::CeilToInt(Remaining)) : FText::GetEmpty());
    if (auto* Value = Cast<UTextBlock>(Find(TEXT("_Mana"))))
    {
        Value->SetText(Cost > 0 ? FText::AsNumber(FMath::RoundToInt(Cost)) : FText::GetEmpty());
        Value->SetColorAndOpacity(Mana < Cost ? FLinearColor(1,.24f,.19f) : FLinearColor(.36f,.8f,1));
    }
}

UHunterLoadoutComponent::UHunterLoadoutComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UHunterLoadoutComponent::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() != NM_DedicatedServer)
    {
        GetWorld()->GetTimerManager().SetTimer(SyncTimer, this, &UHunterLoadoutComponent::SyncLocalPlayer, .1f, true);
        SyncLocalPlayer();
    }
}

void UHunterLoadoutComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    GetWorld()->GetTimerManager().ClearTimer(SyncTimer);
    ResetLocalPlayer();
    Super::EndPlay(Reason);
}

void UHunterLoadoutComponent::ResetLocalPlayer()
{
    SetComponentTickEnabled(false);
    bHeld = bAiming = false;
    if (Camera.IsValid()) Camera->SetFieldOfView(RestFOV);
    Camera.Reset();
    if (IsValid(Panel)) Panel->RemoveFromParent();
    Panel = nullptr;
    if (OldBar.IsValid()) OldBar->SetVisibility(OldVisibility);
    OldBar.Reset();
    if (auto* PC = LocalPC.Get())
    {
        APawn* Replacement = PC->GetPawn();
        auto* Other = Replacement ? Replacement->FindComponentByClass<UHunterLoadoutComponent>() : nullptr;
        if (!Other || Other == this || Other->Controls != Controls || !Other->LocalPC.IsValid())
            if (auto* Inputs = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
                if (Controls) Inputs->RemoveMappingContext(Controls);
    }
    LocalPC.Reset();
    for (auto* Set : {&Marks, &Slows})
    {
        for (auto& Pair : *Set)
            if (Pair.Value.IsValid()) Pair.Value->DestroyComponent();
        Set->Reset();
    }
}

bool UHunterLoadoutComponent::CanUseInput() const
{
    auto* PC = LocalPC.Get();
    if (!PC || PC->GetPawn() != GetOwner() || PC->ShouldShowMouseCursor()) return false;
    auto* System = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
    auto* Stats = System ? System->GetSet<UBasePlayerAttributeSet>() : nullptr;
    return Stats && Stats->GetHealth() > 0 && System->GetAvatarActor() == GetOwner();
}

void UHunterLoadoutComponent::SyncLocalPlayer()
{
    auto* Pawn = Cast<APawn>(GetOwner());
    auto* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
    if (!PC || !PC->IsLocalController() || PC->GetPawn() != Pawn)
    {
        if (LocalPC.IsValid() || Panel) ResetLocalPlayer();
        return;
    }
    if (PC != LocalPC.Get())
    {
        ResetLocalPlayer();
        auto* Inputs = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
        if (!Inputs) return;
        LocalPC = PC;
        SetComponentTickEnabled(true);
        if (Controls) Inputs->AddMappingContext(Controls, 50);
        Camera = Pawn->FindComponentByClass<UCameraComponent>();
        if (Camera.IsValid()) RestFOV = Camera->FieldOfView;
        if (PanelClass)
        {
            Panel = CreateWidget<UHunterPanel>(PC, PanelClass);
            if (Panel) Panel->AddToPlayerScreen(5);
        }
    }
    if (!CanUseInput())
    {
        SetTriggerHeld(false);
        SetAiming(false);
    }
    auto* System = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Pawn);
    auto* Stats = System ? System->GetSet<UBasePlayerAttributeSet>() : nullptr;
    if (Panel && Stats)
    {
        Panel->SetVisibility(CanUseInput() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        Panel->RefreshPanel(this, Stats->GetMana());
        float Cost, Cooldown, Left;
        GetHunterShotInfo(EHunterShot::Resonance, Cost, Cooldown, Left);
        const auto Tag = FGameplayTag::RequestGameplayTag(TEXT("Class.Hunter.Resonating"));
        const auto Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
        float Active = 0;
        for (float Time : System->GetActiveEffectsTimeRemaining(Query))
            Active = FMath::Max(Time, Active);
        if (auto* Key = Cast<UTextBlock>(Panel->GetWidgetFromName(TEXT("Resonance_Key"))))
        {
            const FString Label = Active > 0 ? FString::Printf(TEXT("C +%d"), FMath::CeilToInt(Active))
                : Left > 0 ? FString::Printf(TEXT("C %d"), FMath::CeilToInt(FMath::Min(Left, Cooldown)))
                : FString::Printf(TEXT("C  %d"), FMath::RoundToInt(Cost));
            Key->SetText(FText::FromString(Label));
            Key->SetColorAndOpacity(Active > 0 ? FLinearColor::Green :
                Left > 0 ? FLinearColor::Gray : Stats->GetMana() < Cost ? FLinearColor::Red : FLinearColor::White);
        }
        if (auto* Icon = Panel->GetWidgetFromName(TEXT("Resonance_Icon")))
            Icon->SetRenderOpacity(Active > 0 || (Left <= 0 && Stats->GetMana() >= Cost) ? 1.f : .4f);
    }
    if (GetWorld()->GetTimeSeconds() >= NextScan)
    {
        NextScan = GetWorld()->GetTimeSeconds() + .25;
        UpdateStatuses();
        if (Panel && !OldBar.IsValid())
        {
            TArray<UUserWidget*> Widgets;
            UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Widgets, UUserWidget::StaticClass(), false);
            for (auto* W : Widgets)
                if (W->GetOwningPlayer() == PC && W->GetClass()->GetFName() == TEXT("WBP_AbiliteBar_C"))
                {
                    OldBar = W;
                    OldVisibility = W->GetVisibility();
                    W->SetVisibility(ESlateVisibility::Collapsed);
                    break;
                }
        }
    }
}

void UHunterLoadoutComponent::UpdateStatuses()
{
    for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
    {
        ACharacter* Target = *It;
        auto* System = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
        auto Show = [&](auto& Set, UNiagaraSystem* FX, const TCHAR* Tag, float Z)
        {
            if (!FX) return;
            if (System && System->GetAvatarActor() == Target &&
                System->HasMatchingGameplayTag(FGameplayTag::RequestGameplayTag(FName(Tag))))
            {
                auto& Instance = Set.FindOrAdd(Target);
                if (!Instance.IsValid())
                {
                    Instance = UNiagaraFunctionLibrary::SpawnSystemAttached(FX, Target->GetRootComponent(), NAME_None,
                        FVector(0,0,Z), FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false);
                    if (Instance.IsValid()) Instance->SetRelativeScale3D(FVector(Z > 0 ? .18 : .45));
                }
                else if (!Instance->IsActive()) Instance->Activate(true);
            }
            else if (auto* Instance = Set.Find(Target))
            {
                if (Instance->IsValid()) (*Instance)->DestroyComponent();
                Set.Remove(Target);
            }
        };
        Show(Marks, MarkFX, TEXT("Class.Hunter.Mark"), 119.f);
        Show(Slows, SlowFX, TEXT("Class.Hunter.Slow"), -85.f);
    }
    for (auto* Set : {&Marks, &Slows})
        for (auto It = Set->CreateIterator(); It; ++It)
            if (!It.Key().IsValid())
            {
                if (It.Value().IsValid()) It.Value()->DestroyComponent();
                It.RemoveCurrent();
            }
}

void UHunterLoadoutComponent::SetAiming(bool Aiming)
{
    const bool Desired = Aiming && CanUseInput();
    if (bAiming == Desired) return;
    bAiming = Desired;
    SetComponentTickEnabled(true);
}

void UHunterLoadoutComponent::SetTriggerHeld(bool Held)
{
    if (Held && !bHeld && CanUseInput()) RequestShot(EHunterShot::RuneBolt);
    bHeld = Held;
}

void UHunterLoadoutComponent::RequestShot(EHunterShot Shot)
{
    if (CanUseInput()) FireHunterShot(Shot);
}

void UHunterLoadoutComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Tick)
{
    Super::TickComponent(Dt, Type, Tick);
    bool Moving = false;
    if (Camera.IsValid())
    {
        const float Goal = bAiming ? AimFOV : RestFOV;
        const float NewFov = FMath::FInterpConstantTo(Camera->FieldOfView, Goal, Dt, 145.f);
        Camera->SetFieldOfView(NewFov);
        Moving = !FMath::IsNearlyEqual(NewFov, Goal);
    }
    if (auto* PC = LocalPC.Get())
    {
        if (PC->WasInputKeyJustPressed(EKeys::C) && CanUseInput())
            FireHunterShot(EHunterShot::Resonance);
    }
    else if (!Moving) SetComponentTickEnabled(false);
}

void UHunterLoadoutComponent::PlayRecoil(EHunterShot Shot)
{
    auto* Character = Cast<ACharacter>(GetOwner());
    auto* Visual = Visuals.Find(Shot);
    if (Character && Visual && Visual->Montage) Character->PlayAnimMontage(Visual->Montage);
}

void UHunterLoadoutComponent::FlashCrossbow(EHunterShot Shot)
{
    auto* Visual = Visuals.Find(Shot);
    if (!Visual) return;
    FVector Point = GetOwner()->GetActorLocation();
    for (auto* Child : TInlineComponentArray<UChildActorComponent*>(GetOwner()))
    {
        if (auto* Weapon = Child->GetChildActor())
            for (auto* Part : TInlineComponentArray<USceneComponent*>(Weapon))
                if (Part->ComponentHasTag(TEXT("HunterMuzzle"))) Point = Part->GetComponentLocation();
    }
    if (Visual->Flash) UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Visual->Flash, Point,
        GetOwner()->GetActorRotation(), FVector(.45f));
    if (Visual->Sound) UGameplayStatics::PlaySoundAtLocation(this, Visual->Sound, Point, .4f, Visual->Pitch);
}

void UHunterLoadoutComponent::PlayImpact(EHunterShot Shot, FVector Point, FVector Normal)
{
    if (auto* Visual = Visuals.Find(Shot); Visual && Visual->Hit)
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Visual->Hit, Point, Normal.Rotation(),
            FVector(Shot == EHunterShot::RiftArrow ? 2.4f : .65f));
}
