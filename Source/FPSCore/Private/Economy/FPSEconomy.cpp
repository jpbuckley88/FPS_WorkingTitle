#include "Economy/FPSEconomy.h"

FText FFPSEconomy::GetCurrencyName()
{
	return INVTEXT("Marks");
}

FText FFPSEconomy::FormatAmount(int32 Amount)
{
	return FText::Format(INVTEXT("{0} {1}"), FText::AsNumber(Amount), GetCurrencyName());
}

int32 FFPSEconomy::ClampBalance(int64 Amount)
{
	return static_cast<int32>(FMath::Clamp<int64>(Amount, 0, MaxBalance));
}

int32 FFPSEconomy::Add(int32 Balance, int32 Amount)
{
	return ClampBalance(static_cast<int64>(Balance) + Amount);
}

bool FFPSEconomy::CanAfford(int32 Balance, int32 Price)
{
	return Price <= 0 || Balance >= Price;
}

bool FFPSEconomy::TrySpend(int32& Balance, int32 Price)
{
	if (!CanAfford(Balance, Price))
	{
		return false;
	}
	Balance = Add(Balance, -FMath::Max(0, Price));
	return true;
}

int32 FFPSEconomy::GetMatchPayout(bool bWon)
{
	return MatchReward + (bWon ? WinBonus : 0);
}
