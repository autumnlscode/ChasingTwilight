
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
            FMath::Max(0.01f, AttackCooldown),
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
    CombatTarget = nullptr;
}


void UCT_EnemyCombatComponent::TryAttack()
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


    const float DistanceToTarget = FVector::Dist2D(
        Owner->GetActorLocation(),
        CombatTarget->GetActorLocation()
    );

    if (DistanceToTarget > AttackRange)
    {
        return;
    }


    if (!CombatTarget->GetClass()->ImplementsInterface(
        UCT_CombatTargetInterface::StaticClass()))
    {
        return;
    }

    if (!ICT_CombatTargetInterface::Execute_CanReceiveCombatHit(
        CombatTarget))
    {
        return;
    }

    ICT_CombatTargetInterface::Execute_RegisterCombatHit(
        CombatTarget,
        Owner,
        AttackDamage
    );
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

    const FVector OwnerLocation = Owner->GetActorLocation();
    const FVector TargetLocation = CombatTarget->GetActorLocation();

    FVector Direction = TargetLocation - OwnerLocation;
    Direction.Z = 0.0f;

    const double CurrentTime = GetWorld()->GetTimeSeconds();

    const float DeltaTime = static_cast<float>(
        FMath::Max(0.0, CurrentTime - LastPursuitUpdateTime)
        );

    LastPursuitUpdateTime = CurrentTime;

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
