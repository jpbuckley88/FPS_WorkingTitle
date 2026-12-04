#include "Misc/AutomationTest.h"
#include "Combat/FPSBallistics.h"
#include "Combat/FPSExplosion.h"
#include "Combat/FPSGrenade.h"
#include "Combat/FPSGrenadeComponent.h"
#include "Combat/FPSGrenadeRules.h"
#include "Fitting/FPSCatalog.h"
#include "Fitting/FPSStarterFitting.h"
#include "Player/FPSCharacter.h"
#include "Combat/FPSProjectileSubsystem.h"
#include "Combat/FPSShell.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Command/FPSCommandEffect.h"
#include "FPSGameplayTags.h"
#include "Infrastructure/FPSInfrastructure.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInterface.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSBallisticsTest, "FPS.Combat.Ballistics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSBallisticsTest::RunTest(const FString& Parameters)
{
	const FVector Origin(100., 200., 300.);
	const FVector Velocity(1000., 0., 500.);

	TestEqual(TEXT("starts at the origin"), FFPSBallistics::GetPosition(Origin, Velocity, 1., 0.), Origin);
	TestEqual(TEXT("no gravity flies straight"), FFPSBallistics::GetPosition(Origin, Velocity, 0., 2.), Origin + Velocity * 2.);
	TestEqual(TEXT("gravity drops it by half g t squared"), FFPSBallistics::GetPosition(Origin, Velocity, 1., 2.),
		Origin + Velocity * 2. - FVector(0., 0., 1960.));
	TestEqual(TEXT("gravity scale scales the drop"), FFPSBallistics::GetPosition(Origin, Velocity, 0.5, 2.),
		Origin + Velocity * 2. - FVector(0., 0., 980.));
	TestEqual(TEXT("velocity loses g t of climb"), FFPSBallistics::GetVelocity(Velocity, 1., 2.), FVector(1000., 0., 500. - 1960.));

	// A launch solved for a flight time arrives on the target at that time, uphill or down.
	for (const FVector& Target : { FVector(5000., -3000., 300.), FVector(800., 0., 2500.), FVector(100., 200., -4000.) })
	{
		const FVector Launch = FFPSBallistics::GetLaunchVelocity(Origin, Target, 1., 4.);
		TestTrue(TEXT("solved launch reaches the target"), FFPSBallistics::GetPosition(Origin, Launch, 1., 4.).Equals(Target, 0.01));
	}

	// A flight time solved for an elevation really does leave at that elevation.
	const FVector Far(9000., 200., 800.);
	const double Seconds = FFPSBallistics::GetFlightSecondsAtElevation(Origin, Far, 1., 55., 0.5);
	const FVector Lob = FFPSBallistics::GetLaunchVelocity(Origin, Far, 1., Seconds);
	TestEqual(TEXT("launch elevation"), FMath::RadiansToDegrees(FMath::Atan2(Lob.Z, Lob.Size2D())), 55., 0.01);
	TestTrue(TEXT("a steeper shot takes longer"), FFPSBallistics::GetFlightSecondsAtElevation(Origin, Far, 1., 70., 0.5) > Seconds);
	TestEqual(TEXT("a target the angle cannot reach takes the minimum time"),
		FFPSBallistics::GetFlightSecondsAtElevation(Origin, Origin + FVector(100., 0., 5000.), 1., 45., 2.5), 2.5);
	TestEqual(TEXT("a near target is never quicker than the minimum"),
		FFPSBallistics::GetFlightSecondsAtElevation(Origin, Origin + FVector(50., 0., 0.), 1., 45., 2.5), 2.5);

	TestEqual(TEXT("fall time"), FFPSBallistics::GetFallSeconds(4410., 1.), 3., 0.0001);
	TestEqual(TEXT("nothing to fall"), FFPSBallistics::GetFallSeconds(0., 1.), 0.);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSEffectAssetsTest, "FPS.Combat.EffectAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSEffectAssetsTest::RunTest(const FString& Parameters)
{
	// Built by Art/Effects/build_effects.py. The code copes without them, but then nothing is drawn.
	TestNotNull(TEXT("sphere"), LoadObject<UStaticMesh>(nullptr, FFPSEffectAssets::SpherePath));
	TestNotNull(TEXT("glow material"), LoadObject<UMaterialInterface>(nullptr, FFPSEffectAssets::GlowMaterialPath));
	TestNotNull(TEXT("smoke material"), LoadObject<UMaterialInterface>(nullptr, FFPSEffectAssets::SmokeMaterialPath));

	// Every shell has a model, and it is modelled at real size with the nose along X.
	for (UClass* ShellClass : { AFPSMortarShell::StaticClass(), AFPSArtilleryShell::StaticClass(), AFPSBomb::StaticClass() })
	{
		const FString Name = ShellClass->GetName();
		const UStaticMesh* Mesh = ShellClass->GetDefaultObject<AFPSShell>()->Mesh.LoadSynchronous();
		if (TestNotNull(*FString::Printf(TEXT("%s: model loads"), *Name), Mesh))
		{
			const FVector Size = Mesh->GetBoundingBox().GetSize();
			TestTrue(*FString::Printf(TEXT("%s: longest along X"), *Name), Size.X > Size.Y * 2. && Size.X > Size.Z * 2.);
			TestTrue(*FString::Printf(TEXT("%s: real size"), *Name), Size.X > 30. && Size.X < 250.);
		}
	}

	// Each fire mission fires its own kind of shell.
	TestTrue(TEXT("mortar fires mortar shells"), GetDefault<AFPSFireMission>()->GetShellClass() == AFPSMortarShell::StaticClass());
	TestTrue(TEXT("artillery fires artillery shells"), GetDefault<AFPSArtilleryBarrage>()->GetShellClass() == AFPSArtilleryShell::StaticClass());
	TestTrue(TEXT("air strike drops bombs"), GetDefault<AFPSAirStrike>()->GetShellClass() == AFPSBomb::StaticClass());
	return true;
}

namespace
{
	/** A small world of its own to fly things in: a floor whose top is at Z = 0, and whatever the test adds. */
	struct FTestWorld
	{
		UWorld* World = nullptr;

		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld*/ false, TEXT("FPSProjectileTest"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->GetWorldSettings()->NotifyBeginPlay();

			AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0., 0., -50.), FRotator::ZeroRotator);
			Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			Floor->SetActorScale3D(FVector(400., 400., 1.));
		}

		~FTestWorld()
		{
			World->EndPlay(EEndPlayReason::Quit);
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(/*bInformEngineOfWorld*/ false);
		}

		void Run(float Seconds, float Step = 1.f / 60.f)
		{
			for (float Time = 0.f; Time < Seconds; Time += Step)
			{
				World->Tick(LEVELTICK_All, Step);
				// Actors and timers tick once per engine frame, so each step has to look like a new one.
				GFrameCounter++;
			}
		}

		/** A structure: a 3 m cube that takes damage from anyone not on its team. */
		AFPSInfrastructure* SpawnStructure(const FVector& Location, const FGameplayTag& Type = FGameplayTag()) const
		{
			const FTransform Transform(Location);
			AFPSInfrastructure* Structure = World->SpawnActorDeferred<AFPSInfrastructure>(AFPSInfrastructure::StaticClass(), Transform);
			if (const FStructProperty* TypeProperty = FindFProperty<FStructProperty>(AFPSInfrastructure::StaticClass(), TEXT("InfrastructureType")))
			{
				*TypeProperty->ContainerPtrToValuePtr<FGameplayTag>(Structure) = Type;
			}
			Structure->FinishSpawning(Transform);
			return Structure;
		}

		template <typename T>
		TArray<T*> All() const
		{
			TArray<T*> Found;
			for (TActorIterator<T> It(World); It; ++It)
			{
				Found.Add(*It);
			}
			return Found;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSBulletTest, "FPS.Combat.Bullets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSBulletTest::RunTest(const FString& Parameters)
{
	FTestWorld Test;
	UFPSProjectileSubsystem* Projectiles = Test.World->GetSubsystem<UFPSProjectileSubsystem>();
	if (!TestNotNull(TEXT("projectile subsystem"), Projectiles))
	{
		return false;
	}

	// The target's near face is at X = -150, 50 m from the muzzle.
	AFPSInfrastructure* Target = Test.SpawnStructure(FVector(0., 0., 150.));
	const float Full = Target->GetIntegrity();

	FFPSBulletShot Shot;
	Shot.Origin = FVector(-5150., 0., 150.);
	Shot.Velocity = FVector(20000., 0., 0.);
	Shot.Damage = 25.f;
	Shot.MaxDistance = 20000.f;
	Projectiles->FireBullet(Shot);

	// 50 m at 200 m/s is a quarter of a second.
	Test.Run(0.15f);
	TestEqual(TEXT("the bullet is still in the air"), Projectiles->GetNumBullets(), 1);
	TestEqual(TEXT("nothing is hit before it arrives"), Target->GetIntegrity(), Full);
	Test.Run(0.15f);
	TestEqual(TEXT("the bullet is gone once it hits"), Projectiles->GetNumBullets(), 0);
	TestEqual(TEXT("it did its damage, once"), Target->GetIntegrity(), Full - 25.f);

	// Gravity: over 50 m this slow bullet drops far more than the target's 1.5 m half-height, and lands short.
	Shot.Velocity = FVector(5000., 0., 0.);
	Projectiles->FireBullet(Shot);
	Test.Run(1.5f);
	TestEqual(TEXT("the dropped bullet is gone"), Projectiles->GetNumBullets(), 0);
	TestEqual(TEXT("a bullet that drops short misses"), Target->GetIntegrity(), Full - 25.f);

	// Range: a bullet is spent before a target beyond it.
	Shot.Velocity = FVector(20000., 0., 0.);
	Shot.GravityScale = 0.f;
	Shot.MaxDistance = 4000.f;
	Projectiles->FireBullet(Shot);
	Test.Run(0.5f);
	TestEqual(TEXT("the spent bullet is gone"), Projectiles->GetNumBullets(), 0);
	TestEqual(TEXT("a spent bullet does nothing"), Target->GetIntegrity(), Full - 25.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSShellTest, "FPS.Combat.Shells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSShellTest::RunTest(const FString& Parameters)
{
	FTestWorld Test;
	AFPSInfrastructure* Near = Test.SpawnStructure(FVector(350., 0., 150.));
	AFPSInfrastructure* Far = Test.SpawnStructure(FVector(3000., 0., 150.));
	const float Full = Near->GetIntegrity();

	// Dropped from 20 m onto open floor, 2 m from the near structure's face: about two seconds to fall.
	FFPSExplosionSpec Spec;
	Spec.Damage = 200.f;
	Spec.Radius = 500.f;
	AFPSShell* Shell = AFPSShell::Launch(Test.World, AFPSMortarShell::StaticClass(), FVector(0., 0., 2000.), FVector::ZeroVector, Spec, nullptr);
	if (!TestNotNull(TEXT("shell launched"), Shell))
	{
		return false;
	}

	Test.Run(1.f);
	TestTrue(TEXT("the shell is still falling"), IsValid(Shell));
	TestTrue(TEXT("and has fallen about 4.9 m"), FMath::IsNearlyEqual(Shell->GetActorLocation().Z, 2000. - 490., 20.));
	TestEqual(TEXT("no explosion yet"), Test.All<AFPSExplosion>().Num(), 0);

	Test.Run(1.3f);
	TestFalse(TEXT("the shell is used up"), IsValid(Shell));
	const TArray<AFPSExplosion*> Explosions = Test.All<AFPSExplosion>();
	if (TestEqual(TEXT("one explosion"), Explosions.Num(), 1))
	{
		TestTrue(TEXT("on the floor under the drop"), Explosions[0]->GetActorLocation().Equals(FVector::ZeroVector, 1.));
		TestEqual(TEXT("as big as the shell said"), Explosions[0]->GetRadius(), 500.f);
	}
	TestTrue(TEXT("the near structure is hurt"), Near->GetIntegrity() < Full);
	TestTrue(TEXT("but by less than the full damage"), Near->GetIntegrity() > Full - 200.f);
	TestEqual(TEXT("the far structure is untouched"), Far->GetIntegrity(), Full);

	Test.Run(4.f);
	TestEqual(TEXT("the explosion clears itself up"), Test.All<AFPSExplosion>().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSGrenadeRulesTest, "FPS.Combat.GrenadeRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSGrenadeRulesTest::RunTest(const FString& Parameters)
{
	FFPSGrenadeFlight Flight;
	Flight.ThrowSpeed = 1000.f;
	Flight.LoftDegrees = 10.f;
	Flight.InheritVelocity = 0.5f;
	Flight.Restitution = 0.4f;
	Flight.Friction = 0.25f;
	Flight.RestSpeed = 100.f;

	// The throw: lofted above the line of sight, never past straight up, and carried along with the thrower.
	const FVector Level = FFPSGrenadeRules::GetThrowVelocity(Flight, FRotator::ZeroRotator, FVector::ZeroVector);
	TestEqual(TEXT("thrown at the throw speed"), Level.Size(), 1000., 0.01);
	TestEqual(TEXT("lofted above a level look"), FMath::RadiansToDegrees(FMath::Atan2(Level.Z, Level.Size2D())), 10., 0.01);
	const FVector Steep = FFPSGrenadeRules::GetThrowVelocity(Flight, FRotator(85., 0., 0.), FVector::ZeroVector);
	TestTrue(TEXT("looking up does not throw it backwards"), Steep.X > 0. && Steep.Z > 990.);
	const FVector Running = FFPSGrenadeRules::GetThrowVelocity(Flight, FRotator::ZeroRotator, FVector(0., 600., 0.));
	TestEqual(TEXT("keeps part of the thrower's speed"), Running.Y, 300., 0.01);
	const FVector Hand = FFPSGrenadeRules::GetHandLocation(FVector::ZeroVector, FRotator::ZeroRotator);
	TestTrue(TEXT("the hand is ahead of the eye and to the right"), Hand.X > 0. && Hand.Y > 0.);

	// The bounce: restitution off the surface, friction along it.
	bool bAtRest = true;
	const FVector Off = FFPSGrenadeRules::Bounce(Flight, FVector(1000., 0., -500.), FVector::UpVector, bAtRest);
	TestTrue(TEXT("bounces up, slowed"), Off.Equals(FVector(750., 0., 200.), 0.01));
	TestFalse(TEXT("a fast grenade keeps going"), bAtRest);
	FFPSGrenadeRules::Bounce(Flight, FVector(60., 0., -100.), FVector::UpVector, bAtRest);
	TestTrue(TEXT("a slow one stays where it lands"), bAtRest);
	FFPSGrenadeRules::Bounce(Flight, FVector(-100., 0., 0.), FVector(1., 0., 0.), bAtRest);
	TestFalse(TEXT("but not on a wall"), bAtRest);
	TestEqual(TEXT("moving away from a surface is not a bounce"),
		FFPSGrenadeRules::Bounce(Flight, FVector(100., 0., 300.), FVector::UpVector, bAtRest), FVector(100., 0., 300.));

	// The fuse runs from priming.
	TestEqual(TEXT("a fresh fuse"), FFPSGrenadeRules::GetFuseLeft(4., 10., 10.), 4.);
	TestEqual(TEXT("a cooked fuse"), FFPSGrenadeRules::GetFuseLeft(4., 10., 12.5), 1.5);
	TestEqual(TEXT("a spent fuse"), FFPSGrenadeRules::GetFuseLeft(4., 10., 20.), 0.);

	// Everyone has one: it is in the catalogue and on every starter fitting.
	UFPSModuleDef* Frag = UFPSCatalog::Get().FindModule(TEXT("Grenade.Frag"));
	if (TestNotNull(TEXT("the frag grenade is in the catalogue"), Cast<UFPSGrenadeDef>(Frag)))
	{
		TestEqual(TEXT("in the grenade slot"), Frag->SlotType, EFPSSlotType::Grenade);
		TestEqual(TEXT("free, like the rest of the starter gear"), Frag->Price, 0);
	}
	for (const FFPSNamedFitting& Starter : UFPSFittingLibrary::GetStarterFittings())
	{
		TestTrue(*FString::Printf(TEXT("%s carries a grenade"), *Starter.Name.ToString()), Starter.Fitting.Modules.Contains(Frag));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSGrenadeTest, "FPS.Combat.Grenades",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSGrenadeTest::RunTest(const FString& Parameters)
{
	UFPSGrenadeDef* Frag = GetDefault<UFPSStarterEquipment>()->FragGrenade;
	if (!TestNotNull(TEXT("frag grenade"), Frag))
	{
		return false;
	}

	{
		// Tossed from 2 m up with three seconds of fuse: it lands, bounces, comes to rest and only then goes off.
		FTestWorld Test;
		AFPSGrenade* Grenade = AFPSGrenade::Launch(Test.World, Frag, FVector(0., 0., 200.), FVector(800., 0., 200.), 3.f, nullptr, nullptr);
		if (!TestNotNull(TEXT("grenade launched"), Grenade))
		{
			return false;
		}
		Test.Run(0.5f);
		TestEqual(TEXT("still on its way down"), Grenade->GetNumBounces(), 0);
		TestTrue(TEXT("moving along the throw"), Grenade->GetActorLocation().X > 300. && Grenade->GetActorLocation().Z > 100.);

		Test.Run(2.f);
		if (TestTrue(TEXT("the grenade outlasts its landing"), IsValid(Grenade)))
		{
			TestTrue(TEXT("it bounced"), Grenade->GetNumBounces() >= 2);
			TestTrue(TEXT("and came to rest"), Grenade->IsAtRest());
			TestEqual(TEXT("on the floor"), Grenade->GetActorLocation().Z, FFPSGrenadeRules::Radius, 0.5);
			TestTrue(TEXT("further on than where it first landed"), Grenade->GetActorLocation().X > 800.);
		}
		TestEqual(TEXT("no explosion before the fuse runs out"), Test.All<AFPSExplosion>().Num(), 0);

		const FVector Resting = IsValid(Grenade) ? Grenade->GetActorLocation() : FVector::ZeroVector;
		Test.Run(0.7f);
		TestFalse(TEXT("the grenade is used up"), IsValid(Grenade));
		const TArray<AFPSExplosion*> Explosions = Test.All<AFPSExplosion>();
		if (TestEqual(TEXT("one explosion"), Explosions.Num(), 1))
		{
			TestTrue(TEXT("where it lay"), Explosions[0]->GetActorLocation().Equals(Resting, 1.));
			TestEqual(TEXT("as big as the grenade says"), Explosions[0]->GetRadius(), Frag->Explosion.Radius);
		}
	}
	{
		// A fuse that runs out in the air goes off in the air.
		FTestWorld Test;
		AFPSGrenade::Launch(Test.World, Frag, FVector(0., 0., 300.), FVector(0., 0., 1500.), 1.f, nullptr, nullptr);
		Test.Run(1.2f);
		const TArray<AFPSExplosion*> Explosions = Test.All<AFPSExplosion>();
		if (TestEqual(TEXT("an air burst"), Explosions.Num(), 1))
		{
			TestTrue(TEXT("well off the ground"), Explosions[0]->GetActorLocation().Z > 1000.);
		}
	}
	{
		// In the hand: cooking, throwing, dying with it and holding it too long.
		FTestWorld Test;
		auto SpawnSoldier = [&Test](const FVector& Location)
		{
			AFPSCharacter* Soldier = Test.World->SpawnActor<AFPSCharacter>(Location, FRotator::ZeroRotator);
			if (Soldier)
			{
				Soldier->ApplyFitting(UFPSFittingLibrary::GetStarterFitting());
			}
			return Soldier;
		};

		AFPSCharacter* Thrower = SpawnSoldier(FVector(0., 0., 100.));
		if (!TestNotNull(TEXT("soldier"), Thrower))
		{
			return false;
		}
		UFPSGrenadeComponent* Grenades = Thrower->GetGrenades();
		TestEqual(TEXT("carries what the fitting says"), Grenades->GetCount(), Frag->Count);
		TestNull(TEXT("nothing to throw until one is primed"), Grenades->Throw());

		TestTrue(TEXT("primes a grenade"), Grenades->StartCooking());
		TestFalse(TEXT("only one in the hand at a time"), Grenades->StartCooking());
		Test.Run(1.f);
		TestTrue(TEXT("still in the hand"), Grenades->IsCooking());
		TestEqual(TEXT("the fuse runs while it is held"), Grenades->GetFuseLeft(), Frag->FuseSeconds - 1.f, 0.1f);

		AFPSGrenade* Thrown = Grenades->Throw();
		if (TestNotNull(TEXT("thrown on letting go"), Thrown))
		{
			TestEqual(TEXT("with the fuse that was left"), Thrown->GetFuseLeft(), Frag->FuseSeconds - 1.f, 0.1f);
			TestTrue(TEXT("from in front of the thrower"), Thrown->GetActorLocation().X > 10.);
			Thrown->Destroy();
		}
		TestFalse(TEXT("the hand is empty"), Grenades->IsCooking());
		TestEqual(TEXT("one fewer carried"), Grenades->GetCount(), Frag->Count - 1);

		// Killed with one primed: it drops where they stood and still goes off on time.
		TestTrue(TEXT("primes another"), Grenades->StartCooking());
		Test.Run(0.5f);
		const FVector Fell = Thrower->GetActorLocation();
		Thrower->KillSelf();
		TestTrue(TEXT("the holder is dead"), Thrower->IsDead());
		TestFalse(TEXT("and no longer holds it"), Grenades->IsCooking());
		const TArray<AFPSGrenade*> Dropped = Test.All<AFPSGrenade>();
		if (TestEqual(TEXT("the grenade is dropped"), Dropped.Num(), 1))
		{
			TestTrue(TEXT("where the holder fell"), FVector::Dist2D(Dropped[0]->GetActorLocation(), Fell) < 50.);
			TestEqual(TEXT("with its fuse still running"), Dropped[0]->GetFuseLeft(), Frag->FuseSeconds - 0.5f, 0.1f);
		}
		TestEqual(TEXT("not gone off yet"), Test.All<AFPSExplosion>().Num(), 0);
		Test.Run(1.f);
		const TArray<AFPSGrenade*> Fallen = Test.All<AFPSGrenade>();
		if (TestEqual(TEXT("it falls to the ground"), Fallen.Num(), 1))
		{
			TestTrue(TEXT("and lies there"), Fallen[0]->GetActorLocation().Z < 20.);
		}
		Test.Run(2.7f);
		TestEqual(TEXT("the dropped grenade is used up"), Test.All<AFPSGrenade>().Num(), 0);
		TestEqual(TEXT("in one explosion"), Test.All<AFPSExplosion>().Num(), 1);

		// Held to the end of the fuse it goes off in the hand.
		AFPSCharacter* Careless = SpawnSoldier(FVector(3000., 0., 100.));
		if (TestNotNull(TEXT("second soldier"), Careless))
		{
			// A pawn takes no damage in a world with no game mode, so a structure beside the holder shows the blast.
			AFPSInfrastructure* Beside = Test.SpawnStructure(FVector(3400., 0., 150.));
			const float Full = Beside->GetIntegrity();
			UFPSGrenadeComponent* Held = Careless->GetGrenades();
			Held->StartCooking();
			Test.Run(Frag->FuseSeconds + 0.2f);
			TestFalse(TEXT("the grenade has left the hand"), Held->IsCooking());
			TestEqual(TEXT("and is spent"), Held->GetCount(), Frag->Count - 1);
			TestEqual(TEXT("it was never thrown"), Test.All<AFPSGrenade>().Num(), 0);
			const TArray<AFPSExplosion*> Explosions = Test.All<AFPSExplosion>();
			if (TestEqual(TEXT("it went off"), Explosions.Num(), 1))
			{
				TestTrue(TEXT("in the holder's hand"), FVector::Dist2D(Explosions[0]->GetActorLocation(), Careless->GetActorLocation()) < 50.);
			}
			TestTrue(TEXT("and hurt what stood beside them"), Beside->GetIntegrity() < Full);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFPSFireMissionTest, "FPS.Command.FireMissions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFPSFireMissionTest::RunTest(const FString& Parameters)
{
	auto Call = [](FTestWorld& Test, UClass* MissionClass, const UFPSCommandAbilityDef* Ability, const FVector& Target)
	{
		const FTransform Transform(Target);
		AFPSCommandEffect* Mission = Test.World->SpawnActorDeferred<AFPSCommandEffect>(MissionClass, Transform);
		Mission->InitEffect(nullptr, 0, Ability);
		Mission->FinishSpawning(Transform);
	};

	// Counts the explosions as they happen; each lasts long enough to be seen by a check every half second.
	auto CountLandings = [this](FTestWorld& Test, float Seconds, const FVector& Target, float Within)
	{
		TSet<AFPSExplosion*> Seen;
		for (float Time = 0.f; Time < Seconds; Time += 0.5f)
		{
			Test.Run(0.5f, 1.f / 30.f);
			for (AFPSExplosion* Explosion : Test.All<AFPSExplosion>())
			{
				bool bAlready = false;
				Seen.Add(Explosion, &bAlready);
				if (!bAlready)
				{
					const FVector Location = Explosion->GetActorLocation();
					TestTrue(TEXT("shell lands on the floor"), FMath::Abs(Location.Z) < 1.);
					TestTrue(*FString::Printf(TEXT("shell lands within %.0f cm of the target (%.0f)"), Within, FVector::Dist2D(Location, Target)),
						FVector::Dist2D(Location, Target) <= Within);
				}
			}
		}
		return Seen.Num();
	};

	UFPSCommandAbilityDef* Mortar = NewObject<UFPSCommandAbilityDef>();
	Mortar->RequiredInfrastructure = FPSTags::Infrastructure_MortarBattery;
	const FVector Target(4000., 1000., 0.);

	{
		// Lobbed from the battery, 90 m away. Eight shells scattered within 6 m.
		FTestWorld Test;
		Test.SpawnStructure(FVector(-5000., 0., 150.), FPSTags::Infrastructure_MortarBattery);
		Call(Test, AFPSFireMission::StaticClass(), Mortar, Target);
		Test.Run(1.f);
		const TArray<AFPSShell*> Shells = Test.All<AFPSShell>();
		if (TestTrue(TEXT("the battery has fired"), Shells.Num() > 0))
		{
			TestTrue(TEXT("upwards, from the battery"), Shells[0]->GetLaunchVelocity().Z > 0. && Shells[0]->GetActorLocation().X < -2000.);
		}
		TestEqual(TEXT("every mortar shell lands"), CountLandings(Test, 14.f, Target, 605.f), 8);
		TestEqual(TEXT("the mission is over"), Test.All<AFPSFireMission>().Num(), 0);
	}
	{
		// A battery knocked out part-way through fires no more.
		FTestWorld Test;
		AFPSInfrastructure* Battery = Test.SpawnStructure(FVector(-5000., 0., 150.), FPSTags::Infrastructure_MortarBattery);
		Call(Test, AFPSFireMission::StaticClass(), Mortar, Target);
		Test.Run(1.5f);
		Battery->SetState(EFPSInfrastructureState::Disabled);
		const int32 Landed = CountLandings(Test, 14.f, Target, 605.f);
		TestTrue(TEXT("the shells already in the air land"), Landed > 0);
		TestTrue(TEXT("the rest are never fired"), Landed < 8);
	}
	{
		// With no structure the shells fall from overhead.
		FTestWorld Test;
		Call(Test, AFPSFireMission::StaticClass(), nullptr, Target);
		TestEqual(TEXT("every dropped shell lands"), CountLandings(Test, 10.f, Target, 605.f), 8);
	}
	{
		// Twelve bombs in a line 30 m long through the target, along the mission's facing (+X).
		FTestWorld Test;
		Call(Test, AFPSAirStrike::StaticClass(), nullptr, Target);
		Test.Run(1.f);
		const TArray<AFPSShell*> Bombs = Test.All<AFPSShell>();
		if (TestTrue(TEXT("bombs are away"), Bombs.Num() > 0))
		{
			TestTrue(TEXT("released high, short of the target, moving along the run"),
				Bombs[0]->GetLaunchVelocity().X > 1000. && Bombs[0]->GetActorLocation().Z > 2000. && Bombs[0]->GetActorLocation().X < Target.X);
		}
		TestEqual(TEXT("every bomb lands"), CountLandings(Test, 8.f, Target, 1500.f + 150.f + 5.f), 12);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
