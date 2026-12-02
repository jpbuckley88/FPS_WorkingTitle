#include "Clan/FPSClan.h"

FString FFPSClanRules::CleanName(const FString& Name)
{
	FString Clean;
	for (const TCHAR Char : Name)
	{
		if (FChar::IsAlnum(Char))
		{
			Clean.AppendChar(Char);
		}
		else if (FChar::IsWhitespace(Char) && !Clean.IsEmpty() && !Clean.EndsWith(TEXT(" ")))
		{
			Clean.AppendChar(TEXT(' '));
		}
	}
	return Clean.Left(MaxNameLength).TrimEnd();
}

FString FFPSClanRules::CleanTag(const FString& Tag)
{
	FString Clean;
	for (const TCHAR Char : Tag)
	{
		if (FChar::IsAlnum(Char))
		{
			Clean.AppendChar(FChar::ToUpper(Char));
		}
	}
	return Clean.Left(MaxTagLength);
}

bool FFPSClanRules::IsValidName(const FString& Name)
{
	return Name.Len() >= MinNameLength && Name.Equals(CleanName(Name), ESearchCase::CaseSensitive);
}

bool FFPSClanRules::IsValidTag(const FString& Tag)
{
	return Tag.Len() >= MinTagLength && Tag.Equals(CleanTag(Tag), ESearchCase::CaseSensitive);
}

bool FFPSClanRules::CanFound(const FString& Name, const FString& Tag)
{
	return IsValidName(CleanName(Name)) && IsValidTag(CleanTag(Tag));
}

FString FFPSClanRules::CleanInviteCode(const FString& Code)
{
	FString Clean;
	for (const TCHAR Char : Code)
	{
		if (FChar::IsAlnum(Char))
		{
			Clean.AppendChar(FChar::ToUpper(Char));
		}
	}
	return Clean;
}

FString FFPSClanRules::FormatClan(const FString& Tag, const FString& Name)
{
	return FString::Printf(TEXT("[%s] %s"), *Tag, *Name);
}

FString FFPSClanRules::FormatPlayerName(const FString& Tag, const FString& PlayerName)
{
	return Tag.IsEmpty() ? PlayerName : FormatClan(Tag, PlayerName);
}
