#include "Combat/FPSWeaponComponent.h"
#include "Combat/FPSProjectileSubsystem.h"
#include "Fitting/FPSWeaponDef.h"
#include "Player/FPSCharacter.h"
#include "Player/FPSPingSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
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
	RecoilState = FFPSRecoilState();
	OnWeaponChanged.Broadcast();
}

void UFPSWeaponComponent::OnRep_Weapon()
{
	RecoilState = FFPSRecoilState();
	OnWeaponChanged.Broadcast();
}

FVector2D UFPSWeaponComponent::GetRecoilOffset() const
{
	const UWorld* World = GetWorld();
	return Weapon && World ? RecoilState.GetOffset(Weapon->Recoil, World->GetTimeSeconds()) : FVector2D::ZeroVector;
}

void UFPSWeaponComponent::ClientShotKicked_Implementation(FVector2D Kick)
{
	// The server's own state already has the kick; this also runs there for a pawn nobody remote owns.
	if (Weapon && !GetOwner()->HasAuthority())
	{
		RecoilState.AddKick(Weapon->Recoil, GetWorld()->GetTimeSeconds(), Kick);
	}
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

	// The aim already carries the recoil of the shots before this one (AFPSCharacter::GetViewRotation).
	const FVector Origin = Pawn->GetPawnViewLocation();
	const FVector Aim = Pawn->GetBaseAimRotation().Vector();
	const AFPSCharacter* Aimer = Cast<AFPSCharacter>(Pawn);
	const bool bAiming = Aimer && Aimer->IsAiming();
	const FVector Direction = FMath::VRandCone(Aim, FMath::DegreesToRadians(Weapon->GetSpreadDegrees(bAiming)));

	LaunchBullet(Origin, Direction, Weapon->Damage);
	MulticastShotFired(Origin, Direction);

	// This shot flew true to the aim; its kick throws off the next.
	const FVector2D Luck(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f));
	const FVector2D Kick = RecoilState.AddShot(Weapon->Recoil, LastShotTime, bAiming, Luck);
	if (!Pawn->IsLocallyControlled())
	{
		ClientShotKicked(Kick);
	}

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

void UFPSWeaponComponent::LaunchBullet(const FVector& Origin, const FVector& Direction, float Damage) const
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	UFPSProjectileSubsystem* Projectiles = GetWorld()->GetSubsystem<UFPSProjectileSubsystem>();
	if (!Weapon || !Pawn || !Projectiles)
	{
		return;
	}

	FFPSBulletShot Shot;
	Shot.Origin = Origin;
	Shot.Velocity = Direction * Weapon->MuzzleVelocity;
	Shot.GravityScale = Weapon->BulletGravityScale;
	Shot.MaxDistance = Weapon->Range;
	Shot.Damage = Damage;
	Shot.Shooter = Pawn;
	Shot.Instigator = Pawn->GetController();

	// The tracer leaves from the gun's muzzle when the gun has a model, and from below the eye when it has none.
	FVector Muzzle = Origin + FVector(0., 0., -15.);
	if (const AFPSCharacter* Shooter = Cast<AFPSCharacter>(Pawn))
	{
		Shooter->GetMuzzleLocation(Muzzle);
	}
	Shot.TracerOffset = Muzzle - Origin;

	Projectiles->FireBullet(Shot);
}

void UFPSWeaponComponent::MulticastShotFired_Implementation(FVector_NetQuantize Origin, FVector_NetQuantizeNormal Direction)
{
	// Firing gives the shooter's position away on the minimap.
	AFPSCharacter* Shooter = Cast<AFPSCharacter>(GetOwner());
	if (Shooter)
	{
		Shooter->NotifyShotFired();
	}
	UFPSPingSubsystem* Pings = GetWorld()->GetSubsystem<UFPSPingSubsystem>();
	if (Shooter && Pings)
	{
		Pings->ReportShot(Shooter, Shooter->GetTeamId(), Shooter->GetActorLocation());
	}

	// The server is already flying the real bullet. A client flies a harmless copy to draw.
	if (!GetOwner()->HasAuthority())
	{
		LaunchBullet(Origin, Direction, 0.f);
	}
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
