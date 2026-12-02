#include "Game/FPSTeamState.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSFactionDef.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Command/FPSCommandEffect.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameStateBase.h"
#include "Infrastructure/FPSInfrastructureSubsystem.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AFPSTeamState::AFPSTeamState()
{
	bReplicates = true;
	bAlwaysRelevant = true;
}

void AFPSTeamState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSTeamState, TeamId);
	DOREPLIFETIME(AFPSTeamState, Roster);
	DOREPLIFETIME(AFPSTeamState, Reserves);
	DOREPLIFETIME(AFPSTeamState, Score);
	DOREPLIFETIME(AFPSTeamState, TeamRole);
	DOREPLIFETIME(AFPSTeamState, Faction);
	DOREPLIFETIME(AFPSTeamState, Cooldowns);
}

void AFPSTeamState::InitTeam(uint8 InTeamId, const FFPSCommandStructure& Structure, EFPSTeamRole InRole, const UFPSFactionDef* InFaction)
{
	TeamId = InTeamId;
	TeamRole = InRole;
	Faction = InFaction;
	Roster.Init(Structure);
}

FText AFPSTeamState::GetDisplayName() const
{
	return Faction ? Faction->DisplayName : FText::Format(INVTEXT("Team {0}"), FText::AsNumber(TeamId + 1));
}

FLinearColor AFPSTeamState::GetColour() const
{
	return Faction ? Faction->Colour : FLinearColor::White;
}

void AFPSTeamState::SetReserves(int32 InReserves)
{
	if (HasAuthority())
	{
		Reserves = FMath::Max(0, InReserves);
	}
}

int32 AFPSTeamState::ConsumeReserve()
{
	if (HasAuthority())
	{
		Reserves = FMath::Max(0, Reserves - 1);
	}
	return Reserves;
}

void AFPSTeamState::AddScore(int32 Points)
{
	if (HasAuthority())
	{
		Score = FMath::Max(0, Score + Points);
	}
}

bool AFPSTeamState::AddPlayer(AFPSPlayerState* Player)
{
	if (!HasAuthority() || !Player)
	{
		return false;
	}

	// Clan mates already on the team: the player goes in a squad with them if one has room.
	TArray<int32> ClanMateIds;
	if (const AGameStateBase* GameState = GetWorld()->GetGameState())
	{
		for (const APlayerState* Other : GameState->PlayerArray)
		{
			const AFPSPlayerState* FPSOther = Cast<AFPSPlayerState>(Other);
			if (FPSOther && FPSOther->GetTeamId() == TeamId && Player->IsClanMateOf(FPSOther))
			{
				ClanMateIds.Add(FPSOther->GetPlayerId());
			}
		}
	}

	int32 SquadIndex = INDEX_NONE;
	if (!Roster.AddPlayer(Player->GetPlayerId(), SquadIndex, ClanMateIds))
	{
		return false;
	}
	Roster.FillVacantPosts();
	Player->SetAssignment(TeamId, SquadIndex);
	ForceNetUpdate();
	return true;
}

void AFPSTeamState::RemovePlayer(AFPSPlayerState* Player)
{
	if (HasAuthority() && Player && Roster.RemovePlayer(Player->GetPlayerId()))
	{
		Roster.FillVacantPosts();
		Player->SetAssignment(AFPSPlayerState::NoTeam, INDEX_NONE);
		ForceNetUpdate();
	}
}

bool AFPSTeamState::MovePlayerToSquad(AFPSPlayerState* Player, int32 SquadIndex)
{
	if (!HasAuthority() || !Player || !Roster.MovePlayer(Player->GetPlayerId(), SquadIndex))
	{
		return false;
	}
	Roster.FillVacantPosts();
	Player->SetAssignment(TeamId, SquadIndex);
	ForceNetUpdate();
	return true;
}

bool AFPSTeamState::AppointSquadLeader(int32 SquadIndex, const APlayerState* Player)
{
	if (!HasAuthority() || !Player || !Roster.SetSquadLeader(SquadIndex, Player->GetPlayerId()))
	{
		return false;
	}
	ForceNetUpdate();
	return true;
}

bool AFPSTeamState::AppointPlatoonLeader(int32 PlatoonIndex, const APlayerState* Player)
{
	if (!HasAuthority() || !Roster.SetPlatoonLeader(PlatoonIndex, Player ? Player->GetPlayerId() : INDEX_NONE))
	{
		return false;
	}
	ForceNetUpdate();
	return true;
}

bool AFPSTeamState::AppointCompanyLeader(const APlayerState* Player)
{
	if (!HasAuthority() || !Roster.SetCompanyLeader(Player ? Player->GetPlayerId() : INDEX_NONE))
	{
		return false;
	}
	ForceNetUpdate();
	return true;
}

bool AFPSTeamState::HasCommandAuthority(const APlayerState* Player, EFPSCommandTier Tier) const
{
	return Player && Roster.HasAuthorityAt(Player->GetPlayerId(), Tier);
}

double AFPSTeamState::GetServerTime() const
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	return GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
}

EFPSCommandAbilityStatus AFPSTeamState::GetCommandAbilityStatus(const APlayerState* Player, const UFPSCommandAbilityDef* Ability) const
{
	if (!Ability || !HasCommandAuthority(Player, Ability->RequiredTier))
	{
		return EFPSCommandAbilityStatus::NoAuthority;
	}
	// Sides only exist in attack/defend; in a symmetric match both teams have the whole roster.
	if (TeamRole != EFPSTeamRole::None && Ability->RequiredRole != EFPSTeamRole::None && Ability->RequiredRole != TeamRole)
	{
		return EFPSCommandAbilityStatus::WrongRole;
	}

	const APawn* Pawn = Player->GetPawn();
	if (Pawn && AFPSJammingField::IsJammed(GetWorld(), TeamId, Pawn->GetActorLocation()))
	{
		return EFPSCommandAbilityStatus::Jammed;
	}

	const UWorld* World = GetWorld();
	const UFPSInfrastructureSubsystem* Infrastructure = World ? World->GetSubsystem<UFPSInfrastructureSubsystem>() : nullptr;
	if (Ability->RequiredInfrastructure.IsValid()
		&& (!Infrastructure || !Infrastructure->TeamHasOperational(TeamId, Ability->RequiredInfrastructure)))
	{
		return EFPSCommandAbilityStatus::MissingInfrastructure;
	}
	if (Ability->BlockedByEnemyInfrastructure.IsValid()
		&& Infrastructure && Infrastructure->EnemyHasOperational(TeamId, Ability->BlockedByEnemyInfrastructure))
	{
		return EFPSCommandAbilityStatus::Blocked;
	}
	if (Cooldowns.GetRemaining(Ability, Player->GetPlayerId(), GetServerTime()) > 0.0)
	{
		return EFPSCommandAbilityStatus::OnCooldown;
	}
	return EFPSCommandAbilityStatus::Ready;
}

bool AFPSTeamState::CanUseCommandAbility(const APlayerState* Player, const UFPSCommandAbilityDef* Ability) const
{
	return GetCommandAbilityStatus(Player, Ability) == EFPSCommandAbilityStatus::Ready;
}

float AFPSTeamState::GetCommandCooldownRemaining(const APlayerState* Player, const UFPSCommandAbilityDef* Ability) const
{
	return Player ? static_cast<float>(Cooldowns.GetRemaining(Ability, Player->GetPlayerId(), GetServerTime())) : 0.f;
}

bool AFPSTeamState::UseCommandAbility(AController* Leader, const UFPSCommandAbilityDef* Ability, const FVector& TargetLocation)
{
	const APlayerState* Player = Leader ? Leader->GetPlayerState<APlayerState>() : nullptr;
	if (!HasAuthority() || !CanUseCommandAbility(Player, Ability))
	{
		return false;
	}

	if (Ability->EffectClass)
	{
		// Faces the way the leader faces, for effects with a direction (e.g. a strafing run).
		const FTransform Transform(FRotator(0., Leader->GetControlRotation().Yaw, 0.), TargetLocation);
		AFPSCommandEffect* Effect = GetWorld()->SpawnActorDeferred<AFPSCommandEffect>(Ability->EffectClass, Transform, this, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Effect)
		{
			return false;
		}
		Effect->InitEffect(Leader, TeamId, Ability);
		Effect->FinishSpawning(Transform);
	}

	Cooldowns.Start(Ability, Player->GetPlayerId(), GetServerTime(), Ability->CooldownSeconds);
	ForceNetUpdate();
	return true;
}
