#include "Combat/FPSWeaponComponent.h"
#include "Fitting/FPSWeaponDef.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UFPSWeaponComponent::UFPSWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UFPSWeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFPSWeaponComponent, Weapon);
	DOREPLIFETIME(UFPSWeaponComponent, AmmoInMagazine);
	DOREPLIFETIME(UFPSWeaponComponent, bReloading);
}

void UFPSWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	Super::EndPlay(EndPlayReason);
}

void UFPSWeaponComponent::SetWeapon(UFPSWeaponDef* InWeapon)
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	GetWorld()->GetTimerManager().ClearAllTimersForObject(this);
	Weapon = InWeapon;
	AmmoInMagazine = Weapon ? Weapon->MagazineSize : 0;
	bReloading = false;
	bTriggerHeld = false;
}

void UFPSWeaponComponent::SetTriggerHeld(bool bHeld)
{
	if (!GetOwner()->HasAuthority() || bTriggerHeld == bHeld)
	{
		return;
	}
	bTriggerHeld = bHeld;

	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (!bHeld || !Weapon)
	{
		Timers.ClearTimer(FireTimer);
		return;
	}

	// Honour the fire interval across trigger pulls so tapping cannot beat the rate of fire.
	const float Interval = Weapon->GetFireInterval();
	const float Wait = static_cast<float>(LastShotTime + Interval - GetWorld()->GetTimeSeconds());
	if (Wait <= 0.f)
	{
		FireShot();
		if (Weapon && Weapon->bAutomatic && bTriggerHeld)
		{
			Timers.SetTimer(FireTimer, this, &UFPSWeaponComponent::FireShot, Interval, true);
		}
	}
	else
	{
		Timers.SetTimer(FireTimer, this, &UFPSWeaponComponent::FireShot, Interval, Weapon->bAutomatic, Wait);
	}
}

void UFPSWeaponComponent::FireShot()
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Weapon || !Pawn || bReloading)
	{
		return;
	}
	if (AmmoInMagazine <= 0)
	{
		StartReload();
		return;
	}

	--AmmoInMagazine;
	LastShotTime = GetWorld()->GetTimeSeconds();

	const FVector Start = Pawn->GetPawnViewLocation();
	const FVector Aim = Pawn->GetBaseAimRotation().Vector();
	const FVector Direction = FMath::VRandCone(Aim, FMath::DegreesToRadians(Weapon->SpreadDegrees));
	FVector End = Start + Direction * Weapon->Range;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSWeaponTrace), /*bTraceComplex*/ true, Pawn);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		End = Hit.ImpactPoint;
		if (AActor* HitActor = Hit.GetActor())
		{
			UGameplayStatics::ApplyPointDamage(HitActor, Weapon->Damage, Direction, Hit, Pawn->GetController(), Pawn, nullptr);
		}
	}

	MulticastShotFired(Start, End);

	if (AmmoInMagazine <= 0)
	{
		StartReload();
	}
}

void UFPSWeaponComponent::StartReload()
{
	if (!GetOwner()->HasAuthority() || !Weapon || bReloading || AmmoInMagazine >= Weapon->MagazineSize)
	{
		return;
	}
	bReloading = true;
	GetWorld()->GetTimerManager().SetTimer(ReloadTimer, this, &UFPSWeaponComponent::FinishReload, FMath::Max(0.01f, Weapon->ReloadSeconds), false);
}

void UFPSWeaponComponent::FinishReload()
{
	bReloading = false;
	if (Weapon)
	{
		AmmoInMagazine = Weapon->MagazineSize;
	}
}

void UFPSWeaponComponent::MulticastShotFired_Implementation(FVector_NetQuantize Start, FVector_NetQuantize End)
{
#if ENABLE_DRAW_DEBUG
	// Placeholder tracer until there are real effects.
	if (GetNetMode() != NM_DedicatedServer)
	{
		DrawDebugLine(GetWorld(), Start + FVector(0., 0., -15.), End, FColor::Orange, false, 0.08f, 0, 1.5f);
		DrawDebugPoint(GetWorld(), End, 8.f, FColor::Yellow, false, 0.4f);
	}
#endif
}
