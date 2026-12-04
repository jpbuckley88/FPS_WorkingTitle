#include "Combat/FPSGrenadeComponent.h"
#include "Combat/FPSExplosion.h"
#include "Combat/FPSGrenade.h"
#include "Combat/FPSGrenadeRules.h"
#include "Fitting/FPSFittingTypes.h"
#include "Fitting/FPSGrenadeDef.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UFPSGrenadeComponent::UFPSGrenadeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UFPSGrenadeComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFPSGrenadeComponent, Grenade);
	DOREPLIFETIME(UFPSGrenadeComponent, Count);
	DOREPLIFETIME(UFPSGrenadeComponent, bCooking);
	DOREPLIFETIME(UFPSGrenadeComponent, PrimedTime);
}

void UFPSGrenadeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	Super::EndPlay(EndPlayReason);
}

double UFPSGrenadeComponent::GetServerTime() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : World ? World->GetTimeSeconds() : 0.0;
}

float UFPSGrenadeComponent::GetFuseLeft() const
{
	if (!Grenade)
	{
		return 0.f;
	}
	return bCooking ? static_cast<float>(FFPSGrenadeRules::GetFuseLeft(Grenade->FuseSeconds, PrimedTime, GetServerTime())) : Grenade->FuseSeconds;
}

void UFPSGrenadeComponent::SetGrenades(const FFPSFitting& Fitting)
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(FuseTimer);
	bCooking = false;
	Grenade = nullptr;
	for (UFPSModuleDef* Module : Fitting.Modules)
	{
		if (UFPSGrenadeDef* Def = Cast<UFPSGrenadeDef>(Module))
		{
			Grenade = Def;
			break;
		}
	}
	Count = Grenade ? Grenade->Count : 0;
}

bool UFPSGrenadeComponent::StartCooking()
{
	if (!GetOwner()->HasAuthority() || !Grenade || Count <= 0 || bCooking)
	{
		return false;
	}

	bCooking = true;
	PrimedTime = GetServerTime();
	GetWorld()->GetTimerManager().SetTimer(FuseTimer, this, &UFPSGrenadeComponent::ExplodeInHand, FMath::Max(0.01f, Grenade->FuseSeconds), false);
	return true;
}

bool UFPSGrenadeComponent::EndCooking(float& OutFuseLeft)
{
	if (!GetOwner()->HasAuthority() || !Grenade || !bCooking)
	{
		return false;
	}

	// Out of the hand before anything it does next: its own blast may kill the holder, who must not then drop it again.
	OutFuseLeft = GetFuseLeft();
	bCooking = false;
	--Count;
	GetWorld()->GetTimerManager().ClearTimer(FuseTimer);
	return true;
}

AFPSGrenade* UFPSGrenadeComponent::Throw()
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	float FuseLeft = 0.f;
	if (!Pawn || !EndCooking(FuseLeft))
	{
		return nullptr;
	}

	// The same view the bullets leave along (recoil and all).
	const FVector Eye = Pawn->GetPawnViewLocation();
	const FRotator View = Pawn->GetBaseAimRotation();
	FVector Origin = FFPSGrenadeRules::GetHandLocation(Eye, View);

	// Up against a wall the hand would be through it; throw from the eye instead.
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSGrenadeHand), false, Pawn);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Origin, ECC_Visibility, Params))
	{
		Origin = Eye;
	}

	return AFPSGrenade::Launch(GetWorld(), Grenade, Origin, FFPSGrenadeRules::GetThrowVelocity(Grenade->Flight, View, Pawn->GetVelocity()),
		FuseLeft, Pawn->GetController(), Pawn);
}

AFPSGrenade* UFPSGrenadeComponent::Drop()
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	float FuseLeft = 0.f;
	if (!Pawn || !EndCooking(FuseLeft))
	{
		return nullptr;
	}

	// It falls from the hand with whatever speed its holder had.
	return AFPSGrenade::Launch(GetWorld(), Grenade, Pawn->GetActorLocation() + FVector(0., 0., 20.), Pawn->GetVelocity(),
		FuseLeft, Pawn->GetController(), Pawn);
}

void UFPSGrenadeComponent::ExplodeInHand()
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	float FuseLeft = 0.f;
	if (!Pawn || !EndCooking(FuseLeft))
	{
		return;
	}

	// In the hand, which is outside the holder's capsule: from inside it the capsule would shield
	// everyone else. No causer: radial damage skips its causer, and the holder is the last one
	// this should spare.
	const FVector Hand = FFPSGrenadeRules::GetHandLocation(Pawn->GetPawnViewLocation(), FRotator(0., Pawn->GetActorRotation().Yaw, 0.));
	AFPSExplosion::Detonate(GetWorld(), Hand, FVector::UpVector, Grenade->Explosion, Pawn->GetController(), nullptr);
}
