#include "Player/FPSStamina.h"

void FFPSStamina::Drain(float DeltaSeconds, const FFPSStaminaTuning& Tuning)
{
	Fraction = FMath::Max(0.f, Fraction - DeltaSeconds / FMath::Max(Tuning.SprintSeconds, KINDA_SMALL_NUMBER));
	if (Fraction <= 0.f)
	{
		bExhausted = true;
	}
}

void FFPSStamina::Recover(float DeltaSeconds, const FFPSStaminaTuning& Tuning)
{
	Fraction = FMath::Min(1.f, Fraction + DeltaSeconds / FMath::Max(Tuning.RecoverySeconds, KINDA_SMALL_NUMBER));
	if (bExhausted && Fraction >= Tuning.ExhaustedRecoveryFraction)
	{
		bExhausted = false;
	}
}

bool FFPSStamina::TrySpend(float Cost)
{
	if (bExhausted || Fraction < Cost)
	{
		return false;
	}
	Fraction -= Cost;
	return true;
}
