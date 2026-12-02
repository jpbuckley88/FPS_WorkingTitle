#include "Game/FPSGameMode.h"
#include "FPSCore.h"
#include "Backend/FPSBackendSubsystem.h"
#include "Engine/GameInstance.h"
#include "Game/FPSGameState.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSTeamState.h"
#include "Game/FPSFactionDef.h"
#include "Game/FPSMatchRules.h"
#include "Game/FPSSpawnLibrary.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Command/FPSCommandEffect.h"
#include "Game/FPSObjective.h"
#include "Deployable/FPSDeployable.h"
#include "Economy/FPSEconomy.h"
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

	MatchMode = FFPSMatchModes::ForTeamSize(TeamSize);
	const FString ModeOption = UGameplayStatics::ParseOption(Options, TEXT("Mode"));
	if (!ModeOption.IsEmpty() && !FFPSMatchModes::Parse(ModeOption, MatchMode))
	{
		UE_LOG(LogFPSCore, Warning, TEXT("Unknown match mode '%s'; playing %s."), *ModeOption, *FFPSMatchModes::GetDisplayName(MatchMode).ToString());
	}
	bAutoDeploy = UGameplayStatics::GetIntOption(Options, TEXT("AutoDeploy"), bAutoDeploy ? 1 : 0) != 0;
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

	FPSGameState->SetMatchRules(MaxGearTier, bAutoDeploy, MaxTeamImbalance);
	FPSGameState->SetMatchMode(MatchMode, MatchMode == EFPSMatchMode::KingOfTheHill ? KingOfTheHillScoreLimit : DominationScoreLimit);

	TArray<const UFPSFactionDef*> TeamFactions;
	for (const UFPSFactionDef* Faction : Factions)
	{
		if (Faction)
		{
			TeamFactions.Add(Faction);
		}
	}
	if (TeamFactions.IsEmpty())
	{
		for (const UFPSFactionDef* Faction : UFPSBuiltInFactions::Get())
		{
			TeamFactions.Add(Faction);
		}
	}

	const FFPSCommandStructure Structure = FFPSCommandStructure::ForTeamSize(TeamSize, SquadSize);
	for (int32 Index = 0; Index < NumTeams; ++Index)
	{
		AFPSTeamState* Team = GetWorld()->SpawnActor<AFPSTeamState>();
		const EFPSTeamRole TeamRole = MatchMode != EFPSMatchMode::AttackDefend ? EFPSTeamRole::None
			: Index == AttackingTeamId ? EFPSTeamRole::Attacker : EFPSTeamRole::Defender;
		Team->InitTeam(static_cast<uint8>(Index), Structure, TeamRole, TeamFactions[Index % TeamFactions.Num()]);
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

	UE_LOG(LogFPSCore, Log, TEXT("%s. Teams: %d x %d players (%d platoons x %d squads x %d)."),
		*FFPSMatchModes::GetDisplayName(MatchMode).ToString(),
		NumTeams, Structure.GetTeamCapacity(), Structure.PlatoonsPerCompany, Structure.SquadsPerPlatoon, Structure.SquadSize);
}

void AFPSGameMode::StartPlay()
{
	SetUpObjectives();
	if (FFPSMatchModes::UsesScore(MatchMode))
	{
		GetWorldTimerManager().SetTimer(ScoreTimer, this, &AFPSGameMode::AwardScore, 1.f, true);
	}

	const UGameInstance* GameInstance = GetGameInstance();
	const UFPSBackendSubsystem* Backend = GameInstance ? GameInstance->GetSubsystem<UFPSBackendSubsystem>() : nullptr;
	if (Backend && Backend->IsEnabled())
	{
		if (Backend->CanActAsServer())
		{
			GetWorldTimerManager().SetTimer(WalletReportTimer, this, &AFPSGameMode::ReportWallets, WalletReportInterval, true);
		}
		else
		{
			UE_LOG(LogFPSCore, Warning, TEXT("This match has no server key for the back end, so players' marks and clans cannot be loaded; everyone plays on the starters."));
		}
	}

	Super::StartPlay();
}

void AFPSGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The host leaving ends the match for everyone with no Logout for each.
	ReportWallets();
	Super::EndPlay(EndPlayReason);
}

void AFPSGameMode::ReportWallet(AFPSPlayerState* Player)
{
	const UGameInstance* GameInstance = GetGameInstance();
	UFPSBackendSubsystem* Backend = GameInstance ? GameInstance->GetSubsystem<UFPSBackendSubsystem>() : nullptr;
	if (Backend && Backend->CanActAsServer() && Player && Player->GetAccountId() != 0)
	{
		Backend->AdjustWallet(Player->GetAccountId(), Player->TakeUnreportedMarks(), TEXT("match"));
	}
}

void AFPSGameMode::ReportWallets()
{
	if (const AGameStateBase* State = GameState)
	{
		for (APlayerState* PlayerState : State->PlayerArray)
		{
			ReportWallet(Cast<AFPSPlayerState>(PlayerState));
		}
	}
}

void AFPSGameMode::SetUpObjectives()
{
	// By name, so the choice of hill does not depend on the order the map loaded in.
	TArray<AFPSObjective*> Objectives;
	for (TActorIterator<AFPSObjective> It(GetWorld()); It; ++It)
	{
		Objectives.Add(*It);
	}
	Objectives.Sort([](const AFPSObjective& A, const AFPSObjective& B) { return A.GetObjectiveName() < B.GetObjectiveName(); });

	int32 OnlyIndex = INDEX_NONE;
	if (MatchMode == EFPSMatchMode::KingOfTheHill)
	{
		TArray<FVector> Locations;
		for (const AFPSObjective* Objective : Objectives)
		{
			Locations.Add(Objective->GetActorLocation());
		}
		OnlyIndex = FFPSMatchModes::PickHill(Locations);
	}

	for (int32 Index = 0; Index < Objectives.Num(); ++Index)
	{
		Objectives[Index]->SetActive(FFPSMatchModes::UsesObjectives(MatchMode) && (OnlyIndex == INDEX_NONE || OnlyIndex == Index));
	}

	if (FFPSMatchModes::UsesObjectives(MatchMode) && Objectives.IsEmpty())
	{
		UE_LOG(LogFPSCore, Warning, TEXT("%s needs at least one AFPSObjective on the map; this match can only end on reserves."),
			*FFPSMatchModes::GetDisplayName(MatchMode).ToString());
	}
}

void AFPSGameMode::AwardScore()
{
	const AFPSGameState* FPSGameState = GetGameState<AFPSGameState>();
	if (!FPSGameState || !IsMatchInProgress())
	{
		return;
	}

	for (TActorIterator<AFPSObjective> It(GetWorld()); It; ++It)
	{
		if (AFPSTeamState* Team = FPSGameState->GetTeam(It->GetScoringTeamId()))
		{
			Team->AddScore(1);
		}
	}

	TArray<int32, TInlineAllocator<4>> Scores;
	for (const AFPSTeamState* Team : FPSGameState->GetTeams())
	{
		Scores.Add(Team ? Team->GetScore() : 0);
	}
	const int32 Winner = FFPSMatchModes::FindScoreWinner(Scores, FPSGameState->GetScoreLimit());
	if (FPSGameState->GetTeams().IsValidIndex(Winner) && FPSGameState->GetTeams()[Winner])
	{
		FinishMatch(FPSGameState->GetTeams()[Winner]->GetTeamId());
	}
}

void AFPSGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Normally the player picks a faction and deploys from the menus, so they start with no
	// team and no pawn. When auto-deploying, team first: the spawn point depends on it.
	AFPSPlayerState* Player = NewPlayer ? NewPlayer->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (bAutoDeploy && Player && Player->GetTeamId() == AFPSPlayerState::NoTeam && !AssignToTeam(Player))
	{
		UE_LOG(LogFPSCore, Warning, TEXT("No team has room for %s."), *Player->GetPlayerName());
	}

	Super::HandleStartingNewPlayer_Implementation(NewPlayer);
}

bool AFPSGameMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
	// Without auto-deploy the only way in is RequestDeploy.
	return bAutoDeploy && Super::PlayerCanRestart_Implementation(Player);
}

bool AFPSGameMode::RequestJoinTeam(APlayerController* Player, uint8 TeamId)
{
	AFPSPlayerState* PlayerState = Player ? Player->GetPlayerState<AFPSPlayerState>() : nullptr;
	const AFPSGameState* FPSGameState = GetGameState<AFPSGameState>();
	if (!PlayerState || !FPSGameState || HasMatchEnded())
	{
		return false;
	}

	const uint8 OldTeamId = PlayerState->GetTeamId();
	const bool bSwitching = OldTeamId != AFPSPlayerState::NoTeam;
	if (TeamId == AFPSPlayerState::NoTeam)
	{
		// Auto-assignment is for players who have no team yet.
		if (bSwitching)
		{
			return false;
		}
		TeamId = FPSGameState->PickAutoTeam(PlayerState);
	}

	AFPSTeamState* NewTeam = FPSGameState->GetTeam(TeamId);
	const float Now = GetWorld()->GetTimeSeconds();
	if (!NewTeam || !FPSGameState->CanPlayerJoinTeam(PlayerState, TeamId)
		|| (bSwitching && Now < PlayerState->GetNextTeamSwitchServerTime()))
	{
		return false;
	}

	if (bSwitching)
	{
		// Leaving a side while alive is a death like any other, so it cannot be used to dodge one.
		if (AFPSCharacter* Character = Cast<AFPSCharacter>(Player->GetPawn()))
		{
			Character->KillSelf();
			if (HasMatchEnded())
			{
				return false;
			}
		}
		PlayerState->DestroyDeployables();
		if (AFPSTeamState* OldTeam = FPSGameState->GetTeam(OldTeamId))
		{
			OldTeam->RemovePlayer(PlayerState);
		}
		PlayerState->SetNextTeamSwitchServerTime(Now + TeamSwitchCooldown);
	}
	return NewTeam->AddPlayer(PlayerState);
}

namespace
{
	/** Where a pawn stands when it spawns on a forward spawn point: lifted so it is not placed in the ground. */
	FTransform GetForwardSpawnTransform(const AActor& Spot)
	{
		return FTransform(FRotator(0., Spot.GetActorRotation().Yaw, 0.), Spot.GetActorLocation() + FVector(0., 0., 100.));
	}
}

bool AFPSGameMode::RequestDeploy(APlayerController* Player, AActor* SpawnPoint)
{
	const AFPSPlayerState* PlayerState = Player ? Player->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (!PlayerState || Player->IsPendingKillPending()
		|| !FFPSSpawnRules::CanDeployNow(IsMatchInProgress(), PlayerState->GetTeamId() != AFPSPlayerState::NoTeam,
			Player->GetPawn() != nullptr, GetWorld()->GetTimeSeconds(), PlayerState->GetNextDeployServerTime())
		|| !FFPSSpawnLibrary::CanPlayerUse(PlayerState, SpawnPoint))
	{
		return false;
	}

	if (SpawnPoint)
	{
		RestartPlayerAtTransform(Player, GetForwardSpawnTransform(*SpawnPoint));
	}
	else
	{
		// Base: skips this class's RestartPlayer, which would pick a forward spawn for them.
		Super::RestartPlayer(Player);
	}
	return Player->GetPawn() != nullptr;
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
	ReportWallet(Player);

	Super::Logout(Exiting);
}

bool AFPSGameMode::AssignToTeam(AFPSPlayerState* Player)
{
	const AFPSGameState* FPSGameState = GetGameState<AFPSGameState>();
	if (!FPSGameState)
	{
		return false;
	}

	AFPSTeamState* Team = FPSGameState->GetTeam(FPSGameState->PickAutoTeam(Player));
	return Team && Team->AddPlayer(Player);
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

EFPSFittingError AFPSGameMode::EquipLoadout(AFPSPlayerState* Player, const FFPSFitting& Fitting)
{
	EFPSFittingError Error = UFPSFittingLibrary::ValidateFitting(Fitting, MaxGearTier);
	if (Player && Error == EFPSFittingError::None)
	{
		if (!FFPSEconomy::CanAfford(Player->GetMarks(), UFPSFittingLibrary::GetFittingPrice(Fitting)))
		{
			return EFPSFittingError::CannotAfford;
		}
		FFPSLoadout Loadout;
		Loadout.Fitting = Fitting;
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
		KillerState->AddMarks(FFPSEconomy::KillReward);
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

	VictimState->SetNextDeployServerTime(GetWorld()->GetTimeSeconds() + RespawnDelay);
	if (!bAutoDeploy)
	{
		// The player deploys from the deploy screen once the delay has passed.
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
	UE_LOG(LogFPSCore, Log, TEXT("Objective %s captured."), Objective ? *Objective->GetObjectiveName() : TEXT("?"));
	if (MatchMode != EFPSMatchMode::AttackDefend || !IsMatchInProgress())
	{
		return;
	}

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

		// Everyone who saw it through is paid, and whoever is still standing keeps their fitting's worth.
		for (APlayerState* PlayerState : FPSGameState->PlayerArray)
		{
			AFPSPlayerState* Player = Cast<AFPSPlayerState>(PlayerState);
			if (Player && Player->GetTeamId() != AFPSPlayerState::NoTeam)
			{
				Player->AddMarks(FFPSEconomy::GetMatchPayout(Player->GetTeamId() == WinningTeamId));
				Player->RefundDeployedFitting();
				Player->ForceNetUpdate();
			}
		}
		ReportWallets();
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
		AFPSPlayerState* Player = Controller ? Controller->GetPlayerState<AFPSPlayerState>() : nullptr;
		if (Player && Player->GetTeamId() == TeamId && !Controller->GetPawn())
		{
			if (bAutoDeploy)
			{
				RestartPlayer(Controller);
			}
			else
			{
				// Each player still chooses where to deploy, but no longer has to wait.
				Player->SetNextDeployServerTime(GetWorld()->GetTimeSeconds());
			}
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

	OutTransform = GetForwardSpawnTransform(*Spot);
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

void AFPSGameMode::FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation)
{
	// The pawn exists, so the deploy is going ahead. Charged before the pawn is possessed,
	// which is when it puts on whatever fitting the player can pay for.
	if (AFPSPlayerState* Player = NewPlayer ? NewPlayer->GetPlayerState<AFPSPlayerState>() : nullptr)
	{
		Player->PayForDeploy();
	}
	Super::FinishRestartPlayer(NewPlayer, StartRotation);
}
