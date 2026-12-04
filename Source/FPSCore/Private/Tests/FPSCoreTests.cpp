#include "Misc/AutomationTest.h"
#include "Command/FPSTeamRoster.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Command/FPSCommandCooldowns.h"
#include "Command/FPSCommandEffect.h"
#include "Fitting/FPSFittingTypes.h"
#include "Fitting/FPSWeaponDef.h"
#include "Fitting/FPSEquipmentDef.h"
#include "Deployable/FPSDeployable.h"
#include "Combat/FPSVitals.h"
#include "Player/FPSStamina.h"
#include "Fitting/FPSCatalog.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Game/FPSFactionDef.h"
#include "Player/FPSBodyAnimInstance.h"
#include "Player/FPSCharacterLook.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSCommandStructureTest, "FPS.Command.Structure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSCommandStructureTest::RunTest(const FString& Parameters)
{
	const FFPSCommandStructure S16 = FFPSCommandStructure::ForTeamSize(16);
	TestEqual(TEXT("16: platoons"), S16.PlatoonsPerCompany, 1);
	TestEqual(TEXT("16: squads per platoon"), S16.SquadsPerPlatoon, 2);
	TestEqual(TEXT("16: capacity"), S16.GetTeamCapacity(), 16);
	TestEqual(TEXT("16: highest tier"), S16.GetHighestTier(), EFPSCommandTier::Platoon);

	const FFPSCommandStructure S32 = FFPSCommandStructure::ForTeamSize(32);
	TestEqual(TEXT("32: platoons"), S32.PlatoonsPerCompany, 2);
	TestEqual(TEXT("32: squads per platoon"), S32.SquadsPerPlatoon, 2);
	TestEqual(TEXT("32: capacity"), S32.GetTeamCapacity(), 32);
	TestFalse(TEXT("32: no company leader"), S32.bHasCompanyLeader);
	TestEqual(TEXT("32: highest tier"), S32.GetHighestTier(), EFPSCommandTier::Platoon);

	const FFPSCommandStructure S64 = FFPSCommandStructure::ForTeamSize(64);
	TestEqual(TEXT("64: platoons"), S64.PlatoonsPerCompany, 2);
	TestEqual(TEXT("64: squads per platoon"), S64.SquadsPerPlatoon, 4);
	TestEqual(TEXT("64: capacity"), S64.GetTeamCapacity(), 64);
	TestTrue(TEXT("64: company leader"), S64.bHasCompanyLeader);
	TestEqual(TEXT("64: highest tier"), S64.GetHighestTier(), EFPSCommandTier::Company);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSTeamRosterTest, "FPS.Command.Roster",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSTeamRosterTest::RunTest(const FString& Parameters)
{
	// 2 platoons x 2 squads x 8 under a company leader. Player ids 100..131.
	FFPSCommandStructure WithCompany = FFPSCommandStructure::ForTeamSize(32);
	WithCompany.bHasCompanyLeader = true;
	FFPSTeamRoster Roster;
	Roster.Init(WithCompany);

	int32 Squad = INDEX_NONE;
	for (int32 Id = 100; Id < 132; ++Id)
	{
		TestTrue(TEXT("add"), Roster.AddPlayer(Id, Squad));
	}
	TestEqual(TEXT("last player lands in last squad"), Squad, 3);
	TestTrue(TEXT("full"), Roster.IsFull());
	TestFalse(TEXT("add to full team fails"), Roster.AddPlayer(999, Squad));
	TestFalse(TEXT("duplicate add fails"), Roster.AddPlayer(100, Squad));

	// First member leads each squad.
	TestTrue(TEXT("first member is squad leader"), Roster.HasAuthorityAt(100, EFPSCommandTier::Squad));
	TestFalse(TEXT("ordinary member has no authority"), Roster.HasAuthorityAt(101, EFPSCommandTier::Squad));
	TestFalse(TEXT("squad leader has no platoon authority"), Roster.HasAuthorityAt(100, EFPSCommandTier::Platoon));

	// Platoon leader must belong to the platoon. 116 is in squad 2 = platoon 1.
	TestFalse(TEXT("platoon leader from another platoon rejected"), Roster.SetPlatoonLeader(0, 116));
	TestTrue(TEXT("platoon leader appointed"), Roster.SetPlatoonLeader(1, 116));
	TestTrue(TEXT("platoon authority"), Roster.HasAuthorityAt(116, EFPSCommandTier::Platoon));
	TestFalse(TEXT("platoon leader does not inherit company when a company post exists"),
		Roster.HasAuthorityAt(116, EFPSCommandTier::Company));

	TestTrue(TEXT("company leader appointed"), Roster.SetCompanyLeader(101));
	TestTrue(TEXT("company authority"), Roster.HasAuthorityAt(101, EFPSCommandTier::Company));

	// Leaving the platoon vacates the platoon post; an empty slot is needed first.
	TestFalse(TEXT("move into full squad fails"), Roster.MovePlayer(116, 0));
	TestTrue(TEXT("remove"), Roster.RemovePlayer(107));
	TestTrue(TEXT("move across platoons"), Roster.MovePlayer(116, 0));
	TestFalse(TEXT("platoon post vacated on leaving platoon"), Roster.HasAuthorityAt(116, EFPSCommandTier::Platoon));
	TestTrue(TEXT("old squad promoted its next member"), Roster.HasAuthorityAt(117, EFPSCommandTier::Squad));

	// Removing a leader vacates every post they held.
	TestTrue(TEXT("remove company leader"), Roster.RemovePlayer(101));
	TestEqual(TEXT("company post vacated"), Roster.CompanyLeaderId, static_cast<int32>(INDEX_NONE));

	// 16 players: no commander, so nobody has the company abilities.
	FFPSTeamRoster Small;
	Small.Init(FFPSCommandStructure::ForTeamSize(16));
	for (int32 Id = 0; Id < 16; ++Id)
	{
		Small.AddPlayer(Id, Squad);
	}
	TestTrue(TEXT("16: platoon leader appointed"), Small.SetPlatoonLeader(0, 3));
	TestTrue(TEXT("16: platoon authority"), Small.HasAuthorityAt(3, EFPSCommandTier::Platoon));
	TestFalse(TEXT("16: platoon leader has no company authority"), Small.HasAuthorityAt(3, EFPSCommandTier::Company));
	TestFalse(TEXT("16: squad leader has no company authority"), Small.HasAuthorityAt(8, EFPSCommandTier::Company));

	// 32 players: two platoons and no commander.
	FFPSTeamRoster Medium;
	Medium.Init(FFPSCommandStructure::ForTeamSize(32));
	for (int32 Id = 0; Id < 32; ++Id)
	{
		Medium.AddPlayer(Id, Squad);
	}
	TestTrue(TEXT("32: posts fill"), Medium.FillVacantPosts());
	TestEqual(TEXT("32: nobody is made commander"), Medium.CompanyLeaderId, static_cast<int32>(INDEX_NONE));
	TestFalse(TEXT("32: a commander cannot be appointed"), Medium.SetCompanyLeader(0));
	TestTrue(TEXT("32: platoon leaders keep platoon authority"), Medium.HasAuthorityAt(16, EFPSCommandTier::Platoon));
	TestFalse(TEXT("32: first platoon leader has no company authority"), Medium.HasAuthorityAt(0, EFPSCommandTier::Company));
	TestFalse(TEXT("32: second platoon leader has no company authority"), Medium.HasAuthorityAt(16, EFPSCommandTier::Company));

	// Vacant posts fill themselves from the leaders below; explicit appointments stay.
	FFPSTeamRoster Auto;
	Auto.Init(WithCompany);
	TestFalse(TEXT("nothing to fill on an empty team"), Auto.FillVacantPosts());
	Auto.AddPlayer(1, Squad);
	TestTrue(TEXT("first player fills the posts"), Auto.FillVacantPosts());
	TestTrue(TEXT("first player leads platoon 0"), Auto.HoldsPost(1, EFPSCommandTier::Platoon));
	TestTrue(TEXT("first player leads the company"), Auto.HoldsPost(1, EFPSCommandTier::Company));
	for (int32 Id = 2; Id <= 17; ++Id)
	{
		Auto.AddPlayer(Id, Squad);
	}
	TestEqual(TEXT("seventeenth player starts squad 2"), Squad, 2);
	TestTrue(TEXT("platoon 1 gets a leader"), Auto.FillVacantPosts());
	TestEqual(TEXT("platoon 1 led by its first squad leader"), Auto.PlatoonLeaderIds[1], 17);
	TestEqual(TEXT("company leader unchanged"), Auto.CompanyLeaderId, 1);
	TestTrue(TEXT("appoint someone else"), Auto.SetPlatoonLeader(0, 5));
	TestFalse(TEXT("appointment is left alone"), Auto.FillVacantPosts());
	Auto.RemovePlayer(1);
	TestTrue(TEXT("company post refills when its holder leaves"), Auto.FillVacantPosts());
	TestEqual(TEXT("company passes to the first platoon leader"), Auto.CompanyLeaderId, 5);

	// A single squad has no platoon leader, so its squad leader wields the platoon tier, and only that.
	FFPSTeamRoster Tiny;
	Tiny.Init(FFPSCommandStructure::ForTeamSize(8));
	Tiny.AddPlayer(1, Squad);
	TestTrue(TEXT("8: squad leader inherits platoon"), Tiny.HasAuthorityAt(1, EFPSCommandTier::Platoon));
	TestFalse(TEXT("8: but never company"), Tiny.HasAuthorityAt(1, EFPSCommandTier::Company));
	Tiny.Structure.bTopLeaderInheritsHigherTiers = false;
	TestFalse(TEXT("8: inheritance can be switched off"), Tiny.HasAuthorityAt(1, EFPSCommandTier::Platoon));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSFittingTest, "FPS.Fitting.Validate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSFittingTest::RunTest(const FString& Parameters)
{
	UFPSFrameDef* Frame = NewObject<UFPSFrameDef>();
	Frame->ProcessorCapacity = 100;
	Frame->PowerCapacity = 50;
	Frame->Price = 1000;
	Frame->Slots.Add(EFPSSlotType::Primary, 1);
	Frame->Slots.Add(EFPSSlotType::High, 2);

	auto MakeModule = [](EFPSSlotType Slot, int32 Processor, int32 Power, int32 Price, int32 Tier = 1)
	{
		UFPSModuleDef* Module = NewObject<UFPSModuleDef>();
		Module->SlotType = Slot;
		Module->ProcessorCost = Processor;
		Module->PowerCost = Power;
		Module->Price = Price;
		Module->Tier = Tier;
		return Module;
	};

	UFPSModuleDef* Rifle = MakeModule(EFPSSlotType::Primary, 40, 10, 500);
	UFPSModuleDef* Booster = MakeModule(EFPSSlotType::High, 30, 20, 250);
	UFPSModuleDef* HungryBooster = MakeModule(EFPSSlotType::High, 30, 35, 250);
	UFPSModuleDef* EliteRifle = MakeModule(EFPSSlotType::Primary, 40, 10, 5000, 3);
	UFPSModuleDef* Plate = MakeModule(EFPSSlotType::Low, 5, 5, 100);

	FFPSFitting Fitting;
	TestEqual(TEXT("no frame"), UFPSFittingLibrary::ValidateFitting(Fitting), EFPSFittingError::NoFrame);

	Fitting.Frame = Frame;
	Fitting.Modules = { Rifle, Booster, Booster };
	TestEqual(TEXT("valid at exactly both budgets"), UFPSFittingLibrary::ValidateFitting(Fitting), EFPSFittingError::None);
	TestEqual(TEXT("price"), UFPSFittingLibrary::GetFittingPrice(Fitting), 2000);

	Fitting.Modules = { Rifle, Rifle };
	TestEqual(TEXT("too many in slot"), UFPSFittingLibrary::ValidateFitting(Fitting), EFPSFittingError::TooManyInSlot);

	Fitting.Modules = { Plate };
	TestEqual(TEXT("frame has no such slot"), UFPSFittingLibrary::ValidateFitting(Fitting), EFPSFittingError::TooManyInSlot);

	Fitting.Modules = { Rifle, Booster, HungryBooster };
	TestEqual(TEXT("power exceeded"), UFPSFittingLibrary::ValidateFitting(Fitting), EFPSFittingError::PowerExceeded);

	Frame->ProcessorCapacity = 99;
	Fitting.Modules = { Rifle, Booster, Booster };
	TestEqual(TEXT("processor exceeded"), UFPSFittingLibrary::ValidateFitting(Fitting), EFPSFittingError::ProcessorExceeded);
	Frame->ProcessorCapacity = 100;

	Fitting.Modules = { EliteRifle };
	TestEqual(TEXT("no cap allows any tier"), UFPSFittingLibrary::ValidateFitting(Fitting), EFPSFittingError::None);
	TestEqual(TEXT("tier cap"), UFPSFittingLibrary::ValidateFitting(Fitting, 2), EFPSFittingError::TierCapExceeded);

	Fitting.Modules = { nullptr };
	TestEqual(TEXT("empty module"), UFPSFittingLibrary::ValidateFitting(Fitting), EFPSFittingError::EmptyModule);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSVitalsTest, "FPS.Combat.Vitals",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSVitalsTest::RunTest(const FString& Parameters)
{
	FFPSVitals Vitals;
	Vitals.Reset(100.f, 150.f);
	TestEqual(TEXT("starts with full shield"), Vitals.Shield, 100.f);
	TestEqual(TEXT("starts with full armour"), Vitals.Armor, 150.f);

	TestEqual(TEXT("shield absorbs first"), Vitals.ApplyDamage(60.f), 60.f);
	TestEqual(TEXT("shield reduced"), Vitals.Shield, 40.f);
	TestEqual(TEXT("armour untouched"), Vitals.Armor, 150.f);

	TestEqual(TEXT("overflow reaches armour"), Vitals.ApplyDamage(70.f), 70.f);
	TestEqual(TEXT("shield empty"), Vitals.Shield, 0.f);
	TestEqual(TEXT("armour reduced by overflow"), Vitals.Armor, 120.f);

	TestEqual(TEXT("recharge restores shield"), Vitals.RechargeShield(30.f), 30.f);
	TestEqual(TEXT("recharge is capped at max"), Vitals.RechargeShield(500.f), 70.f);
	TestTrue(TEXT("shield full"), Vitals.IsShieldFull());
	TestEqual(TEXT("recharge never touches armour"), Vitals.Armor, 120.f);

	TestEqual(TEXT("negative damage ignored"), Vitals.ApplyDamage(-10.f), 0.f);
	TestEqual(TEXT("overkill reports only damage taken"), Vitals.ApplyDamage(1000.f), 220.f);
	TestTrue(TEXT("dead"), Vitals.IsDead());
	TestEqual(TEXT("no damage once dead"), Vitals.ApplyDamage(10.f), 0.f);
	TestEqual(TEXT("no recharge once dead"), Vitals.RechargeShield(10.f), 0.f);
	TestEqual(TEXT("no armour restore once dead"), Vitals.RestoreArmor(10.f), 0.f);

	Vitals.Reset(100.f, 150.f);
	Vitals.ApplyDamage(160.f);
	TestEqual(TEXT("armour restore is capped at max"), Vitals.RestoreArmor(500.f), 60.f);
	TestEqual(TEXT("armour restore leaves the shield alone"), Vitals.Shield, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSLoadoutTest, "FPS.Fitting.Loadout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSLoadoutTest::RunTest(const FString& Parameters)
{
	// Every starter fitting must itself be legal at the lowest tier cap, free, armed and equipped.
	const TArray<FFPSNamedFitting> Starters = UFPSFittingLibrary::GetStarterFittings();
	TestEqual(TEXT("starter fitting count"), Starters.Num(), 3);
	for (const FFPSNamedFitting& Named : Starters)
	{
		const FFPSFitting& Starter = Named.Fitting;
		TestEqual(TEXT("starter fitting is valid at tier 1"), UFPSFittingLibrary::ValidateFitting(Starter, 1), EFPSFittingError::None);
		TestEqual(TEXT("starter fitting is free"), UFPSFittingLibrary::GetFittingPrice(Starter), 0);
		TestNotNull(TEXT("starter fitting has a primary weapon"), UFPSFittingLibrary::GetPrimaryWeapon(Starter));

		int32 EquipmentCount = 0;
		for (const UFPSModuleDef* Module : Starter.Modules)
		{
			if (const UFPSEquipmentDef* Equipment = Cast<UFPSEquipmentDef>(Module))
			{
				++EquipmentCount;
				TestTrue(TEXT("equipment is a tool or a deployable"), Equipment->IsRepairTool() != (Equipment->DeployableClass != nullptr));
			}
		}
		TestEqual(TEXT("starter fitting fills both equipment slots"), EquipmentCount, 2);
	}

	// Stats: frame base plus module bonuses.
	UFPSFrameDef* Frame = NewObject<UFPSFrameDef>();
	Frame->BaseShield = 80.f;
	Frame->BaseArmor = 120.f;
	UFPSModuleDef* Extender = NewObject<UFPSModuleDef>();
	Extender->ShieldBonus = 40.f;
	UFPSModuleDef* Plate = NewObject<UFPSModuleDef>();
	Plate->ArmorBonus = 60.f;

	FFPSLoadout Loadout;
	TestFalse(TEXT("empty loadout is not set"), Loadout.IsSet());
	Loadout.Fitting.Frame = Frame;
	Loadout.Fitting.Modules = { Extender, Plate };
	TestTrue(TEXT("loadout with a frame is set"), Loadout.IsSet());

	const FFPSFittingStats Stats = UFPSFittingLibrary::GetFittingStats(Loadout.Fitting);
	TestEqual(TEXT("shield = base + bonus"), Stats.MaxShield, 120.f);
	TestEqual(TEXT("armour = base + bonus"), Stats.MaxArmor, 180.f);
	TestNull(TEXT("no primary weapon fitted"), UFPSFittingLibrary::GetPrimaryWeapon(Loadout.Fitting));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSCommandCooldownsTest, "FPS.Command.Cooldowns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSCommandCooldownsTest::RunTest(const FString& Parameters)
{
	const UFPSCommandAbilityDef* Strike = NewObject<UFPSCommandAbilityDef>();
	const UFPSCommandAbilityDef* Sweep = NewObject<UFPSCommandAbilityDef>();

	FFPSCommandCooldowns Cooldowns;
	TestEqual(TEXT("unused ability is ready"), Cooldowns.GetRemaining(Strike, 1, 100.0), 0.0);

	Cooldowns.Start(Strike, 1, 100.0, 60.0);
	TestEqual(TEXT("full cooldown at start"), Cooldowns.GetRemaining(Strike, 1, 100.0), 60.0);
	TestEqual(TEXT("counts down"), Cooldowns.GetRemaining(Strike, 1, 130.0), 30.0);
	TestEqual(TEXT("ready when elapsed"), Cooldowns.GetRemaining(Strike, 1, 160.0), 0.0);
	TestEqual(TEXT("never negative"), Cooldowns.GetRemaining(Strike, 1, 500.0), 0.0);

	TestEqual(TEXT("another leader is unaffected"), Cooldowns.GetRemaining(Strike, 2, 100.0), 0.0);
	TestEqual(TEXT("another ability is unaffected"), Cooldowns.GetRemaining(Sweep, 1, 100.0), 0.0);

	// Restarting replaces the entry; expired entries are dropped.
	Cooldowns.Start(Strike, 2, 110.0, 60.0);
	Cooldowns.Start(Strike, 1, 165.0, 60.0);
	TestEqual(TEXT("restart replaces, live entry kept"), Cooldowns.Entries.Num(), 2);
	TestEqual(TEXT("restarted cooldown"), Cooldowns.GetRemaining(Strike, 1, 165.0), 60.0);
	Cooldowns.Start(Sweep, 1, 400.0, 30.0);
	TestEqual(TEXT("expired entries pruned"), Cooldowns.Entries.Num(), 1);

	Cooldowns.Start(Sweep, 1, 400.0, 0.0);
	TestEqual(TEXT("zero cooldown stores nothing"), Cooldowns.Entries.Num(), 0);

	// The built-in roster: every ability has an effect and exactly one structure of its own.
	const TArray<TObjectPtr<UFPSCommandAbilityDef>>& BuiltIn = UFPSBuiltInAbilities::Get();
	TestEqual(TEXT("built-in ability count"), BuiltIn.Num(), 8);
	TSet<FGameplayTag> Structures;
	for (const UFPSCommandAbilityDef* Ability : BuiltIn)
	{
		TestNotNull(TEXT("ability has an effect"), Ability->EffectClass.Get());
		TestTrue(TEXT("ability needs a structure"), Ability->RequiredInfrastructure.IsValid());
		TestTrue(TEXT("ability has a tier"), Ability->RequiredTier != EFPSCommandTier::None);
		Structures.Add(Ability->RequiredInfrastructure);
	}
	TestEqual(TEXT("one structure per ability"), Structures.Num(), BuiltIn.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSStaminaTest, "FPS.Movement.Stamina",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSStaminaTest::RunTest(const FString& Parameters)
{
	FFPSStaminaTuning Tuning;
	Tuning.SprintSeconds = 10.f;
	Tuning.RecoverySeconds = 20.f;
	Tuning.ExhaustedRecoveryFraction = 0.25f;

	FFPSStamina Stamina;
	TestTrue(TEXT("fresh can sprint"), Stamina.CanSprint());

	Stamina.Drain(5.f, Tuning);
	TestEqual(TEXT("half spent after half the sprint time"), Stamina.Fraction, 0.5f, 0.001f);
	TestTrue(TEXT("half spent can still sprint"), Stamina.CanSprint());

	TestFalse(TEXT("cannot spend more than is left"), Stamina.TrySpend(0.6f));
	TestEqual(TEXT("a refused spend costs nothing"), Stamina.Fraction, 0.5f, 0.001f);
	TestTrue(TEXT("can spend what is left"), Stamina.TrySpend(0.1f));
	TestEqual(TEXT("spend is taken"), Stamina.Fraction, 0.4f, 0.001f);

	Stamina.Drain(60.f, Tuning);
	TestEqual(TEXT("does not go below empty"), Stamina.Fraction, 0.f);
	TestTrue(TEXT("running dry exhausts"), Stamina.bExhausted);
	TestFalse(TEXT("exhausted cannot sprint"), Stamina.CanSprint());

	Stamina.Recover(4.f, Tuning);
	TestEqual(TEXT("recovers at the recovery rate"), Stamina.Fraction, 0.2f, 0.001f);
	TestFalse(TEXT("still exhausted below the threshold"), Stamina.CanSprint());
	TestFalse(TEXT("exhausted cannot spend"), Stamina.TrySpend(0.05f));

	Stamina.Recover(1.5f, Tuning);
	TestTrue(TEXT("can sprint again past the threshold"), Stamina.CanSprint());

	Stamina.Recover(60.f, Tuning);
	TestEqual(TEXT("does not go above full"), Stamina.Fraction, 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSAimSpreadTest, "FPS.Combat.AimSpread",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSAimSpreadTest::RunTest(const FString& Parameters)
{
	UFPSWeaponDef* Weapon = NewObject<UFPSWeaponDef>();
	Weapon->SpreadDegrees = 2.f;
	Weapon->AimSpreadMultiplier = 0.25f;
	TestEqual(TEXT("Hip fire uses the full cone"), Weapon->GetSpreadDegrees(false), 2.f);
	TestEqual(TEXT("Aimed fire narrows the cone"), Weapon->GetSpreadDegrees(true), 0.5f);
	TestTrue(TEXT("By default aiming is tighter than the hip"), GetDefault<UFPSWeaponDef>()->GetSpreadDegrees(true) < GetDefault<UFPSWeaponDef>()->GetSpreadDegrees(false));
	TestTrue(TEXT("By default aiming zooms in"), GetDefault<UFPSWeaponDef>()->AimFieldOfView < 90.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSRecoilTest, "FPS.Combat.Recoil",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSRecoilTest::RunTest(const FString& Parameters)
{
	FFPSRecoilProfile Profile;
	Profile.ClimbDegrees = 1.f;
	Profile.MaxClimbDegrees = 3.5f;
	Profile.DriftDegrees = 0.f;
	Profile.SwayDegrees = 0.5f;
	Profile.SwayShots = 4;
	Profile.ScatterDegrees = 0.2f;
	Profile.AimMultiplier = 0.5f;
	Profile.RecoveryDelay = 0.2f;
	Profile.RecoveryRate = 10.f;
	// Kicks land at once here, so the sums below are exact; the rise has its own checks further down.
	Profile.KickSeconds = 0.f;

	const FVector2D NoLuck = FVector2D::ZeroVector;

	// The kick of a shot.
	TestTrue(TEXT("the first shot kicks up and to the right"), Profile.GetKick(0, false, NoLuck).Equals(FVector2D(0.5, 1.), 1e-4));
	TestTrue(TEXT("a quarter through the weave the kick is straight up"), Profile.GetKick(1, false, NoLuck).Equals(FVector2D(0., 1.), 1e-4));
	TestTrue(TEXT("half way through it kicks to the left"), Profile.GetKick(2, false, NoLuck).Equals(FVector2D(-0.5, 1.), 1e-4));
	TestTrue(TEXT("the weave repeats"), Profile.GetKick(4, false, NoLuck).Equals(Profile.GetKick(0, false, NoLuck), 1e-4));
	TestTrue(TEXT("aiming scales the whole kick"), Profile.GetKick(0, true, NoLuck).Equals(FVector2D(0.25, 0.5), 1e-4));
	TestTrue(TEXT("luck moves the kick by the scatter"), Profile.GetKick(1, false, FVector2D(1., -1.)).Equals(FVector2D(0.2, 0.9), 1e-4));

	// A burst, a shot every 0.1 s.
	FFPSRecoilState State;
	TestTrue(TEXT("no recoil before the first shot"), State.GetOffset(Profile, 0.).IsZero());
	State.AddShot(Profile, 0., false, NoLuck);
	TestTrue(TEXT("the offset holds through the delay"), State.GetOffset(Profile, 0.15).Equals(FVector2D(0.5, 1.), 1e-4));
	State.AddShot(Profile, 0.1, false, NoLuck);
	State.AddShot(Profile, 0.2, false, NoLuck);
	TestTrue(TEXT("kicks add up through a burst"), State.GetOffset(Profile, 0.2).Equals(FVector2D(0., 3.), 1e-4));
	State.AddShot(Profile, 0.3, false, NoLuck);
	State.AddShot(Profile, 0.4, false, NoLuck);
	TestEqual(TEXT("the climb stops at its limit"), State.GetOffset(Profile, 0.4).Y, 3.5);
	TestEqual(TEXT("the burst is five shots long"), State.ShotsInBurst, 5);

	// Settling back.
	const FVector2D Peak = State.GetOffset(Profile, 0.4);
	const FVector2D Settling = State.GetOffset(Profile, 0.4 + 0.2 + 0.1);
	TestTrue(TEXT("after the delay the view settles back"), Settling.Equals(Peak * FMath::Exp(-1.), 1e-4));
	TestTrue(TEXT("and arrives"), State.GetOffset(Profile, 5.).IsZero());

	// A shot once the view has begun to settle starts the weave again, on top of what is left.
	const FVector2D Left = State.GetOffset(Profile, 0.7);
	const FVector2D Kick = State.AddShot(Profile, 0.7, false, NoLuck);
	TestEqual(TEXT("a pause restarts the burst"), State.ShotsInBurst, 1);
	TestTrue(TEXT("the restarted burst kicks like a first shot"), Kick.Equals(Profile.GetKick(0, false, NoLuck), 1e-4));
	TestTrue(TEXT("the kick lands on top of what had not settled"), State.GetOffset(Profile, 0.7).Equals(Left + Kick, 1e-4));

	// The owning client, fed the server's kicks, ends up where the server is.
	FFPSRecoilState Server;
	FFPSRecoilState Client;
	for (int32 Shot = 0; Shot < 8; ++Shot)
	{
		const double Now = Shot * 0.1;
		Client.AddKick(Profile, Now, Server.AddShot(Profile, Now, Shot % 2 == 0, FVector2D(0.3, -0.6)));
	}
	TestTrue(TEXT("a client fed the server's kicks matches it"), Client.GetOffset(Profile, 1.).Equals(Server.GetOffset(Profile, 1.), 1e-6));

	// A kick arrives over KickSeconds instead of jumping: the view never moves in a step.
	{
		FFPSRecoilProfile Eased = Profile;
		Eased.KickSeconds = 0.05f;
		FFPSRecoilState Rising;
		Rising.AddShot(Eased, 0., false, NoLuck);
		TestTrue(TEXT("at the instant of the shot the view has not moved"), Rising.GetOffset(Eased, 0.).IsNearlyZero(1e-6));
		const double Half = Rising.GetOffset(Eased, 0.025).Y;
		TestTrue(TEXT("most of the kick comes early"), Half > 0.7 && Half < 1.);
		TestTrue(TEXT("the kick has all arrived by KickSeconds"), Rising.GetOffset(Eased, 0.05).Equals(FVector2D(0.5, 1.), 1e-4));

		// A second shot while the first is still arriving carries on from where the view is.
		const FVector2D Before = Rising.GetOffset(Eased, 0.06);
		Rising.AddShot(Eased, 0.06, false, NoLuck);
		TestTrue(TEXT("a shot does not move the view in that instant"), Rising.GetOffset(Eased, 0.06).Equals(Before, 1e-6));
		TestTrue(TEXT("both kicks arrive in full"), Rising.GetOffset(Eased, 0.12).Equals(FVector2D(0.5, 2.), 1e-4));

		FFPSRecoilState Early;
		Early.AddShot(Eased, 0., false, NoLuck);
		Early.AddShot(Eased, 0.02, false, NoLuck);
		TestTrue(TEXT("a kick interrupted part-way is not lost"), Early.GetOffset(Eased, 0.1).Equals(FVector2D(0.5, 2.), 1e-4));
	}

	// Every gun in the catalogue kicks, and no two kick alike.
	TArray<const UFPSWeaponDef*> Guns;
	for (UFPSModuleDef* Module : UFPSCatalog::Get().GetModules(EFPSSlotType::Primary))
	{
		if (const UFPSWeaponDef* Gun = Cast<UFPSWeaponDef>(Module))
		{
			TestTrue(*FString::Printf(TEXT("%s: kicks"), *Gun->DisplayName.ToString()), Gun->Recoil.ClimbDegrees > 0.f);
			for (const UFPSWeaponDef* Other : Guns)
			{
				TestFalse(*FString::Printf(TEXT("%s and %s: different recoil"), *Gun->DisplayName.ToString(), *Other->DisplayName.ToString()),
					FFPSRecoilProfile::StaticStruct()->CompareScriptStruct(&Gun->Recoil, &Other->Recoil, PPF_None));
			}
			Guns.Add(Gun);
		}
	}
	TestTrue(TEXT("the catalogue has more than one gun"), Guns.Num() > 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSWeaponMeshTest, "FPS.Fitting.WeaponMeshes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSWeaponMeshTest::RunTest(const FString& Parameters)
{
	// A weapon may have no model, but one it names must exist and have somewhere for tracers to start.
	int32 WithMesh = 0;
	for (UFPSModuleDef* Module : UFPSCatalog::Get().GetModules(EFPSSlotType::Primary))
	{
		const UFPSWeaponDef* Weapon = Cast<UFPSWeaponDef>(Module);
		if (!Weapon || Weapon->Mesh.IsNull())
		{
			continue;
		}
		++WithMesh;
		const FString Name = Weapon->DisplayName.ToString();
		const USkeletalMesh* Mesh = Weapon->Mesh.LoadSynchronous();
		if (TestNotNull(*FString::Printf(TEXT("%s: mesh loads"), *Name), Mesh))
		{
			const bool bHasMuzzle = Mesh->GetRefSkeleton().FindBoneIndex(UFPSWeaponDef::MuzzleSocketName) != INDEX_NONE
				|| Mesh->FindSocket(UFPSWeaponDef::MuzzleSocketName) != nullptr;
			TestTrue(*FString::Printf(TEXT("%s: has a muzzle"), *Name), bHasMuzzle);
		}

		// A hold pose is optional too, but one it names must exist and be for the skeleton every soldier has.
		if (!Weapon->ArmsHoldPose.IsNull())
		{
			const UAnimationAsset* Pose = Weapon->ArmsHoldPose.LoadSynchronous();
			if (TestNotNull(*FString::Printf(TEXT("%s: hold pose loads"), *Name), Pose))
			{
				TestTrue(*FString::Printf(TEXT("%s: hold pose is for the character skeleton"), *Name),
					Pose->GetSkeleton() == LoadObject<USkeleton>(nullptr, FFPSCharacterLook::SkeletonPath));
			}
		}
	}
	TestTrue(TEXT("the starter rifle has a model"), WithMesh > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSCharacterLookTest, "FPS.Character.Look",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSCharacterLookTest::RunTest(const FString& Parameters)
{
	const USkeleton* Skeleton = LoadObject<USkeleton>(nullptr, FFPSCharacterLook::SkeletonPath);
	if (!TestNotNull(TEXT("the character skeleton loads"), Skeleton))
	{
		return true;
	}

	// A mesh shares the skeleton's animations only if every bone it has is turned as the skeleton's
	// is. It may have moved: the gloves are bigger than the mannequin's hands.
	auto CheckMesh = [this, Skeleton](const FString& What, const USkeletalMesh* Mesh)
	{
		if (!TestNotNull(*FString::Printf(TEXT("%s loads"), *What), Mesh))
		{
			return;
		}
		TestTrue(*FString::Printf(TEXT("%s is on the character skeleton"), *What), Mesh->GetSkeleton() == Skeleton);
		const FReferenceSkeleton& Bones = Mesh->GetRefSkeleton();
		const FReferenceSkeleton& Reference = Skeleton->GetReferenceSkeleton();
		int32 Turned = 0;
		for (int32 Bone = 0; Bone < Bones.GetNum(); ++Bone)
		{
			const int32 Match = Reference.FindBoneIndex(Bones.GetBoneName(Bone));
			if (Match == INDEX_NONE || !Bones.GetRefBonePose()[Bone].GetRotation().Equals(Reference.GetRefBonePose()[Match].GetRotation(), 1e-3))
			{
				++Turned;
			}
		}
		TestEqual(*FString::Printf(TEXT("%s: bones not turned as the skeleton's are"), *What), Turned, 0);
	};

	const UFPSWeaponDef* Rifle = Cast<UFPSWeaponDef>(UFPSFittingLibrary::GetPrimaryWeapon(UFPSFittingLibrary::GetStarterFitting()));
	TestTrue(TEXT("there are factions"), UFPSBuiltInFactions::Get().Num() > 0);
	for (const UFPSFactionDef* Faction : UFPSBuiltInFactions::Get())
	{
		const FString Name = Faction->FactionId.ToString();
		const USkeletalMesh* Body = Faction->BodyMesh.LoadSynchronous();
		CheckMesh(Name + TEXT(" body"), Body);
		CheckMesh(Name + TEXT(" arms"), Faction->ArmsMesh.LoadSynchronous());

		// Whatever frame a soldier wears, there is armour to show them in.
		for (const UFPSFrameDef* Frame : UFPSCatalog::Get().GetFrames())
		{
			const TSoftObjectPtr<USkeletalMesh>* Armour = Faction->ArmourMeshes.Find(Frame->ArmourWeight);
			if (TestNotNull(*FString::Printf(TEXT("%s has armour for the %s"), *Name, *Frame->DisplayName.ToString()), Armour))
			{
				CheckMesh(FString::Printf(TEXT("%s armour for the %s"), *Name, *Frame->DisplayName.ToString()), Armour->LoadSynchronous());
			}
		}

		// The rifle goes in the body's right hand, not somewhere across the room.
		FTransform Grip;
		if (Body && TestTrue(*FString::Printf(TEXT("%s: the starter rifle has a grip"), *Name), FFPSCharacterLook::GetGrip(Rifle, Body, Grip)))
		{
			TestTrue(*FString::Printf(TEXT("%s: the grip is at the hand"), *Name), Grip.GetLocation().Size() < 25.);
		}
	}
	TestTrue(TEXT("the catalogue's frames differ in armour"), UFPSCatalog::Get().FindFrame(TEXT("Frame.Pathfinder"))->ArmourWeight
		!= UFPSCatalog::Get().FindFrame(TEXT("Frame.Bulwark"))->ArmourWeight);

	// The body's animations, which are found by path.
	const FFPSBodyAnimSet& Anims = UFPSBodyAnimInstance::GetAnims();
	TestNotNull(TEXT("idle animation"), Anims.Idle.Get());
	TestNotNull(TEXT("fall animation"), Anims.Fall.Get());
	TestTrue(TEXT("death animations"), Anims.Deaths.Num() > 0);
	for (int32 Direction = 0; Direction < FFPSBodyAnimSet::NumDirections; ++Direction)
	{
		TestNotNull(*FString::Printf(TEXT("walk animation %d"), Direction), Anims.Walk[Direction].Get());
		TestNotNull(*FString::Printf(TEXT("jog animation %d"), Direction), Anims.Jog[Direction].Get());
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
