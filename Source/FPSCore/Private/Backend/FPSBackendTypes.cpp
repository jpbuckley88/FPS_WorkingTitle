#include "Backend/FPSBackendTypes.h"
#include "Dom/JsonObject.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	template <typename StructType, typename PredicateType>
	bool ParseBackendStruct(const FString& Json, StructType& Out, PredicateType IsComplete)
	{
		// Into a copy, so a response that is not what was expected (a refusal, say) leaves Out alone.
		StructType Parsed;
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, Object) || !Object.IsValid()
			|| !FJsonObjectConverter::JsonObjectToUStruct(Object.ToSharedRef(), &Parsed) || !IsComplete(Parsed))
		{
			return false;
		}
		Out = MoveTemp(Parsed);
		return true;
	}
}

bool FFPSBackendJson::Parse(const FString& Json, FFPSBackendMe& Out)
{
	return ParseBackendStruct(Json, Out, [](const FFPSBackendMe& Me) { return Me.AccountId != 0; });
}

bool FFPSBackendJson::Parse(const FString& Json, FFPSBackendPlayer& Out)
{
	return ParseBackendStruct(Json, Out, [](const FFPSBackendPlayer& Player) { return Player.AccountId != 0; });
}

bool FFPSBackendJson::Parse(const FString& Json, FFPSBackendAccountCreated& Out)
{
	return ParseBackendStruct(Json, Out, [](const FFPSBackendAccountCreated& Created) { return Created.AccountId != 0 && !Created.Secret.IsEmpty(); });
}

bool FFPSBackendJson::Parse(const FString& Json, FFPSBackendSession& Out)
{
	return ParseBackendStruct(Json, Out, [](const FFPSBackendSession& Session) { return !Session.Token.IsEmpty(); });
}

bool FFPSBackendJson::Parse(const FString& Json, FFPSBackendTicket& Out)
{
	return ParseBackendStruct(Json, Out, [](const FFPSBackendTicket& Ticket) { return !Ticket.Ticket.IsEmpty(); });
}

FText FFPSBackendJson::DescribeError(int32 StatusCode, const FString& Json)
{
	FFPSBackendError Error;
	if (ParseBackendStruct(Json, Error, [](const FFPSBackendError& Parsed) { return !Parsed.Message.IsEmpty(); }))
	{
		return FText::FromString(Error.Message);
	}
	return StatusCode == 0
		? INVTEXT("Could not reach the back end.")
		: FText::Format(INVTEXT("The back end refused ({0})."), FText::AsNumber(StatusCode, &FNumberFormattingOptions::DefaultNoGrouping()));
}

FString FFPSBackendJson::MakeBody(const TMap<FString, FString>& Strings, const TMap<FString, int64>& Numbers)
{
	FString Body;
	const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Body);
	Writer->WriteObjectStart();
	for (const TPair<FString, FString>& Field : Strings)
	{
		Writer->WriteValue(Field.Key, Field.Value);
	}
	for (const TPair<FString, int64>& Field : Numbers)
	{
		Writer->WriteValue(Field.Key, Field.Value);
	}
	Writer->WriteObjectEnd();
	Writer->Close();
	return Body;
}

FString FFPSBackendJson::CleanBaseUrl(const FString& Url)
{
	FString Clean = Url.TrimStartAndEnd();
	while (Clean.EndsWith(TEXT("/")))
	{
		Clean.LeftChopInline(1);
	}
	return Clean.StartsWith(TEXT("http://")) || Clean.StartsWith(TEXT("https://")) ? Clean : FString();
}
