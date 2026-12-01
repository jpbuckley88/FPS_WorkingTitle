#include "Combat/FPSHealthComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UFPSHealthComponent::UFPSHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

void UFPSHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFPSHealthComponent, Vitals);
}

void UFPSHealthComponent::InitVitals(float MaxShield, float MaxArmor)
{
	if (GetOwner()->HasAuthority())
	{
		Vitals.Reset(MaxShield, MaxArmor);
		SetComponentTickEnabled(false);
		OnRep_Vitals();
	}
}

float UFPSHealthComponent::ApplyDamage(float Amount)
{
	if (!GetOwner()->HasAuthority())
	{
		return 0.f;
	}

	const float Taken = Vitals.ApplyDamage(Amount);
	if (Taken > 0.f)
	{
		RechargeDelayRemaining = ShieldRechargeDelay;
		SetComponentTickEnabled(!Vitals.IsDead());
		OnRep_Vitals();
	}
	return Taken;
}

void UFPSHealthComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Tick is only enabled on the server, and only while the shield is below maximum.
	if (RechargeDelayRemaining > 0.f)
	{
		RechargeDelayRemaining -= DeltaTime;
		return;
	}

	Vitals.RechargeShield(ShieldRechargeRate * DeltaTime);
	OnRep_Vitals();
	if (Vitals.IsShieldFull() || Vitals.IsDead())
	{
		SetComponentTickEnabled(false);
	}
}

void UFPSHealthComponent::OnRep_Vitals()
{
	OnVitalsChanged.Broadcast();
}

float UFPSHealthComponent::RestoreArmor(float Amount)
{
	if (!GetOwner()->HasAuthority())
	{
		return 0.f;
	}
	const float Restored = Vitals.RestoreArmor(Amount);
	if (Restored > 0.f)
	{
		OnRep_Vitals();
	}
	return Restored;
}
