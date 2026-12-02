// Console commands for looking at projectiles and explosions without setting a match up to earn them.
// They act for the local player, on the server only (so standalone, or the host of a listen server).

#include "Combat/FPSExplosion.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Command/FPSCommandEffect.h"
#include "Fitting/FPSCatalog.h"
#include "Fitting/FPSFittingTypes.h"
#include "Game/FPSFactionDef.h"
#include "Game/FPSPlayerState.h"
#include "Player/FPSCharacter.h"
#include "UI/FPSMenuSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

#if !UE_BUILD_SHIPPING

namespace
{
	/** The local player, and the point on the ground Distance ahead of where they are looking. */
	APlayerController* FindViewer(UWorld* World, float Distance, FVector& OutTarget, FVector& OutNormal)
	{
		APlayerController* Viewer = World && World->GetNetMode() != NM_Client ? World->GetFirstPlayerController() : nullptr;
		if (!Viewer)
		{
			return nullptr;
		}

		FVector Eye;
		FRotator Facing;
		Viewer->GetPlayerViewPoint(Eye, Facing);
		const FVector Ahead = Eye + FRotator(0., Facing.Yaw, 0.).Vector() * Distance;

		OutTarget = Ahead;
		OutNormal = FVector::UpVector;
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, Ahead + FVector(0., 0., 2000.), Ahead - FVector(0., 0., 5000.), ECC_Visibility))
		{
			OutTarget = Hit.ImpactPoint;
			OutNormal = Hit.ImpactNormal;
		}
		return Viewer;
	}

	float Number(const TArray<FString>& Args, int32 Index, float Default)
	{
		return Args.IsValidIndex(Index) ? FCString::Atof(*Args[Index]) : Default;
	}

	FAutoConsoleCommandWithWorldAndArgs ExplodeCommand(
		TEXT("fps.Explode"),
		TEXT("fps.Explode [Radius=400] [Distance=1200] [Damage=150]: sets off an explosion on the ground ahead of the local player."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FVector Target, Normal;
			if (APlayerController* Viewer = FindViewer(World, Number(Args, 1, 1200.f), Target, Normal))
			{
				FFPSExplosionSpec Spec;
				Spec.Radius = FMath::Max(1.f, Number(Args, 0, 400.f));
				Spec.Damage = Number(Args, 2, 150.f);
				AFPSExplosion::Detonate(World, Target, Normal, Spec, Viewer, nullptr);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs FireMissionCommand(
		TEXT("fps.FireMission"),
		TEXT("fps.FireMission <Mortar|Artillery|AirStrike> [Distance=3000]: calls the fire mission on the ground ahead of the local player, ")
		TEXT("skipping every check on rank, structures and cooldowns. It is fired by the team's structure if the map has one."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FString Kind = Args.IsValidIndex(0) ? Args[0] : TEXT("Mortar");
			UClass* MissionClass = Kind.Equals(TEXT("Artillery"), ESearchCase::IgnoreCase) ? AFPSArtilleryBarrage::StaticClass()
				: Kind.Equals(TEXT("AirStrike"), ESearchCase::IgnoreCase) ? AFPSAirStrike::StaticClass()
				: AFPSFireMission::StaticClass();

			FVector Target, Normal;
			APlayerController* Viewer = FindViewer(World, Number(Args, 1, 3000.f), Target, Normal);
			if (!Viewer)
			{
				return;
			}

			// The built-in ability that uses this mission says which structure fires it.
			const UFPSCommandAbilityDef* Ability = nullptr;
			for (const UFPSCommandAbilityDef* Candidate : UFPSBuiltInAbilities::Get())
			{
				if (Candidate->EffectClass == MissionClass)
				{
					Ability = Candidate;
				}
			}

			const AFPSPlayerState* Player = Viewer->GetPlayerState<AFPSPlayerState>();
			const FTransform Transform(FRotator(0., Viewer->GetControlRotation().Yaw, 0.), Target);
			if (AFPSCommandEffect* Mission = World->SpawnActorDeferred<AFPSCommandEffect>(MissionClass, Transform))
			{
				Mission->InitEffect(Viewer, Player ? Player->GetTeamId() : AFPSPlayerState::NoTeam, Ability);
				Mission->FinishSpawning(Transform);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs ForceFireCommand(
		TEXT("fps.ForceFire"),
		TEXT("fps.ForceFire <0|1>: holds or releases the local player's trigger."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const APlayerController* Viewer = World ? World->GetFirstPlayerController() : nullptr;
			if (AFPSCharacter* Character = Viewer ? Cast<AFPSCharacter>(Viewer->GetPawn()) : nullptr)
			{
				Character->ServerSetTriggerHeld(Number(Args, 0, 1.f) != 0.f);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs ForceGrenadeCommand(
		TEXT("fps.ForceGrenade"),
		TEXT("fps.ForceGrenade <0|1>: holds the local player's grenade key (1 primes a grenade and cooks it) or lets it go (0 throws it)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const APlayerController* Viewer = World ? World->GetFirstPlayerController() : nullptr;
			if (AFPSCharacter* Character = Viewer ? Cast<AFPSCharacter>(Viewer->GetPawn()) : nullptr)
			{
				Character->ServerSetGrenadeHeld(Number(Args, 0, 1.f) != 0.f);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs LookCommand(
		TEXT("fps.Look"),
		TEXT("fps.Look <Pitch> [Turn=0]: points the local player's view at this pitch (negative is down) and turns it by this many degrees."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (APlayerController* Viewer = World ? World->GetFirstPlayerController() : nullptr)
			{
				FRotator Facing = Viewer->GetControlRotation();
				Facing.Pitch = FMath::Clamp(Number(Args, 0, 0.f), -89.f, 89.f);
				Facing.Yaw += Number(Args, 1, 0.f);
				Viewer->SetControlRotation(Facing);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs DummyCommand(
		TEXT("fps.Dummy"),
		TEXT("fps.Dummy [Distance=400] [Frame id] [Crouch=0] [Turn=0]: stands a soldier in front of the local player in the starter fitting on that frame (e.g. Frame.Bulwark), facing them or turned from that by Turn degrees."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			FVector Target;
			FVector Normal;
			const APlayerController* Viewer = FindViewer(World, Number(Args, 0, 400.f), Target, Normal);
			if (!Viewer)
			{
				return;
			}

			FVector Eye;
			FRotator Facing;
			Viewer->GetPlayerViewPoint(Eye, Facing);
			const float HalfHeight = GetDefault<AFPSCharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			AFPSCharacter* Dummy = World->SpawnActor<AFPSCharacter>(Target + FVector(0., 0., HalfHeight + 2.), FRotator(0., Facing.Yaw + 180. + Number(Args, 3, 0.f), 0.), Params);
			if (!Dummy)
			{
				return;
			}

			FFPSFitting Fitting = UFPSFittingLibrary::GetStarterFitting();
			if (UFPSFrameDef* Frame = Args.IsValidIndex(1) ? UFPSCatalog::Get().FindFrame(FName(*Args[1])) : nullptr)
			{
				Fitting.Frame = Frame;
			}
			// Dressed as the viewer is, or as anyone if the viewer is not dressed.
			const AFPSCharacter* Mine = Cast<AFPSCharacter>(Viewer->GetPawn());
			const UFPSFactionDef* Faction = Mine ? Mine->GetLook().Faction.Get() : nullptr;
			if (!Faction && UFPSBuiltInFactions::Get().Num() > 0)
			{
				Faction = UFPSBuiltInFactions::Get()[0];
			}
			Dummy->ApplyFitting(Fitting, Faction);
			// Nobody is driving it, but it should still stand on the floor.
			Dummy->GetCharacterMovement()->bRunPhysicsWithNoController = true;
			Dummy->GetCharacterMovement()->SetDefaultMovementMode();
			if (Number(Args, 2, 0.f) != 0.f)
			{
				Dummy->Crouch();
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs MenuCommand(
		TEXT("fps.Menu"),
		TEXT("fps.Menu <Deploy|Pause|Squads|Loadout|FittingEditor|Clan|None>: opens that screen over whatever is showing; None closes the top one."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const APlayerController* Viewer = World ? World->GetFirstPlayerController() : nullptr;
			const ULocalPlayer* LocalPlayer = Viewer ? Viewer->GetLocalPlayer() : nullptr;
			UFPSMenuSubsystem* Menu = LocalPlayer ? LocalPlayer->GetSubsystem<UFPSMenuSubsystem>() : nullptr;
			if (!Menu || Args.Num() < 1)
			{
				return;
			}
			static const TPair<const TCHAR*, EFPSMenuScreen> Screens[] = {
				{ TEXT("Deploy"), EFPSMenuScreen::Deploy }, { TEXT("Pause"), EFPSMenuScreen::Pause }, { TEXT("Squads"), EFPSMenuScreen::Squads },
				{ TEXT("Loadout"), EFPSMenuScreen::Loadout }, { TEXT("FittingEditor"), EFPSMenuScreen::FittingEditor }, { TEXT("Clan"), EFPSMenuScreen::Clan } };
			for (const TPair<const TCHAR*, EFPSMenuScreen>& Screen : Screens)
			{
				if (Args[0].Equals(Screen.Key, ESearchCase::IgnoreCase))
				{
					Menu->PushOverlay(Screen.Value);
					return;
				}
			}
			Menu->PopOverlay();
		}));

	FAutoConsoleCommandWithWorldAndArgs AfterCommand(
		TEXT("fps.After"),
		TEXT("fps.After <Seconds> <Command...>: runs a console command after a delay, for scripting unattended runs from -ExecCmds."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World || Args.Num() < 2)
			{
				return;
			}
			TArray<FString> Words = Args;
			Words.RemoveAt(0);
			const FString Command = FString::Join(Words, TEXT(" "));

			FTimerHandle Handle;
			World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(World, [World, Command]()
			{
				// Through the viewport when there is one, as if typed at the console, so that its commands (screenshots) work too.
				if (GEngine->GameViewport && GEngine->GameViewport->GetWorld() == World)
				{
					GEngine->GameViewport->ConsoleCommand(Command);
				}
				else
				{
					GEngine->Exec(World, *Command);
				}
			}), FMath::Max(0.01f, FCString::Atof(*Args[0])), false);
		}));
}

#endif // !UE_BUILD_SHIPPING
