#include "Misc/AutomationTest.h"
#include "Economy/FPSEconomy.h"
#include "Fitting/FPSCatalog.h"
#include "Fitting/FPSFittingTypes.h"
#include "Fitting/FPSProfileSave.h"
#include "Game/FPSFactionDef.h"
#include "Kismet/GameplayStatics.h"
#include "Game/FPSMatchMode.h"
#include "Game/FPSMatchRules.h"
#include "Game/FPSTravel.h"
#include "UI/FPSMenuTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSTeamBalanceTest, "FPS.Match.Balance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSTeamBalanceTest::RunTest(const FString& Parameters)
{
	const int32 None = INDEX_NONE;

	TestTrue(TEXT("empty match: either side"), FFPSTeamBalance::CanJoin({ 0, 0 }, 16, 0, None, 2));
	TestTrue(TEXT("one ahead is fine"), FFPSTeamBalance::CanJoin({ 1, 0 }, 16, 0, None, 2));
	TestFalse(TEXT("three ahead is refused"), FFPSTeamBalance::CanJoin({ 2, 0 }, 16, 0, None, 2));
	TestTrue(TEXT("the smaller side is always open"), FFPSTeamBalance::CanJoin({ 2, 0 }, 16, 1, None, 2));
	TestTrue(TEXT("no limit"), FFPSTeamBalance::CanJoin({ 9, 0 }, 16, 0, None, 0));

	TestFalse(TEXT("full team"), FFPSTeamBalance::CanJoin({ 16, 15 }, 16, 0, None, 2));
	TestFalse(TEXT("bad index"), FFPSTeamBalance::CanJoin({ 0, 0 }, 16, 2, None, 2));
	TestFalse(TEXT("already on it"), FFPSTeamBalance::CanJoin({ 1, 0 }, 16, 0, 0, 2));

	// Switching: the player leaves their old side, which counts against the move.
	TestTrue(TEXT("switch to the smaller side"), FFPSTeamBalance::CanJoin({ 5, 3 }, 16, 1, 0, 2));
	TestFalse(TEXT("switch from an even match"), FFPSTeamBalance::CanJoin({ 4, 4 }, 16, 1, 0, 1));
	TestTrue(TEXT("switch from an even match, limit 2"), FFPSTeamBalance::CanJoin({ 4, 4 }, 16, 1, 0, 2));
	TestFalse(TEXT("switch to the larger side"), FFPSTeamBalance::CanJoin({ 4, 5 }, 16, 1, 0, 2));

	// Three teams: measured against the smallest of the others.
	TestFalse(TEXT("three teams, one empty"), FFPSTeamBalance::CanJoin({ 2, 5, 0 }, 16, 0, None, 2));
	TestTrue(TEXT("three teams, level"), FFPSTeamBalance::CanJoin({ 2, 5, 2 }, 16, 0, None, 2));

	TestEqual(TEXT("auto: smallest"), FFPSTeamBalance::PickAuto({ 3, 2 }, 16), 1);
	TestEqual(TEXT("auto: tie goes to the first"), FFPSTeamBalance::PickAuto({ 2, 2 }, 16), 0);
	TestEqual(TEXT("auto: skips a full team"), FFPSTeamBalance::PickAuto({ 16, 16, 5 }, 16), 2);
	TestEqual(TEXT("auto: all full"), FFPSTeamBalance::PickAuto({ 16, 16 }, 16), None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSMatchModesTest, "FPS.Match.Modes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSMatchModesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("16 a side"), FFPSMatchModes::ForTeamSize(16), EFPSMatchMode::TeamDeathmatch);
	TestEqual(TEXT("32 a side"), FFPSMatchModes::ForTeamSize(32), EFPSMatchMode::KingOfTheHill);
	TestEqual(TEXT("64 a side"), FFPSMatchModes::ForTeamSize(64), EFPSMatchMode::Domination);
	TestEqual(TEXT("a small test match"), FFPSMatchModes::ForTeamSize(1), EFPSMatchMode::TeamDeathmatch);

	EFPSMatchMode Mode = EFPSMatchMode::TeamDeathmatch;
	TestTrue(TEXT("parse koth"), FFPSMatchModes::Parse(TEXT("koth"), Mode));
	TestEqual(TEXT("koth"), Mode, EFPSMatchMode::KingOfTheHill);
	TestTrue(TEXT("parse attack/defend"), FFPSMatchModes::Parse(TEXT("AttackDefend"), Mode));
	TestEqual(TEXT("attack/defend"), Mode, EFPSMatchMode::AttackDefend);
	TestFalse(TEXT("parse nonsense"), FFPSMatchModes::Parse(TEXT("ctf"), Mode));
	TestEqual(TEXT("a failed parse leaves the mode alone"), Mode, EFPSMatchMode::AttackDefend);

	TestFalse(TEXT("tdm has no score"), FFPSMatchModes::UsesScore(EFPSMatchMode::TeamDeathmatch));
	TestFalse(TEXT("tdm has no objectives"), FFPSMatchModes::UsesObjectives(EFPSMatchMode::TeamDeathmatch));
	TestTrue(TEXT("koth scores"), FFPSMatchModes::UsesScore(EFPSMatchMode::KingOfTheHill));
	TestTrue(TEXT("domination scores"), FFPSMatchModes::UsesScore(EFPSMatchMode::Domination));
	TestFalse(TEXT("attack/defend has no score"), FFPSMatchModes::UsesScore(EFPSMatchMode::AttackDefend));
	TestTrue(TEXT("attack/defend has objectives"), FFPSMatchModes::UsesObjectives(EFPSMatchMode::AttackDefend));

	TestEqual(TEXT("nobody at the limit"), FFPSMatchModes::FindScoreWinner({ 99, 50 }, 100), INDEX_NONE);
	TestEqual(TEXT("first to the limit"), FFPSMatchModes::FindScoreWinner({ 50, 100 }, 100), 1);
	TestEqual(TEXT("level at the limit plays on"), FFPSMatchModes::FindScoreWinner({ 100, 100 }, 100), INDEX_NONE);
	TestEqual(TEXT("then the leader wins"), FFPSMatchModes::FindScoreWinner({ 101, 100 }, 100), 0);
	TestEqual(TEXT("no teams"), FFPSMatchModes::FindScoreWinner({}, 100), INDEX_NONE);

	TestEqual(TEXT("hill: no objectives"), FFPSMatchModes::PickHill({}), INDEX_NONE);
	TestEqual(TEXT("hill: the middle of three"), FFPSMatchModes::PickHill({ FVector(0., 0., 0.), FVector(5000., 0., 0.), FVector(10000., 0., 0.) }), 1);
	TestEqual(TEXT("hill: a tie goes to the first"), FFPSMatchModes::PickHill({ FVector(0., 0., 0.), FVector(5000., 0., 0.) }), 0);

	// One player takes 10 seconds; extra players help up to the cap.
	const uint8 NoTeam = FFPSCaptureState::NoTeam;
	FFPSCaptureState Point;
	TestFalse(TEXT("half way"), Point.Advance(0, 1, false, 5.f, 10.f, 3));
	TestEqual(TEXT("still neutral"), Point.OwnerTeamId, NoTeam);
	TestEqual(TEXT("team 0 is capturing"), Point.CapturingTeamId, static_cast<uint8>(0));
	TestEqual(TEXT("progress"), Point.Progress, 0.5f);

	TestFalse(TEXT("contested freezes"), Point.Advance(NoTeam, 0, true, 5.f, 10.f, 3));
	TestEqual(TEXT("frozen progress"), Point.Progress, 0.5f);

	TestFalse(TEXT("the other side undoes it first"), Point.Advance(1, 1, false, 2.f, 10.f, 3));
	TestEqual(TEXT("worn down"), Point.Progress, 0.3f, 0.001f);
	TestEqual(TEXT("still team 0's progress"), Point.CapturingTeamId, static_cast<uint8>(0));
	TestFalse(TEXT("down to nothing"), Point.Advance(1, 1, false, 5.f, 10.f, 3));
	TestEqual(TEXT("now team 1's capture"), Point.CapturingTeamId, static_cast<uint8>(1));

	TestTrue(TEXT("five players count as three"), Point.Advance(1, 5, false, 4.f, 10.f, 3));
	TestEqual(TEXT("team 1 owns it"), Point.OwnerTeamId, static_cast<uint8>(1));
	TestEqual(TEXT("progress starts again"), Point.Progress, 0.f);

	TestFalse(TEXT("the owner standing on it does nothing"), Point.Advance(1, 3, false, 60.f, 10.f, 3));
	TestEqual(TEXT("still team 1's"), Point.OwnerTeamId, static_cast<uint8>(1));

	Point.Advance(0, 1, false, 5.f, 10.f, 3);
	TestFalse(TEXT("an empty point loses progress"), Point.Advance(NoTeam, 0, false, 2.f, 10.f, 3));
	TestEqual(TEXT("decayed"), Point.Progress, 0.3f, 0.001f);
	TestFalse(TEXT("the owner clears it"), Point.Advance(1, 1, false, 10.f, 10.f, 3));
	TestEqual(TEXT("nobody is capturing"), Point.CapturingTeamId, NoTeam);

	TestTrue(TEXT("and it can be retaken"), Point.Advance(0, 1, false, 10.f, 10.f, 3));
	TestEqual(TEXT("team 0 owns it"), Point.OwnerTeamId, static_cast<uint8>(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSSpawnRulesTest, "FPS.Match.SpawnRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSSpawnRulesTest::RunTest(const FString& Parameters)
{
	const uint8 Teamless = 255;

	FFPSSpawnPointInfo Base;
	TestTrue(TEXT("base: anyone on a team"), FFPSSpawnRules::CanUse(Base, 0, 1, 7));
	TestFalse(TEXT("base: not without a team"), FFPSSpawnRules::CanUse(Base, Teamless, INDEX_NONE, 7));

	FFPSSpawnPointInfo Rally;
	Rally.Kind = EFPSSpawnKind::RallyPoint;
	Rally.TeamId = 0;
	Rally.SquadIndex = 1;
	TestTrue(TEXT("rally: its squad"), FFPSSpawnRules::CanUse(Rally, 0, 1, 7));
	TestFalse(TEXT("rally: another squad"), FFPSSpawnRules::CanUse(Rally, 0, 0, 7));
	TestFalse(TEXT("rally: the enemy squad with the same index"), FFPSSpawnRules::CanUse(Rally, 1, 1, 7));

	FFPSSpawnPointInfo Beacon;
	Beacon.Kind = EFPSSpawnKind::Beacon;
	Beacon.TeamId = 0;
	Beacon.SquadIndex = 1;
	Beacon.OwnerPlayerId = 7;
	TestTrue(TEXT("beacon: its owner"), FFPSSpawnRules::CanUse(Beacon, 0, 1, 7));
	TestTrue(TEXT("beacon: owner after changing squad"), FFPSSpawnRules::CanUse(Beacon, 0, 0, 7));
	TestTrue(TEXT("beacon: a squad mate"), FFPSSpawnRules::CanUse(Beacon, 0, 1, 8));
	TestFalse(TEXT("beacon: a team mate in another squad"), FFPSSpawnRules::CanUse(Beacon, 0, 0, 8));
	TestFalse(TEXT("beacon: the enemy"), FFPSSpawnRules::CanUse(Beacon, 1, 1, 8));

	// A beacon whose owner has not replicated yet is offered to nobody.
	FFPSSpawnPointInfo Orphan;
	Orphan.Kind = EFPSSpawnKind::Beacon;
	Orphan.TeamId = 0;
	TestFalse(TEXT("beacon: unknown owner"), FFPSSpawnRules::CanUse(Orphan, 0, INDEX_NONE, INDEX_NONE));

	TestTrue(TEXT("deploy: ready"), FFPSSpawnRules::CanDeployNow(true, true, false, 10.0, 10.0));
	TestFalse(TEXT("deploy: still waiting"), FFPSSpawnRules::CanDeployNow(true, true, false, 9.9, 10.0));
	TestFalse(TEXT("deploy: already alive"), FFPSSpawnRules::CanDeployNow(true, true, true, 20.0, 10.0));
	TestFalse(TEXT("deploy: no team"), FFPSSpawnRules::CanDeployNow(true, false, false, 20.0, 10.0));
	TestFalse(TEXT("deploy: match not running"), FFPSSpawnRules::CanDeployNow(false, true, false, 20.0, 10.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSMenuFlowTest, "FPS.UI.MenuFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSMenuFlowTest::RunTest(const FString& Parameters)
{
	FFPSMenuFlowState State;
	TestEqual(TEXT("nothing has arrived yet"), FPSMenuFlow::GetRequiredScreen(State), EFPSMenuScreen::None);

	State.bReady = true;
	TestEqual(TEXT("no team"), FPSMenuFlow::GetRequiredScreen(State), EFPSMenuScreen::FactionSelect);

	State.bHasTeam = true;
	TestEqual(TEXT("team, no pawn"), FPSMenuFlow::GetRequiredScreen(State), EFPSMenuScreen::Deploy);

	State.bHasPawn = true;
	TestEqual(TEXT("playing"), FPSMenuFlow::GetRequiredScreen(State), EFPSMenuScreen::None);

	State.bHasPawn = false;
	State.bMatchEnded = true;
	TestEqual(TEXT("match over"), FPSMenuFlow::GetRequiredScreen(State), EFPSMenuScreen::None);

	State = FFPSMenuFlowState();
	State.bReady = true;
	State.bAutoDeploy = true;
	TestEqual(TEXT("auto-deploy never shows a menu"), FPSMenuFlow::GetRequiredScreen(State), EFPSMenuScreen::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSFactionsTest, "FPS.Match.Factions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSFactionsTest::RunTest(const FString& Parameters)
{
	const TArray<TObjectPtr<UFPSFactionDef>>& Factions = UFPSBuiltInFactions::Get();
	TestTrue(TEXT("enough for a two-sided match"), Factions.Num() >= 2);

	TSet<FName> Ids;
	for (const UFPSFactionDef* Faction : Factions)
	{
		if (TestNotNull(TEXT("faction"), Faction))
		{
			TestFalse(TEXT("has an id"), Faction->FactionId.IsNone());
			TestFalse(TEXT("has a name"), Faction->DisplayName.IsEmpty());
			Ids.Add(Faction->FactionId);
		}
	}
	TestEqual(TEXT("ids are unique"), Ids.Num(), Factions.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSTravelTest, "FPS.Travel.URLs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSTravelTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("host 16"), FFPSTravel::BuildHostURL(TEXT("/Game/Maps/TestRange"), 16), FString(TEXT("/Game/Maps/TestRange?listen?TeamSize=16")));
	TestEqual(TEXT("host 64"), FFPSTravel::BuildHostURL(TEXT("/Game/Maps/TestRange"), 64), FString(TEXT("/Game/Maps/TestRange?listen?TeamSize=64")));

	TestEqual(TEXT("16v16 map"), FString(FFPSTravel::GetMatchMap(16)), FString(TEXT("/Game/Maps/Shipyard")));
	TestEqual(TEXT("64v64 map"), FString(FFPSTravel::GetMatchMap(64)), FString(TEXT("/Game/Maps/TestRange")));

	FString URL;
	TestTrue(TEXT("ipv4"), FFPSTravel::ParseJoinAddress(TEXT("192.168.1.20"), URL));
	TestEqual(TEXT("ipv4 unchanged"), URL, FString(TEXT("192.168.1.20")));
	TestTrue(TEXT("ipv4 with port, padded"), FFPSTravel::ParseJoinAddress(TEXT("  10.0.0.5:7778 "), URL));
	TestEqual(TEXT("trimmed"), URL, FString(TEXT("10.0.0.5:7778")));
	TestTrue(TEXT("host name"), FFPSTravel::ParseJoinAddress(TEXT("my-server.example.net"), URL));
	TestTrue(TEXT("ipv6"), FFPSTravel::ParseJoinAddress(TEXT("[::1]:7777"), URL));

	TestFalse(TEXT("empty"), FFPSTravel::ParseJoinAddress(TEXT(""), URL));
	TestFalse(TEXT("blank"), FFPSTravel::ParseJoinAddress(TEXT("   "), URL));
	TestFalse(TEXT("url options"), FFPSTravel::ParseJoinAddress(TEXT("127.0.0.1?game=Menu"), URL));
	TestFalse(TEXT("a map"), FFPSTravel::ParseJoinAddress(TEXT("/Game/Maps/TestRange"), URL));
	TestFalse(TEXT("spaces inside"), FFPSTravel::ParseJoinAddress(TEXT("127.0.0.1 extra"), URL));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSCatalogTest, "FPS.Fitting.Catalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSCatalogTest::RunTest(const FString& Parameters)
{
	const UFPSCatalog& Catalog = UFPSCatalog::Get();

	// Every definition has an id that finds it again.
	TestTrue(TEXT("several frames"), Catalog.GetFrames().Num() >= 3);
	TSet<FName> Ids;
	for (UFPSFrameDef* Frame : Catalog.GetFrames())
	{
		const FName Id = Catalog.GetId(Frame);
		TestFalse(TEXT("frame has an id"), Id.IsNone());
		TestEqual(TEXT("frame id finds it"), Catalog.FindFrame(Id), Frame);
		TestFalse(TEXT("frame has a name"), Frame->DisplayName.IsEmpty());
		Ids.Add(Id);
	}
	int32 NumModules = 0;
	for (const EFPSSlotType Type : { EFPSSlotType::Primary, EFPSSlotType::Sidearm, EFPSSlotType::Grenade,
		EFPSSlotType::Equipment, EFPSSlotType::High, EFPSSlotType::Low })
	{
		for (UFPSModuleDef* Module : Catalog.GetModules(Type))
		{
			const FName Id = Catalog.GetId(Module);
			TestEqual(TEXT("listed under its own slot type"), Module->SlotType, Type);
			TestFalse(TEXT("module has an id"), Id.IsNone());
			TestEqual(TEXT("module id finds it"), Catalog.FindModule(Id), Module);
			Ids.Add(Id);
			++NumModules;
		}
	}
	TestEqual(TEXT("ids are unique"), Ids.Num(), Catalog.GetFrames().Num() + NumModules);
	TestTrue(TEXT("a choice of weapon"), Catalog.GetModules(EFPSSlotType::Primary).Num() >= 2);
	TestNull(TEXT("a frame id is not a module"), Catalog.FindModule(TEXT("Frame.Militia")));

	// Starter fittings survive the trip to ids and back.
	for (const FFPSNamedFitting& Starter : UFPSFittingLibrary::GetStarterFittings())
	{
		const FFPSFittingSpec Spec = Catalog.MakeSpec(Starter.Fitting);
		FFPSFitting Back;
		TestTrue(TEXT("starter resolves"), Catalog.ResolveSpec(Spec, Back));
		TestEqual(TEXT("same frame"), Back.Frame.Get(), Starter.Fitting.Frame.Get());
		TestEqual(TEXT("same modules"), Back.Modules.Num(), Starter.Fitting.Modules.Num());
		TestTrue(TEXT("same spec"), Catalog.MakeSpec(Back) == Spec);
	}

	// An id the catalogue does not know is reported and left out.
	FFPSFittingSpec Stale;
	Stale.FrameId = TEXT("Frame.Militia");
	Stale.ModuleIds = { TEXT("Weapon.MilitiaRifle"), TEXT("Module.Removed") };
	FFPSFitting Partial;
	int32 Missing = 0;
	TestFalse(TEXT("stale id fails"), Catalog.ResolveSpec(Stale, Partial, &Missing));
	TestEqual(TEXT("one missing"), Missing, 1);
	TestEqual(TEXT("the rest is kept"), Partial.Modules.Num(), 1);

	// The new gear makes fittings the budgets actually constrain.
	auto Fit = [&Catalog](const TCHAR* FrameId, std::initializer_list<const TCHAR*> ModuleIds)
	{
		FFPSFittingSpec Spec;
		Spec.FrameId = FrameId;
		for (const TCHAR* ModuleId : ModuleIds)
		{
			Spec.ModuleIds.Add(ModuleId);
		}
		FFPSFitting Fitting;
		Catalog.ResolveSpec(Spec, Fitting);
		return Fitting;
	};
	TestEqual(TEXT("light fitting"), UFPSFittingLibrary::ValidateFitting(
		Fit(TEXT("Frame.Pathfinder"), { TEXT("Weapon.Longarm"), TEXT("Equip.Scanner"), TEXT("Module.ShieldExtender"), TEXT("Module.ArmourPlate") })),
		EFPSFittingError::None);
	TestEqual(TEXT("heavy fitting"), UFPSFittingLibrary::ValidateFitting(
		Fit(TEXT("Frame.Bulwark"), { TEXT("Weapon.MilitiaRifle"), TEXT("Equip.AmmoKit"), TEXT("Module.ArmourPlate"), TEXT("Module.ArmourPlate"), TEXT("Module.ArmourPlate") })),
		EFPSFittingError::None);
	TestEqual(TEXT("light frame cannot run two boosters"), UFPSFittingLibrary::ValidateFitting(
		Fit(TEXT("Frame.Pathfinder"), { TEXT("Weapon.MilitiaRifle"), TEXT("Equip.Scanner"), TEXT("Equip.AmmoKit"), TEXT("Module.ShieldBooster"), TEXT("Module.ShieldBooster") })),
		EFPSFittingError::ProcessorExceeded);
	TestEqual(TEXT("heavy frame runs out of power"), UFPSFittingLibrary::ValidateFitting(
		Fit(TEXT("Frame.Bulwark"), { TEXT("Weapon.MilitiaRifle"), TEXT("Equip.AmmoKit"), TEXT("Module.ReactivePlate"), TEXT("Module.ReactivePlate"), TEXT("Module.ReactivePlate") })),
		EFPSFittingError::PowerExceeded);
	TestEqual(TEXT("heavy frame has one equipment slot"), UFPSFittingLibrary::ValidateFitting(
		Fit(TEXT("Frame.Bulwark"), { TEXT("Equip.AmmoKit"), TEXT("Equip.Scanner") })),
		EFPSFittingError::TooManyInSlot);

	const FFPSFitting Mk2 = Fit(TEXT("Frame.Militia"), { TEXT("Weapon.MilitiaRifle"), TEXT("Module.ShieldBoosterMk2") });
	TestEqual(TEXT("tier 2 with no cap"), UFPSFittingLibrary::ValidateFitting(Mk2), EFPSFittingError::None);
	TestEqual(TEXT("tier 2 in a tier 1 match"), UFPSFittingLibrary::ValidateFitting(Mk2, 1), EFPSFittingError::TierCapExceeded);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSFittingDraftTest, "FPS.Fitting.Draft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSFittingDraftTest::RunTest(const FString& Parameters)
{
	const UFPSCatalog& Catalog = UFPSCatalog::Get();
	UFPSFrameDef* Militia = Catalog.FindFrame(TEXT("Frame.Militia"));
	UFPSFrameDef* Bulwark = Catalog.FindFrame(TEXT("Frame.Bulwark"));
	UFPSModuleDef* Rifle = Catalog.FindModule(TEXT("Weapon.MilitiaRifle"));
	UFPSModuleDef* Plate = Catalog.FindModule(TEXT("Module.ArmourPlate"));
	UFPSModuleDef* Extender = Catalog.FindModule(TEXT("Module.ShieldExtender"));
	if (!TestNotNull(TEXT("militia"), Militia) || !TestNotNull(TEXT("bulwark"), Bulwark) || !TestNotNull(TEXT("rifle"), Rifle)
		|| !TestNotNull(TEXT("plate"), Plate) || !TestNotNull(TEXT("extender"), Extender))
	{
		return false;
	}

	FFPSFittingDraft Draft;
	TestEqual(TEXT("empty draft has no slots"), Draft.Slots.Num(), 0);
	TestNull(TEXT("empty draft has no frame"), Draft.ToFitting().Frame.Get());

	// One entry per slot the frame has: 1 + 1 + 1 + 2 + 1 + 1.
	Draft.Load(UFPSFittingLibrary::GetStarterFitting());
	TestEqual(TEXT("militia slots"), Draft.Slots.Num(), 7);
	TestEqual(TEXT("first slot is the primary"), Draft.Slots[0].Type, EFPSSlotType::Primary);
	TestEqual(TEXT("rifle in the primary"), Draft.Slots[0].Module, Rifle);
	TestEqual(TEXT("starter modules kept"), Draft.ToFitting().Modules.Num(), 3);

	const int32 High = Draft.Slots.IndexOfByPredicate([](const FFPSFittingDraft::FSlot& Slot) { return Slot.Type == EFPSSlotType::High; });
	const int32 Low = Draft.Slots.IndexOfByPredicate([](const FFPSFittingDraft::FSlot& Slot) { return Slot.Type == EFPSSlotType::Low; });
	TestFalse(TEXT("wrong slot type refused"), Draft.SetModule(High, Plate));
	TestFalse(TEXT("bad index refused"), Draft.SetModule(99, Plate));
	TestTrue(TEXT("fill high"), Draft.SetModule(High, Extender));
	TestTrue(TEXT("fill low"), Draft.SetModule(Low, Plate));
	TestEqual(TEXT("five modules"), Draft.ToFitting().Modules.Num(), 5);
	TestEqual(TEXT("valid"), UFPSFittingLibrary::ValidateFitting(Draft.ToFitting()), EFPSFittingError::None);

	// The heavy frame has one equipment slot, so the second piece of equipment is dropped.
	Draft.SetFrame(Bulwark);
	TestEqual(TEXT("bulwark slots"), Draft.Slots.Num(), 8);
	TestEqual(TEXT("one equipment dropped"), Draft.ToFitting().Modules.Num(), 4);
	TestEqual(TEXT("still valid"), UFPSFittingLibrary::ValidateFitting(Draft.ToFitting()), EFPSFittingError::None);

	TestTrue(TEXT("empty a slot"), Draft.SetModule(0, nullptr));
	TestEqual(TEXT("three modules"), Draft.ToFitting().Modules.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSProfileSaveTest, "FPS.Fitting.Profile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSProfileSaveTest::RunTest(const FString& Parameters)
{
	const UFPSCatalog& Catalog = UFPSCatalog::Get();
	const FFPSFittingSpec Starter = Catalog.MakeSpec(UFPSFittingLibrary::GetStarterFitting());

	UFPSProfileSave* Profile = NewObject<UFPSProfileSave>();
	TestFalse(TEXT("blank name refused"), Profile->SetFitting(TEXT("   "), Starter));
	TestTrue(TEXT("add"), Profile->SetFitting(TEXT("  Line Rifleman "), Starter));
	TestEqual(TEXT("name trimmed"), Profile->Fittings[0].Name, FString(TEXT("Line Rifleman")));
	TestEqual(TEXT("found ignoring case"), Profile->FindFitting(TEXT("line rifleman")), 0);

	FFPSFittingSpec Stale = Starter;
	Stale.ModuleIds.Add(TEXT("Module.Removed"));
	TestTrue(TEXT("same name replaces"), Profile->SetFitting(TEXT("LINE RIFLEMAN"), Stale));
	TestEqual(TEXT("still one"), Profile->Fittings.Num(), 1);
	TestTrue(TEXT("second"), Profile->SetFitting(TEXT("A name far too long to fit on a button"), Starter));
	TestEqual(TEXT("name cut"), Profile->Fittings[1].Name.Len(), UFPSProfileSave::MaxFittingNameLength);
	Profile->LastJoinAddress = TEXT("10.0.0.5:7777");
	Profile->Marks = 12345;

	// Through the same serialisation a save slot uses.
	TArray<uint8> Bytes;
	TestTrue(TEXT("serialise"), UGameplayStatics::SaveGameToMemory(Profile, Bytes));
	const UFPSProfileSave* Loaded = Cast<UFPSProfileSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
	if (!TestNotNull(TEXT("deserialise"), Loaded))
	{
		return false;
	}
	TestEqual(TEXT("fittings"), Loaded->Fittings.Num(), 2);
	TestEqual(TEXT("address"), Loaded->LastJoinAddress, FString(TEXT("10.0.0.5:7777")));
	TestEqual(TEXT("marks"), Loaded->Marks, 12345);
	TestTrue(TEXT("spec round trip"), Loaded->Fittings[1].Spec == Starter);

	// A fitting naming something that is gone loads, but does not resolve cleanly.
	FFPSFitting Fitting;
	int32 Missing = 0;
	TestFalse(TEXT("stale fitting flagged"), Catalog.ResolveSpec(Loaded->Fittings[0].Spec, Fitting, &Missing));
	TestEqual(TEXT("one missing"), Missing, 1);

	TestTrue(TEXT("remove"), Profile->RemoveFitting(TEXT("line rifleman")));
	TestFalse(TEXT("remove again"), Profile->RemoveFitting(TEXT("line rifleman")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSEconomyWalletTest, "FPS.Economy.Wallet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSEconomyWalletTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("free is affordable with nothing"), FFPSEconomy::CanAfford(0, 0));
	TestTrue(TEXT("exact balance is enough"), FFPSEconomy::CanAfford(500, 500));
	TestFalse(TEXT("one short is not"), FFPSEconomy::CanAfford(499, 500));

	int32 Balance = 1000;
	TestTrue(TEXT("spend"), FFPSEconomy::TrySpend(Balance, 600));
	TestEqual(TEXT("charged"), Balance, 400);
	TestFalse(TEXT("cannot overspend"), FFPSEconomy::TrySpend(Balance, 600));
	TestEqual(TEXT("a refused spend takes nothing"), Balance, 400);
	TestTrue(TEXT("a negative price is free"), FFPSEconomy::TrySpend(Balance, -50));
	TestEqual(TEXT("and pays nothing out"), Balance, 400);

	TestEqual(TEXT("earn"), FFPSEconomy::Add(400, FFPSEconomy::KillReward), 400 + FFPSEconomy::KillReward);
	TestEqual(TEXT("a charge stops at zero"), FFPSEconomy::Add(100, -250), 0);
	TestEqual(TEXT("capped, without overflowing"), FFPSEconomy::Add(FFPSEconomy::MaxBalance, MAX_int32), FFPSEconomy::MaxBalance);
	TestEqual(TEXT("a negative report is nothing"), FFPSEconomy::ClampBalance(-5), 0);
	TestEqual(TEXT("an absurd report is capped"), FFPSEconomy::ClampBalance(MAX_int64), FFPSEconomy::MaxBalance);

	TestTrue(TEXT("winning pays more"), FFPSEconomy::GetMatchPayout(true) > FFPSEconomy::GetMatchPayout(false));
	TestTrue(TEXT("losing still pays"), FFPSEconomy::GetMatchPayout(false) > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSEconomyPricesTest, "FPS.Economy.Prices",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSEconomyPricesTest::RunTest(const FString& Parameters)
{
	// Nobody can be priced out of playing.
	for (const FFPSNamedFitting& Starter : UFPSFittingLibrary::GetStarterFittings())
	{
		TestEqual(*FString::Printf(TEXT("%s is free"), *Starter.Name.ToString()), UFPSFittingLibrary::GetFittingPrice(Starter.Fitting), 0);
	}

	// A new profile can afford the dearest frame with the dearest module in every slot.
	const UFPSCatalog& Catalog = UFPSCatalog::Get();
	int32 Dearest = 0;
	for (const UFPSFrameDef* Frame : Catalog.GetFrames())
	{
		int32 Price = Frame->Price;
		for (const TPair<EFPSSlotType, int32>& Slot : Frame->Slots)
		{
			int32 DearestModule = 0;
			for (const UFPSModuleDef* Module : Catalog.GetModules(Slot.Key))
			{
				DearestModule = FMath::Max(DearestModule, Module->Price);
			}
			Price += DearestModule * Slot.Value;
		}
		Dearest = FMath::Max(Dearest, Price);
	}
	TestTrue(TEXT("something has a price"), Dearest > 0);
	TestTrue(TEXT("a new profile can afford any fitting"), FFPSEconomy::CanAfford(FFPSEconomy::StartingBalance, Dearest));
	TestEqual(TEXT("a new profile has the starting balance"), NewObject<UFPSProfileSave>()->Marks, FFPSEconomy::StartingBalance);
	return true;
}

#endif
