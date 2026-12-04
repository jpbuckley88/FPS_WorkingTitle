#include "Game/FPSTravel.h"

const TCHAR* FFPSTravel::GetMatchMap(int32 TeamSize)
{
	// Each size will get a map built for it. So far only 16v16 has one.
	return TeamSize <= 16 ? TEXT("/Game/Maps/Shipyard") : TEXT("/Game/Maps/TestRange");
}

FString FFPSTravel::BuildHostURL(const FString& Map, int32 TeamSize)
{
	return FString::Printf(TEXT("%s?listen?TeamSize=%d"), *Map, TeamSize);
}

bool FFPSTravel::ParseJoinAddress(const FString& Input, FString& OutURL)
{
	const FString Address = Input.TrimStartAndEnd();
	if (Address.IsEmpty())
	{
		return false;
	}

	// Host names, IPv4, bracketed IPv6, and a port. Nothing else belongs in an address.
	for (const TCHAR Char : Address)
	{
		const bool bAllowed = FChar::IsAlnum(Char) || Char == TEXT('.') || Char == TEXT('-')
			|| Char == TEXT(':') || Char == TEXT('[') || Char == TEXT(']');
		if (!bAllowed)
		{
			return false;
		}
	}

	OutURL = Address;
	return true;
}
