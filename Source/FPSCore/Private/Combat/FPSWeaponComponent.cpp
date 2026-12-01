#include "Combat/FPSWeaponComponent.h"
#include "Fitting/FPSWeaponDef.h"
#include "Player/FPSCharacter.h"
#include "Player/FPSPingSubsystem.h"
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
	DOREPLIFETIME(UFPSWeaponComponent, ReserveAmmo);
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
	ReserveAmmo = Weapon ? Weapon->MaxReserveAmmo : 0;
	bReloading = false;
	bTriggerHeld = false;
	OnWeaponChanged.Broadcast();
}

void UFPSWeaponComponent::OnRep_Weapon()
{
	OnWeaponChanged.Broadcast();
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
	const AFPSCharacter* Aimer = Cast<AFPSCharacter>(Pawn);
	const float Spread = Weapon->GetSpreadDegrees(Aimer && Aimer->IsAiming());
	const FVector Direction = FMath::VRandCone(Aim, FMath::DegreesToRadians(Spread));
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
	if (!GetOwner()->HasAuthority() || !Weapon || bReloading || ReserveAmmo <= 0 || AmmoInMagazine >= Weapon->MagazineSize)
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
		const int32 Loaded = FMath::Min(Weapon->MagazineSize - AmmoInMagazine, ReserveAmmo);
		AmmoInMagazine += Loaded;
		ReserveAmmo -= Loaded;
	}
}

void UFPSWeaponComponent::MulticastShotFired_Implementation(FVector_NetQuantize Start, FVector_NetQuantize End)
{
	// Firing gives the shooter's position away on the minimap.
	const AFPSCharacter* Shooter = Cast<AFPSCharacter>(GetOwner());
	UFPSPingSubsystem* Pings = GetWorld()->GetSubsystem<UFPSPingSubsystem>();
	if (Shooter && Pings)
	{
		Pings->ReportShot(Shooter, Shooter->GetTeamId(), Shooter->GetActorLocation());
	}

#if ENABLE_DRAW_DEBUG
	// Placeholder tracer until there are real effects. It leaves from the gun's muzzle when the gun has a model.
	if (GetNetMode() != NM_DedicatedServer)
	{
		FVector TracerStart = Start + FVector(0., 0., -15.);
		if (Shooter)
		{
			Shooter->GetMuzzleLocation(TracerStart);
		}
		DrawDebugLine(GetWorld(), TracerStart, End, FColor::Orange, false, 0.08f, 0, 1.5f);
		DrawDebugPoint(GetWorld(), End, 8.f, FColor::Yellow, false, 0.4f);
	}
#endif
}

int32 UFPSWeaponComponent::AddReserveAmmo(int32 Rounds)
{
	if (!GetOwner()->HasAuthority() || !Weapon || Rounds <= 0)
	{
		return 0;
	}
	const int32 Added = FMath::Min(Rounds, Weapon->MaxReserveAmmo - ReserveAmmo);
	ReserveAmmo += Added;

	// An empty weapon starts reloading as soon as it has something to load.
	if (Added > 0 && AmmoInMagazine <= 0)
	{
		StartReload();
	}
	return Added;
}
