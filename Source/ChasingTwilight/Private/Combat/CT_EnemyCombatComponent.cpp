
#include "Combat/CT_EnemyCombatComponent.h"

#include "Combat/CT_CombatTargetInterface.h"
#include "Combat/CT_HealthComponent.h"

#include "GameFramework/Actor.h"
#include "TimerManager.h"

#include "Components/SphereComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"


UCT_EnemyCombatComponent::UCT_EnemyCombatComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UCT_EnemyCombatComponent::SetCombatTarget(AActor* NewTarget)
{
    StopAttacking();
    StopPursuit();
    ResetAttackState();

    if (!IsValid(NewTarget) || NewTarget == GetOwner())
    {
        CombatTarget = nullptr;
        return;
    }

    CombatTarget = NewTarget;

    if (UWorld* World = GetWorld())
    {

        World->GetTimerManager().SetTimer(
            AttackTimerHandle,
            this,
            &UCT_EnemyCombatComponent::TryAttack,
            0.05f,
            true
        );


        LastPursuitUpdateTime = World->GetTimeSeconds();

        World->GetTimerManager().SetTimer(
            PursuitTimerHandle,
            this,
            &UCT_EnemyCombatComponent::UpdatePursuit,
            FMath::Max(0.01f, PursuitUpdateInterval),
            true
        );

    }

}


void UCT_EnemyCombatComponent::ClearCombatTarget()
{
    StopAttacking();
    StopPursuit();
    ResetAttackState();
    CombatTarget = nullptr;
}



void UCT_EnemyCombatComponent::TryAttack()
{
    if (AttackPhase != ECT_EnemyAttackPhase::Ready)
    {
        return;
    }

    AActor* Owner = GetOwner();
    AActor* Target = CombatTarget.Get();

    if (!IsValid(Owner) || !IsValid(Target))
    {
        ClearCombatTarget();
        return;
    }

    if (const UCT_HealthComponent* Health =
        Owner->FindComponentByClass<UCT_HealthComponent>())
    {
        if (Health->IsDefeated())
        {
            ClearCombatTarget();
            return;
        }
    }

    if (!Target->GetClass()->ImplementsInterface(
        UCT_CombatTargetInterface::StaticClass()))
    {
        return;
    }

    if (!ICT_CombatTargetInterface::Execute_CanReceiveCombatHit(Target))
    {
        return;
    }

    const float Distance = FVector::Dist2D(
        Owner->GetActorLocation(),
        Target->GetActorLocation()
    );

    if (Distance > AttackRange)
    {
        return;
    }

    BeginAttackWindup();
}


void UCT_EnemyCombatComponent::StopAttacking()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(AttackTimerHandle);
    }
}

void UCT_EnemyCombatComponent::BeginPlay()
{
    Super::BeginPlay();

    AActor* Owner = GetOwner();

    if (!IsValid(Owner))
    {
        return;
    }

    TArray<USphereComponent*> SphereComponents;
    Owner->GetComponents<USphereComponent>(SphereComponents);

    for (USphereComponent* Sphere : SphereComponents)
    {
        if (!IsValid(Sphere) ||
            Sphere->GetFName() != FName(TEXT("DetectionSphere")))
        {
            continue;
        }

        Sphere->OnComponentBeginOverlap.AddDynamic(
            this,
            &UCT_EnemyCombatComponent::HandleDetectionBeginOverlap
        );

        Sphere->OnComponentEndOverlap.AddDynamic(
            this,
            &UCT_EnemyCombatComponent::HandleDetectionEndOverlap
        );

        break;
    }
}

void UCT_EnemyCombatComponent::EndPlay(
    const EEndPlayReason::Type EndPlayReason)
{
    ClearCombatTarget();
    Super::EndPlay(EndPlayReason);
}

void UCT_EnemyCombatComponent::UpdatePursuit()
{
    AActor* Owner = GetOwner();

    if (!IsValid(Owner) || !IsValid(CombatTarget))
    {
        ClearCombatTarget();
        return;
    }

    if (const UCT_HealthComponent* Health =
        Owner->FindComponentByClass<UCT_HealthComponent>())
    {
        if (Health->IsDefeated())
        {
            ClearCombatTarget();
            return;
        }
    }
    const double CurrentTime = GetWorld()->GetTimeSeconds();

    const float DeltaTime = static_cast<float>(
        FMath::Max(0.0, CurrentTime - LastPursuitUpdateTime)
        );

    LastPursuitUpdateTime = CurrentTime;

    if (AttackPhase == ECT_EnemyAttackPhase::Windup ||
        AttackPhase == ECT_EnemyAttackPhase::Recovery)
    {
        return;
    }

    const FVector OwnerLocation = Owner->GetActorLocation();
    const FVector TargetLocation = CombatTarget->GetActorLocation();

    FVector Direction = TargetLocation - OwnerLocation;
    Direction.Z = 0.0f;
   

    const float Distance = Direction.Size();

    if (Distance <= StopDistance)
    {
        return;
    }

    Direction /= Distance;

    const float MaxStep = MoveSpeed * DeltaTime;
    const float RemainingDistance = Distance - StopDistance;
    const float Step = FMath::Min(MaxStep, RemainingDistance);

    const FVector NewLocation =
        OwnerLocation + Direction * Step;

    FHitResult Hit;
    Owner->SetActorLocation(
        NewLocation,
        true,
        &Hit,
        ETeleportType::None
    );
}


void UCT_EnemyCombatComponent::StopPursuit()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(PursuitTimerHandle);
    }

    LastPursuitUpdateTime = 0.0;
}


void UCT_EnemyCombatComponent::HandleDetectionBeginOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComp,
    int32 OtherBodyIndex,
    bool bFromSweep,
    const FHitResult& SweepResult)
{
    if (!IsValid(OtherActor))
    {
        return;
    }

    ACharacter* PlayerCharacter =
        UGameplayStatics::GetPlayerCharacter(this, 0);

    if (OtherActor != PlayerCharacter)
    {
        return;
    }

    if (const UCT_HealthComponent* Health =
        GetOwner()->FindComponentByClass<UCT_HealthComponent>())
    {
        if (Health->IsDefeated())
        {
            return;
        }
    }

    SetCombatTarget(OtherActor);
}

void UCT_EnemyCombatComponent::HandleDetectionEndOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComp,
    int32 OtherBodyIndex)
{
    if (OtherActor == CombatTarget)
    {
        ClearCombatTarget();
    }
}

void UCT_EnemyCombatComponent::BeginAttackWindup()
{
    AActor* Owner = GetOwner();
    AActor* Target = CombatTarget.Get();

    if (!IsValid(Owner) || !IsValid(Target))
    {
        return;
    }

    AttackPhase = ECT_EnemyAttackPhase::Windup;
    LockedStrikeLocation = Target->GetActorLocation();


    OnAttackWindupStarted.Broadcast(
        LockedStrikeLocation,
        WindupDuration
    );



    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            AttackPhaseTimerHandle,
            this,
            &UCT_EnemyCombatComponent::ExecuteCommittedStrike,
            FMath::Max(0.01f, WindupDuration),
            false
        );
    }
}

void UCT_EnemyCombatComponent::ExecuteCommittedStrike()
{
    if (AttackPhase != ECT_EnemyAttackPhase::Windup)
    {
        return;
    }

    AActor* Owner = GetOwner();
    AActor* Target = CombatTarget.Get();

    if (!IsValid(Owner))
    {
        ResetAttackState();
        return;
    }

    if (const UCT_HealthComponent* Health =
        Owner->FindComponentByClass<UCT_HealthComponent>())
    {
        if (Health->IsDefeated())
        {
            ClearCombatTarget();
            return;
        }
    }


    if (IsValid(Target) &&
        Target->GetClass()->ImplementsInterface(
            UCT_CombatTargetInterface::StaticClass()) &&
        ICT_CombatTargetInterface::Execute_CanReceiveCombatHit(Target))

        OnAttackStrike.Broadcast(LockedStrikeLocation);

    {
        const float DistanceFromStrike = FVector::Dist2D(
            Target->GetActorLocation(),
            LockedStrikeLocation
        );

        if (DistanceFromStrike <= StrikeRadius)
        {
            ICT_CombatTargetInterface::Execute_RegisterCombatHit(
                Target,
                Owner,
                AttackDamage
            );
        }
    }

    AttackPhase = ECT_EnemyAttackPhase::Recovery;

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            AttackPhaseTimerHandle,
            this,
            &UCT_EnemyCombatComponent::FinishAttackRecovery,
            FMath::Max(0.01f, RecoveryDuration),
            false
        );
    }
}

void UCT_EnemyCombatComponent::FinishAttackRecovery()
{
    if (AttackPhase != ECT_EnemyAttackPhase::Recovery)
    {
        return;
    }

    AttackPhase = ECT_EnemyAttackPhase::Cooldown;

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(
            AttackPhaseTimerHandle,
            this,
            &UCT_EnemyCombatComponent::FinishAttackCooldown,
            FMath::Max(0.01f, AttackCooldown),
            false
        );
    }
}

void UCT_EnemyCombatComponent::FinishAttackCooldown()
{
    if (AttackPhase != ECT_EnemyAttackPhase::Cooldown)
    {
        return;
    }

    AttackPhase = ECT_EnemyAttackPhase::Ready;
}


void UCT_EnemyCombatComponent::ResetAttackState()
{
    const bool bWasWindingUp =
        AttackPhase == ECT_EnemyAttackPhase::Windup;

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(AttackPhaseTimerHandle);
    }

    AttackPhase = ECT_EnemyAttackPhase::Ready;
    LockedStrikeLocation = FVector::ZeroVector;

    if (bWasWindingUp)
    {
        OnAttackCancelled.Broadcast();
    }
}

