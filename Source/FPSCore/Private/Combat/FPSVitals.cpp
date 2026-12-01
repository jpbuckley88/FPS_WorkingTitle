#include "Combat/FPSVitals.h"

void FFPSVitals::Reset(float InMaxShield, float InMaxArmor)
{
	MaxShield = FMath::Max(0.f, InMaxShield);
	MaxArmor = FMath::Max(0.f, InMaxArmor);
	Shield = MaxShield;
	Armor = MaxArmor;
}

float FFPSVitals::ApplyDamage(float Amount)
{
	if (Amount <= 0.f || IsDead())
	{
		return 0.f;
	}

	const float ToShield = FMath::Min(Shield, Amount);
	Shield -= ToShield;

	const float ToArmor = FMath::Min(Armor, Amount - ToShield);
	Armor -= ToArmor;

	return ToShield + ToArmor;
}

float FFPSVitals::RechargeShield(float Amount)
{
	if (Amount <= 0.f || IsDead())
	{
		return 0.f;
	}
	const float Restored = FMath::Min(Amount, MaxShield - Shield);
	Shield += Restored;
	return Restored;
}

float FFPSVitals::RestoreArmor(float Amount)
{
	if (Amount <= 0.f || IsDead())
	{
		return 0.f;
	}
	const float Restored = FMath::Min(Amount, MaxArmor - Armor);
	Armor += Restored;
	return Restored;
}
