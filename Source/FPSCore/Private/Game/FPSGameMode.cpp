#include "Game/FPSGameMode.h"
#include "FPSCore.h"
#include "Game/FPSGameState.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSTeamState.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Command/FPSCommandEffect.h"
#include "Game/FPSObjective.h"
#include "Deployable/FPSDeployable.h"
#include "Player/FPSCharacter.h"
#include "Player/FPSHUD.h"
#include "Player/FPSPlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "TimerManager.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

AFPSGameMode::AFPSGameMode()
{
	GameStateClass = AFPSGameState::StaticClass();
	PlayerStateClass = AFPSPlayerState::StaticClass();
	DefaultPawnClass = AFPSCharacter::StaticClass();
	PlayerControllerClass = AFPSPlayerController::StaticClass();
	HUDClass = AFPSHUD::StaticClass();
}

void AFPSGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	TeamSize = FMath::Clamp(UGameplayStatics::GetIntOption(Options, TEXT("TeamSize"), TeamSize), 1, 64);
	MaxGearTier = FMath::Max(0, UGameplayStatics::GetIntOption(Options, TEXT("MaxTier"), MaxGearTier));
	AttackingTeamId = UGameplayStatics::GetIntOption(Options, TEXT("Attackers"), AttackingTeamId);
	if (GameSession)
	{
		GameSession->MaxPlayers = TeamSize * NumTeams;
	}
}

void AFPSGameMode::InitGameState()
{
	Super::InitGameState();

	AFPSGameState* FPSGameState = GetGameState<AFPSGameState>();
	if (!FPSGameState)
	{
		UE_LOG(LogFPSCore, Error, TEXT("AFPSGameMode requires a GameState derived from AFPSGameState."));
		return;
	}

	const FFPSCommandStructure Structure = FFPSCommandStructure::ForTeamSize(TeamSize, SquadSize);
	for (int32 Index = 0; Index < NumTeams; ++Index)
	{
		AFPSTeamState* Team = GetWorld()->SpawnActor<AFPSTeamState>();
		const EFPSTeamRole TeamRole = !bAttackDefend ? EFPSTeamRole::None
			: Index == AttackingTeamId ? EFPSTeamRole::Attacker : EFPSTeamRole::Defender;
		Team->InitTeam(static_cast<uint8>(Index), Structure, TeamRole);
		Team->SetReserves(TeamSize * ReservesPerPlayer);
		FPSGameState->AddTeam(Team);
	}

	TArray<UFPSCommandAbilityDef*> Abilities;
	for (UFPSCommandAbilityDef* Ability : CommandAbilities)
	{
		Abilities.Add(Ability);
	}
	if (Abilities.IsEmpty())
	{
		Abilities.Append(UFPSBuiltInAbilities::Get());
	}
	FPSGameState->SetCommandAbilities(Abilities);

	UE_LOG(LogFPSCore, Log, TEXT("Teams: %d x %d players (%d platoons x %d squads x %d)."),
		NumTeams, Structure.GetTeamCapacity(), Structure.PlatoonsPerCompany, Structure.SquadsPerPlatoon, Structure.SquadSize);
}

void AFPSGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Team first: the spawn point and the fitting both depend on it.
	AFPSPlayerState* Player = NewPlayer ? NewPlayer->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (Player && Player->GetTeamId() == AFPSPlayerState::NoTeam && !AssignToTeam(Player))
	{
		UE_LOG(LogFPSCore, Warning, TEXT("No team has room for %s."), *Player->GetPlayerName());
	}

	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
}

void AFPSGameMode::Logout(AController* Exiting)
{
	AFPSPlayerState* Player = Exiting ? Exiting->GetPlayerState<AFPSPlayerState>() : nullptr;
	const AFPSGameState* FPSGameState = GetGameState<AFPSGameState>();
	if (Player && FPSGameState)
	{
		if (AFPSTeamState* Team = FPSGameState->GetTeam(Player->GetTeamId()))
		{
			Team->RemovePlayer(Player);
		}
		Player->DestroyDeployables();
	}

	Super::Logout(Exiting);
}

bool AFPSGameMode::AssignToTeam(AFPSPlayerState* Player)
{
	const AFPSGameState* FPSGameState = GetGameState<AFPSGameState>();
	if (!FPSGameState)
	{
		return false;
	}

	AFPSTeamState* Best = nullptr;
	for (AFPSTeamState* Team : FPSGameState->GetTeams())
	{
		if (Team && !Team->GetRoster().IsFull() && (!Best || Team->GetNumPlayers() < Best->GetNumPlayers()))
		{
			Best = Team;
		}
	}
	return Best && Best->AddPlayer(Player);
}

AActor* AFPSGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// Player starts tagged "Team0", "Team1", ... belong to that team. Untagged maps fall back to the default.
	const AFPSPlayerState* PlayerState = Player ? Player->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (PlayerState && PlayerState->GetTeamId() != AFPSPlayerState::NoTeam)
	{
		const FName TeamTag(*FString::Printf(TEXT("Team%d"), PlayerState->GetTeamId()));
		TArray<APlayerStart*> Starts;
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			if (It->PlayerStartTag == TeamTag)
			{
				Starts.Add(*It);
			}
		}
		if (Starts.Num() > 0)
		{
			return Starts[FMath::RandHelper(Starts.Num())];
		}
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

EFPSFittingError AFPSGameMode::EquipLoadout(AFPSPlayerState* Player, const FFPSFitting& Fitting, int32 Copies)
{
	const EFPSFittingError Error = UFPSFittingLibrary::ValidateFitting(Fitting, MaxGearTier);
	if (Player && Error == EFPSFittingError::None)
	{
		FFPSLoadout Loadout;
		Loadout.Fitting = Fitting;
		Loadout.Copies = FMath::Max(0, Copies);
		Player->SetLoadout(Loadout);
	}
	return Error;
}

void AFPSGameMode::NotifyKilled(AController* Killer, AController* Victim)
{
	AFPSPlayerState* VictimState = Victim ? Victim->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (!VictimState || !IsMatchInProgress())
	{
		return;
	}

	VictimState->RecordDeath();

	AFPSPlayerState* KillerState = Killer ? Killer->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (KillerState && KillerState != VictimState && KillerState->GetTeamId() != VictimState->GetTeamId())
	{
		KillerState->RecordKill();
	}

	const AFPSGameState* FPSGameState = GetGameState<AFPSGameState>();
	AFPSTeamState* Team = FPSGameState ? FPSGameState->GetTeam(VictimState->GetTeamId()) : nullptr;
	if (Team && Team->ConsumeReserve() <= 0)
	{
		UE_LOG(LogFPSCore, Log, TEXT("Team %d is out of reserves."), Team->GetTeamId());

		// The surviving team with the most reserves wins.
		uint8 Winner = AFPSPlayerState::NoTeam;
		int32 BestReserves = 0;
		for (const AFPSTeamState* Other : FPSGameState->GetTeams())
		{
			if (Other && Other->GetReserves() > BestReserves)
			{
				BestReserves = Other->GetReserves();
				Winner = Other->GetTeamId();
			}
		}
		FinishMatch(Winner);
		return;
	}

	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this,
		[this, WeakVictim = TWeakObjectPtr<AController>(Victim)]()
		{
			AController* Controller = WeakVictim.Get();
			if (Controller && !Controller->GetPawn() && IsMatchInProgress())
			{
				RestartPlayer(Controller);
			}
		}), FMath::Max(0.01f, RespawnDelay), false);
}

void AFPSGameMode::NotifyObjectiveCaptured(AFPSObjective* Objective)
{
	if (!bAttackDefend || !IsMatchInProgress())
	{
		return;
	}

	UE_LOG(LogFPSCore, Log, TEXT("Objective %s captured."), Objective ? *Objective->GetObjectiveName() : TEXT("?"));
	for (TActorIterator<AFPSObjective> It(GetWorld()); It; ++It)
	{
		if (!It->IsCaptured())
		{
			return;
		}
	}
	FinishMatch(static_cast<uint8>(AttackingTeamId));
}

void AFPSGameMode::FinishMatch(uint8 WinningTeamId)
{
	if (!IsMatchInProgress())
	{
		return;
	}
	if (AFPSGameState* FPSGameState = GetGameState<AFPSGameState>())
	{
		FPSGameState->SetWinningTeamId(WinningTeamId);
	}
	UE_LOG(LogFPSCore, Log, TEXT("Match over. Winner: team %d."), WinningTeamId);
	EndMatch();
}

void AFPSGameMode::RespawnTeamNow(uint8 TeamId)
{
	if (!IsMatchInProgress())
	{
		return;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Controller = It->Get();
		const AFPSPlayerState* Player = Controller ? Controller->GetPlayerState<AFPSPlayerState>() : nullptr;
		if (Player && Player->GetTeamId() == TeamId && !Controller->GetPawn())
		{
			RestartPlayer(Controller);
		}
	}
}

bool AFPSGameMode::FindForwardSpawn(const AController* Player, FTransform& OutTransform) const
{
	const AFPSPlayerState* PlayerState = Player ? Player->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (!PlayerState || PlayerState->GetTeamId() == AFPSPlayerState::NoTeam)
	{
		return false;
	}

	const AActor* Spot = nullptr;
	for (TActorIterator<AFPSRallyPoint> It(GetWorld()); It && !Spot; ++It)
	{
		if (It->GetTeamId() == PlayerState->GetTeamId() && It->GetSquadIndex() == PlayerState->GetSquadIndex())
		{
			Spot = *It;
		}
	}
	if (!Spot)
	{
		const AActor* SquadBeacon = nullptr;
		for (TActorIterator<AFPSSpawnBeacon> It(GetWorld()); It && !Spot; ++It)
		{
			const AFPSPlayerState* BeaconOwner = It->GetOwningPlayer();
			if (BeaconOwner == PlayerState)
			{
				Spot = *It;
			}
			else if (!SquadBeacon && BeaconOwner && It->GetTeamId() == PlayerState->GetTeamId()
				&& BeaconOwner->GetSquadIndex() == PlayerState->GetSquadIndex())
			{
				SquadBeacon = *It;
			}
		}
		Spot = Spot ? Spot : SquadBeacon;
	}
	if (!Spot)
	{
		return false;
	}

	// Lifted so the pawn is not placed in the ground.
	OutTransform = FTransform(FRotator(0., Spot->GetActorRotation().Yaw, 0.), Spot->GetActorLocation() + FVector(0., 0., 100.));
	return true;
}

void AFPSGameMode::RestartPlayer(AController* NewPlayer)
{
	FTransform Transform;
	if (NewPlayer && !NewPlayer->IsPendingKillPending() && FindForwardSpawn(NewPlayer, Transform))
	{
		RestartPlayerAtTransform(NewPlayer, Transform);
		return;
	}
	Super::RestartPlayer(NewPlayer);
}
