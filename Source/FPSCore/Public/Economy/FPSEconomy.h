#pragma once

#include "CoreMinimal.h"

/**
 * The rules of the standard currency, marks: what play pays, and what a balance can buy.
 * Pure, so the server and the menus decide with the same code. Marks are earned in matches
 * and spent each time the player deploys in a fitting that has a price; the starters are free.
 * Placeholder numbers.
 */
struct FPSCORE_API FFPSEconomy
{
	/** No balance goes above this, whatever is earned or reported. */
	static constexpr int32 MaxBalance = 1000000000;

	/** What a new profile starts with. */
	static constexpr int32 StartingBalance = 5000;

	/** For killing an enemy. */
	static constexpr int32 KillReward = 150;

	/** For each player on a control point when their team takes it. */
	static constexpr int32 CaptureReward = 400;

	/** For being on a team when the match ends, and the extra for being on the winning one. */
	static constexpr int32 MatchReward = 1000;
	static constexpr int32 WinBonus = 1000;

	/** The one place the currency is named. */
	static FText GetCurrencyName();

	/** "1,250 Marks". */
	static FText FormatAmount(int32 Amount);

	/** Into 0..MaxBalance. */
	static int32 ClampBalance(int64 Amount);

	/** The balance after earning (or, if negative, losing) an amount. Never leaves 0..MaxBalance. */
	static int32 Add(int32 Balance, int32 Amount);

	/** Anything free is always affordable. */
	static bool CanAfford(int32 Balance, int32 Price);

	/** Takes the price off the balance, or returns false and leaves it alone. */
	static bool TrySpend(int32& Balance, int32 Price);

	static int32 GetMatchPayout(bool bWon);
};
