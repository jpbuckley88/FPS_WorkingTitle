#include "Misc/AutomationTest.h"
#include "Game/FPSCallouts.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Info.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSCalloutRulesTest, "FPS.Game.CalloutRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSCalloutRulesTest::RunTest(const FString& Parameters)
{
	// Who is told.
	TestTrue(TEXT("place: squad mate"), FFPSCalloutRules::IsSeenBy(EFPSCalloutType::Location, true, true));
	TestFalse(TEXT("place: other squad"), FFPSCalloutRules::IsSeenBy(EFPSCalloutType::Location, true, false));
	TestTrue(TEXT("enemy: other squad"), FFPSCalloutRules::IsSeenBy(EFPSCalloutType::Enemy, true, false));
	TestFalse(TEXT("place: other team"), FFPSCalloutRules::IsSeenBy(EFPSCalloutType::Location, false, true));
	TestFalse(TEXT("enemy: other team"), FFPSCalloutRules::IsSeenBy(EFPSCalloutType::Enemy, false, false));

	TestTrue(TEXT("attack: squad mate"), FFPSCalloutRules::IsSeenBy(EFPSCalloutType::Attack, true, true));
	TestFalse(TEXT("request: other squad"), FFPSCalloutRules::IsSeenBy(EFPSCalloutType::NeedAmmo, true, false));

	// Types.
	TestTrue(TEXT("last type is valid"), FFPSCalloutRules::IsValidType(EFPSCalloutType::NeedRepair));
	TestFalse(TEXT("a made-up type is not"), FFPSCalloutRules::IsValidType(static_cast<EFPSCalloutType>(200)));
	TestTrue(TEXT("ammo is a request"), FFPSCalloutRules::IsRequest(EFPSCalloutType::NeedAmmo));
	TestFalse(TEXT("attack is not a request"), FFPSCalloutRules::IsRequest(EFPSCalloutType::Attack));

	// Rate limit.
	TestFalse(TEXT("too soon"), FFPSCalloutRules::CanCallOut(10.0, 10.0 - FFPSCalloutRules::MinInterval * 0.5));
	TestTrue(TEXT("after the interval"), FFPSCalloutRules::CanCallOut(10.0, 10.0 - FFPSCalloutRules::MinInterval));

	// Aim cone.
	const FVector Eye(0., 0., 100.);
	const FVector Aim(1., 0., 0.);
	double Degrees = 0.0;
	TestTrue(TEXT("dead ahead"), FFPSCalloutRules::IsInAimCone(Eye, Aim, Eye + FVector(5000., 0., 0.), Degrees));
	TestEqual(TEXT("dead ahead is 0 degrees"), Degrees, 0.0, 0.001);
	TestTrue(TEXT("one degree off"), FFPSCalloutRules::IsInAimCone(Eye, Aim, Eye + FVector(5000., 5000. * FMath::Tan(FMath::DegreesToRadians(1.)), 0.), Degrees));
	TestEqual(TEXT("measures the angle"), Degrees, 1.0, 0.001);
	TestFalse(TEXT("five degrees off"), FFPSCalloutRules::IsInAimCone(Eye, Aim, Eye + FVector(5000., 5000. * FMath::Tan(FMath::DegreesToRadians(5.)), 0.), Degrees));
	TestFalse(TEXT("behind"), FFPSCalloutRules::IsInAimCone(Eye, Aim, Eye - FVector(5000., 0., 0.), Degrees));
	TestFalse(TEXT("out of range"), FFPSCalloutRules::IsInAimCone(Eye, Aim, Eye + FVector(FFPSCalloutRules::MaxRange + 100., 0., 0.), Degrees));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSCalloutWheelTest, "FPS.Game.CalloutWheel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSCalloutWheelTest::RunTest(const FString& Parameters)
{
	const TConstArrayView<EFPSCalloutType> Options = FFPSCalloutWheel::GetOptions();
	TestTrue(TEXT("has options"), Options.Num() >= 2);

	// Every type is on the wheel exactly once.
	for (uint8 Value = 0; FFPSCalloutRules::IsValidType(static_cast<EFPSCalloutType>(Value)); ++Value)
	{
		int32 Count = 0;
		for (const EFPSCalloutType Option : Options)
		{
			Count += Option == static_cast<EFPSCalloutType>(Value) ? 1 : 0;
		}
		TestEqual(FString::Printf(TEXT("type %d appears once"), Value), Count, 1);
	}

	// The middle selects nothing; pushing towards an option selects it.
	TestEqual(TEXT("centre"), FFPSCalloutWheel::GetSelection(FVector2D::ZeroVector), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("inside the dead zone"), FFPSCalloutWheel::GetSelection(FVector2D(0., -FFPSCalloutWheel::DeadZone * 0.5)), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("up the screen is the first option"), FFPSCalloutWheel::GetSelection(FVector2D(0., -100.)), 0);
	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("towards option %d"), Index),
			FFPSCalloutWheel::GetSelection(FFPSCalloutWheel::GetDirection(Index) * 100.), Index);
	}
	TestEqual(TEXT("clockwise: the second option is to the right"), FFPSCalloutWheel::GetDirection(1).X > 0., true);

	// The cursor stays inside the wheel.
	FVector2D Cursor = FFPSCalloutWheel::MoveCursor(FVector2D::ZeroVector, FVector2D(10., 0.));
	TestEqual(TEXT("moves with the mouse"), Cursor.X, 10.0);
	Cursor = FFPSCalloutWheel::MoveCursor(Cursor, FVector2D(5000., 0.));
	TestEqual(TEXT("stops at the rim"), Cursor.X, FFPSCalloutWheel::CursorRadius, 0.001);

	// The same wheel with any number of options, as the command abilities need.
	TestEqual(TEXT("no options: nothing to select"), FFPSWheel::GetSelection(FVector2D(0., -100.), 0), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("one option: any direction"), FFPSWheel::GetSelection(FVector2D(0., 100.), 1), 0);
	TestEqual(TEXT("one option: still not the middle"), FFPSWheel::GetSelection(FVector2D::ZeroVector, 1), static_cast<int32>(INDEX_NONE));
	for (int32 Num = 1; Num <= 9; ++Num)
	{
		for (int32 Index = 0; Index < Num; ++Index)
		{
			TestEqual(FString::Printf(TEXT("option %d of %d"), Index, Num),
				FFPSWheel::GetSelection(FFPSWheel::GetDirection(Index, Num) * 100., Num), Index);
		}
	}
	TestEqual(TEXT("two options: down is the second"), FFPSWheel::GetSelection(FVector2D(0., 100.), 2), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSCalloutBoardTest, "FPS.Game.CalloutBoard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSCalloutBoardTest::RunTest(const FString& Parameters)
{
	// Any two distinct actors will do as targets.
	AActor* EnemyA = GetMutableDefault<AActor>();
	AActor* EnemyB = GetMutableDefault<AInfo>();

	auto Place = [](int32 AuthorId, const FVector& Location)
	{
		FFPSCallout Callout;
		Callout.AuthorId = AuthorId;
		Callout.Location = Location;
		return Callout;
	};
	auto Enemy = [](int32 AuthorId, AActor* Target)
	{
		FFPSCallout Callout;
		Callout.Type = EFPSCalloutType::Enemy;
		Callout.AuthorId = AuthorId;
		Callout.Target = Target;
		return Callout;
	};

	FFPSCalloutBoard Board;

	// One place per player: a new one replaces the old.
	Board.Add(Place(1, FVector(100., 0., 0.)), 0.0);
	Board.Add(Place(2, FVector(200., 0., 0.)), 0.0);
	Board.Add(Place(1, FVector(300., 0., 0.)), 1.0);
	TestEqual(TEXT("one place per player"), Board.Entries.Num(), 2);
	TestEqual(TEXT("the newer place is kept"), Board.Entries.Last().GetCurrentLocation().X, 300.0);

	// One mark per enemy, whoever called it; a place by the same player is untouched.
	Board.Add(Enemy(1, EnemyA), 1.0);
	Board.Add(Enemy(2, EnemyA), 2.0);
	Board.Add(Enemy(2, EnemyB), 2.0);
	TestEqual(TEXT("one mark per enemy"), Board.Entries.Num(), 4);
	TestTrue(TEXT("a mark follows its target"), Board.Entries.Last().bTracksTarget);

	// An enemy the client has no actor for stays where it was called out.
	FFPSCallout Unresolved = Enemy(3, nullptr);
	Unresolved.Location = FVector(0., 900., 0.);
	Board.Add(Unresolved, 2.0);
	TestFalse(TEXT("no target to follow"), Board.Entries.Last().bTracksTarget);
	TestEqual(TEXT("drawn where it was made"), Board.Entries.Last().GetCurrentLocation().Y, 900.0);

	// A player's new marker replaces their old one whatever its kind, but not their enemy marker.
	Board.Add(Place(3, FVector(400., 0., 0.)), 2.0);
	FFPSCallout Attack = Place(3, FVector(500., 0., 0.));
	Attack.Type = EFPSCalloutType::Attack;
	Board.Add(Attack, 2.0);
	TestEqual(TEXT("attack replaced the place"), Board.Entries.Num(), 6);
	TestEqual(TEXT("the attack marker is kept"), Board.Entries.Last().Type, EFPSCalloutType::Attack);
	Board.Entries.Pop();

	// Marks run out before places.
	Board.Prune(2.0 + FFPSCalloutRules::EnemyLifetime + 0.1);
	TestEqual(TEXT("marks have expired"), Board.Entries.Num(), 2);
	Board.Prune(1.0 + FFPSCalloutRules::LocationLifetime + 0.1);
	TestEqual(TEXT("places have expired"), Board.Entries.Num(), 0);
	return true;
}

#endif
