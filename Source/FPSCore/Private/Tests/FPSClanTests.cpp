#include "Misc/AutomationTest.h"
#include "Backend/FPSBackendTypes.h"
#include "Clan/FPSClan.h"
#include "Command/FPSTeamRoster.h"
#include "Fitting/FPSProfileSave.h"
#include "Game/FPSMatchRules.h"
#include "Kismet/GameplayStatics.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSClanRulesTest, "FPS.Clan.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSClanRulesTest::RunTest(const FString& Parameters)
{
	// The same cases as ClanRulesMatchTheGame in the back end's tests: the two must agree.
	TestEqual(TEXT("name tidied"), FFPSClanRules::CleanName(TEXT("  Iron_   Lanterns!  ")), FString(TEXT("Iron Lanterns")));
	TestEqual(TEXT("name cut"), FFPSClanRules::CleanName(TEXT("A name far too long to be a clan name")).Len(), FFPSClanRules::MaxNameLength);
	TestEqual(TEXT("tag tidied"), FFPSClanRules::CleanTag(TEXT(" i-rn9x ")), FString(TEXT("IRN9")));
	TestTrue(TEXT("clean name is valid"), FFPSClanRules::IsValidName(TEXT("Iron Lanterns")));
	TestFalse(TEXT("short name"), FFPSClanRules::IsValidName(TEXT("Ab")));
	TestFalse(TEXT("unclean name"), FFPSClanRules::IsValidName(TEXT("Iron-Lanterns")));
	TestFalse(TEXT("short tag"), FFPSClanRules::IsValidTag(TEXT("I")));
	TestFalse(TEXT("lower-case tag"), FFPSClanRules::IsValidTag(TEXT("irn")));
	TestEqual(TEXT("invite code tidied"), FFPSClanRules::CleanInviteCode(TEXT(" abcdef-234567\n")), FString(TEXT("ABCDEF234567")));

	TestTrue(TEXT("can found once tidied"), FFPSClanRules::CanFound(TEXT(" Iron  Lanterns "), TEXT("irn")));
	TestFalse(TEXT("nothing usable in the name"), FFPSClanRules::CanFound(TEXT("!!"), TEXT("IRN")));
	TestFalse(TEXT("nothing usable in the tag"), FFPSClanRules::CanFound(TEXT("Iron Lanterns"), TEXT("-")));

	FFPSClanBadge Mine;
	Mine.ClanId = 7;
	Mine.Tag = TEXT("IRN");
	FFPSClanBadge Same = Mine;
	FFPSClanBadge Other = Mine;
	Other.ClanId = 8;
	TestTrue(TEXT("badge set"), Mine.IsSet());
	TestTrue(TEXT("same clan"), Mine.IsSameClan(Same));
	TestFalse(TEXT("same tag, another clan"), Mine.IsSameClan(Other));
	TestFalse(TEXT("no clan is nobody's clan"), FFPSClanBadge().IsSameClan(FFPSClanBadge()));

	TestEqual(TEXT("tagged name"), FFPSClanRules::FormatPlayerName(TEXT("IRN"), TEXT("Ada")), FString(TEXT("[IRN] Ada")));
	TestEqual(TEXT("no tag"), FFPSClanRules::FormatPlayerName(FString(), TEXT("Ada")), FString(TEXT("Ada")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSBackendJsonTest, "FPS.Backend.Json",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSBackendJsonTest::RunTest(const FString& Parameters)
{
	// Responses as the service in Backend/ writes them: camel case, absent rather than null.
	FFPSBackendMe Me;
	TestTrue(TEXT("me, in a clan"), FFPSBackendJson::Parse(TEXT(
		"{\"accountId\":12,\"name\":\"Ada\",\"marks\":5150,\"clanFoundingPrice\":50000,"
		"\"clan\":{\"clanId\":3,\"name\":\"Iron Lanterns\",\"tag\":\"IRN\",\"role\":\"founder\",\"inviteCode\":\"ABCDEF234567\","
		"\"members\":[{\"accountId\":12,\"name\":\"Ada\",\"role\":\"founder\"},{\"accountId\":15,\"name\":\"Bea\",\"role\":\"member\"}]}}"), Me));
	TestEqual(TEXT("account"), Me.AccountId, static_cast<int64>(12));
	TestEqual(TEXT("name"), Me.Name, FString(TEXT("Ada")));
	TestEqual(TEXT("marks"), Me.Marks, static_cast<int64>(5150));
	TestEqual(TEXT("founding price"), Me.ClanFoundingPrice, static_cast<int64>(50000));
	TestTrue(TEXT("in a clan"), Me.Clan.IsSet());
	TestTrue(TEXT("as founder"), Me.Clan.IsFounder());
	TestEqual(TEXT("tag"), Me.Clan.Tag, FString(TEXT("IRN")));
	TestEqual(TEXT("invite code"), Me.Clan.InviteCode, FString(TEXT("ABCDEF234567")));
	TestEqual(TEXT("members"), Me.Clan.Members.Num(), 2);
	TestTrue(TEXT("founder first"), Me.Clan.Members.Num() == 2 && Me.Clan.Members[0].IsFounder() && !Me.Clan.Members[1].IsFounder());
	TestEqual(TEXT("member name"), Me.Clan.Members.Num() == 2 ? Me.Clan.Members[1].Name : FString(), FString(TEXT("Bea")));

	// Each answer replaces the last whole: leaving a clan must not leave the old one behind.
	TestTrue(TEXT("me, in none"), FFPSBackendJson::Parse(TEXT("{\"accountId\":12,\"name\":\"Ada\",\"marks\":5000,\"clanFoundingPrice\":50000}"), Me));
	TestFalse(TEXT("no clan"), Me.Clan.IsSet());
	TestEqual(TEXT("no members"), Me.Clan.Members.Num(), 0);

	const FFPSBackendMe Before = Me;
	TestFalse(TEXT("not JSON"), FFPSBackendJson::Parse(TEXT("<html>"), Me));
	TestFalse(TEXT("an error is not an account"), FFPSBackendJson::Parse(TEXT("{\"error\":\"not_logged_in\",\"message\":\"Log in first.\"}"), Me));
	TestEqual(TEXT("a bad answer changes nothing"), Me.Marks, Before.Marks);

	FFPSBackendPlayer Player;
	TestTrue(TEXT("redeemed ticket"), FFPSBackendJson::Parse(TEXT(
		"{\"accountId\":15,\"name\":\"Bea\",\"marks\":900,\"clan\":{\"clanId\":3,\"name\":\"Iron Lanterns\",\"tag\":\"IRN\"}}"), Player));
	TestEqual(TEXT("player account"), Player.AccountId, static_cast<int64>(15));
	TestEqual(TEXT("player marks"), Player.Marks, static_cast<int64>(900));
	TestEqual(TEXT("player clan"), Player.Clan.ClanId, static_cast<int64>(3));

	FFPSBackendAccountCreated Created;
	TestTrue(TEXT("new account"), FFPSBackendJson::Parse(TEXT("{\"accountId\":15,\"secret\":\"AB12\"}"), Created));
	TestEqual(TEXT("secret"), Created.Secret, FString(TEXT("AB12")));
	TestFalse(TEXT("an account needs a secret"), FFPSBackendJson::Parse(TEXT("{\"accountId\":15}"), Created));

	FFPSBackendSession Session;
	TestTrue(TEXT("session"), FFPSBackendJson::Parse(TEXT("{\"token\":\"CD34\",\"expiresIn\":43200}"), Session));
	FFPSBackendTicket Ticket;
	TestTrue(TEXT("ticket"), FFPSBackendJson::Parse(TEXT("{\"ticket\":\"EF56\"}"), Ticket));
	TestFalse(TEXT("no ticket"), FFPSBackendJson::Parse(TEXT("{}"), Ticket));

	TestEqual(TEXT("the back end's own words"),
		FFPSBackendJson::DescribeError(409, TEXT("{\"error\":\"tag_taken\",\"message\":\"There is already a clan with that tag.\"}")).ToString(),
		FString(TEXT("There is already a clan with that tag.")));
	TestEqual(TEXT("no answer"), FFPSBackendJson::DescribeError(0, FString()).ToString(), FString(TEXT("Could not reach the back end.")));
	TestTrue(TEXT("an answer that is not the back end's"), FFPSBackendJson::DescribeError(502, TEXT("<html>")).ToString().Contains(TEXT("502")));

	// Requests: a quote in a name must not end the string.
	const FString Body = FFPSBackendJson::MakeBody({ { TEXT("name"), TEXT("A \"quoted\" name") } }, { { TEXT("accountId"), 9007199254740000LL } });
	TestTrue(TEXT("string escaped"), Body.Contains(TEXT("\"name\":\"A \\\"quoted\\\" name\"")));
	TestTrue(TEXT("number whole"), Body.Contains(TEXT("\"accountId\":9007199254740000")));

	TestEqual(TEXT("address tidied"), FFPSBackendJson::CleanBaseUrl(TEXT(" http://127.0.0.1:5080/ ")), FString(TEXT("http://127.0.0.1:5080")));
	TestEqual(TEXT("https"), FFPSBackendJson::CleanBaseUrl(TEXT("https://example.test/api")), FString(TEXT("https://example.test/api")));
	TestTrue(TEXT("not an address"), FFPSBackendJson::CleanBaseUrl(TEXT("localhost:5080")).IsEmpty());
	TestTrue(TEXT("none"), FFPSBackendJson::CleanBaseUrl(FString()).IsEmpty());

	// An account belongs to one back end, and the profile keeps it.
	FFPSBackendCredentials Credentials;
	TestFalse(TEXT("no account yet"), Credentials.IsSetFor(TEXT("http://127.0.0.1:5080")));
	Credentials.Url = TEXT("http://127.0.0.1:5080");
	Credentials.AccountId = 12;
	Credentials.Secret = TEXT("AB12");
	TestTrue(TEXT("account for this back end"), Credentials.IsSetFor(TEXT("http://127.0.0.1:5080")));
	TestFalse(TEXT("not for another"), Credentials.IsSetFor(TEXT("https://example.test")));

	UFPSProfileSave* Profile = NewObject<UFPSProfileSave>();
	Profile->Backend = Credentials;
	TArray<uint8> Bytes;
	TestTrue(TEXT("serialise"), UGameplayStatics::SaveGameToMemory(Profile, Bytes));
	const UFPSProfileSave* Loaded = Cast<UFPSProfileSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
	if (TestNotNull(TEXT("deserialise"), Loaded))
	{
		TestTrue(TEXT("account round trip"), Loaded->Backend.IsSetFor(Credentials.Url) && Loaded->Backend.Secret == Credentials.Secret);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSClanGroupingTest, "FPS.Clan.Grouping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSClanGroupingTest::RunTest(const FString& Parameters)
{
	// Sides: to the clan if balance allows, otherwise wherever anyone else would go.
	TestEqual(TEXT("nobody to follow: the smaller side"), FFPSTeamBalance::PickAutoWithCompanions({ 3, 2 }, 16, { 0, 0 }, 2), 1);
	TestEqual(TEXT("follows the clan to the larger side"), FFPSTeamBalance::PickAutoWithCompanions({ 3, 2 }, 16, { 1, 0 }, 2), 0);
	TestEqual(TEXT("balance comes first"), FFPSTeamBalance::PickAutoWithCompanions({ 4, 2 }, 16, { 3, 0 }, 2), 1);
	TestEqual(TEXT("a full side cannot be followed"), FFPSTeamBalance::PickAutoWithCompanions({ 16, 15 }, 16, { 5, 0 }, 2), 1);
	TestEqual(TEXT("split clan: the larger part"), FFPSTeamBalance::PickAutoWithCompanions({ 5, 5 }, 16, { 1, 3 }, 2), 1);
	TestEqual(TEXT("evenly split clan: the smaller side"), FFPSTeamBalance::PickAutoWithCompanions({ 6, 5 }, 16, { 2, 2 }, 2), 1);
	TestEqual(TEXT("larger part out of reach: the other part"), FFPSTeamBalance::PickAutoWithCompanions({ 6, 4 }, 16, { 3, 1 }, 2), 1);
	TestEqual(TEXT("all full"), FFPSTeamBalance::PickAutoWithCompanions({ 16, 16 }, 16, { 4, 0 }, 2), INDEX_NONE);
	TestEqual(TEXT("no counts for the clan"), FFPSTeamBalance::PickAutoWithCompanions({ 3, 2 }, 16, {}, 2), 1);

	// Squads: two squads of three.
	FFPSTeamRoster Roster;
	Roster.Init(FFPSCommandStructure::ForTeamSize(6, 3));
	int32 Squad = INDEX_NONE;
	Roster.AddPlayer(1, Squad);
	Roster.AddPlayer(2, Squad);
	TestEqual(TEXT("fills the first squad"), Squad, 0);
	Roster.MovePlayer(2, 1);

	const int32 ClanOfTwo[] = { 2, 99 };
	TestTrue(TEXT("add a clan mate"), Roster.AddPlayer(3, Squad, ClanOfTwo));
	TestEqual(TEXT("joins the clan mate's squad"), Squad, 1);
	TestEqual(TEXT("without taking it over"), Roster.Squads[1].LeaderId, 2);

	const int32 ClanOfThree[] = { 2, 3 };
	TestTrue(TEXT("another"), Roster.AddPlayer(4, Squad, ClanOfThree));
	TestEqual(TEXT("the squad with the most of them"), Squad, 1);
	TestTrue(TEXT("their squad is full"), Roster.AddPlayer(5, Squad, ClanOfThree));
	TestEqual(TEXT("so the first with room"), Squad, 0);
	TestTrue(TEXT("no clan"), Roster.AddPlayer(6, Squad));
	TestEqual(TEXT("first with room"), Squad, 0);
	TestFalse(TEXT("team full"), Roster.AddPlayer(7, Squad, ClanOfThree));
	return true;
}

#endif
