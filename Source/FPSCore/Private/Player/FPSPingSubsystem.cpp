#include "Player/FPSPingSubsystem.h"
#include "Engine/World.h"

void UFPSPingSubsystem::ReportShot(const AActor* Shooter, uint8 TeamId, const FVector& Location)
{
	if (!Shooter || GetWorld()->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	FFPSMapPing* Ping = Pings.FindByPredicate([Shooter](const FFPSMapPing& Item) { return Item.Source == Shooter; });
	if (!Ping)
	{
		Ping = &Pings.AddDefaulted_GetRef();
		Ping->Source = Shooter;
	}
	Ping->TeamId = TeamId;
	Ping->Location = Location;
	Ping->Time = GetWorld()->GetTimeSeconds();
}

const TArray<FFPSMapPing>& UFPSPingSubsystem::GetPings()
{
	const double Now = GetWorld()->GetTimeSeconds();
	Pings.RemoveAll([Now](const FFPSMapPing& Item) { return Now - Item.Time > PingLifetime; });
	return Pings;
}
