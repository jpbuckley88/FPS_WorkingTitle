#include "Command/FPSCommandCooldowns.h"
#include "Command/FPSCommandAbilityDef.h"

double FFPSCommandCooldowns::GetRemaining(const UFPSCommandAbilityDef* Ability, int32 PlayerId, double Now) const
{
	for (const FFPSCommandCooldown& Entry : Entries)
	{
		if (Entry.Ability == Ability && Entry.PlayerId == PlayerId)
		{
			return FMath::Max(0.0, Entry.ReadyTime - Now);
		}
	}
	return 0.0;
}

void FFPSCommandCooldowns::Start(const UFPSCommandAbilityDef* Ability, int32 PlayerId, double Now, double Duration)
{
	Entries.RemoveAll([&](const FFPSCommandCooldown& Entry)
	{
		return Entry.ReadyTime <= Now || (Entry.Ability == Ability && Entry.PlayerId == PlayerId);
	});

	if (Duration > 0.0)
	{
		FFPSCommandCooldown& Entry = Entries.AddDefaulted_GetRef();
		Entry.Ability = Ability;
		Entry.PlayerId = PlayerId;
		Entry.ReadyTime = Now + Duration;
	}
}
