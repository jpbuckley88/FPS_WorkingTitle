#pragma once

#include "CoreMinimal.h"
#include "FPSCommandTypes.generated.h"

/** Rungs of the chain of command, ordered lowest to highest. */
UENUM(BlueprintType)
enum class EFPSCommandTier : uint8
{
	None,
	Squad,
	Platoon,
	Company
};

/** Which side of an attack/defend match a team is on. None = a symmetric mode (the team may use every ability), or "either side" on an ability. */
UENUM(BlueprintType)
enum class EFPSTeamRole : uint8
{
	None,
	Attacker,
	Defender
};

/** Why a leader can or cannot use a command ability right now. */
UENUM(BlueprintType)
enum class EFPSCommandAbilityStatus : uint8
{
	Ready,
	/** The player does not hold a post of the required tier. */
	NoAuthority,
	/** The ability belongs to the other side (attacker-only or defender-only). */
	WrongRole,
	/** The team holds no operational structure of the required type. */
	MissingInfrastructure,
	/** An operational enemy structure blocks it. */
	Blocked,
	/** The leader is standing in an enemy jamming field. */
	Jammed,
	OnCooldown
};

/**
 * Shape of one team's chain of command. Everything that depends on the hierarchy reads it from
 * here, so the same code runs a 16-player team and a 64-player team.
 */
USTRUCT(BlueprintType)
struct FPSCORE_API FFPSCommandStructure
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Command", meta = (ClampMin = 1))
	int32 SquadSize = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Command", meta = (ClampMin = 1))
	int32 SquadsPerPlatoon = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Command", meta = (ClampMin = 1))
	int32 PlatoonsPerCompany = 1;

	/**
	 * Whether the team has a company leader (the commander) over its platoon leaders. Only the
	 * largest match size does; a team with a single platoon never has one either way.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Command")
	bool bHasCompanyLeader = true;

	/**
	 * When the team is too small to have platoon leaders (a single squad), its squad leader also
	 * wields the platoon tier. The company tier is never inherited: the commander's abilities
	 * exist only in a match that has a commander.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Command")
	bool bTopLeaderInheritsHigherTiers = true;

	int32 GetNumPlatoons() const { return PlatoonsPerCompany; }
	int32 GetNumSquads() const { return SquadsPerPlatoon * PlatoonsPerCompany; }
	int32 GetTeamCapacity() const { return SquadSize * GetNumSquads(); }
	int32 GetPlatoonOfSquad(int32 SquadIndex) const { return SquadIndex / SquadsPerPlatoon; }

	/** Highest tier that has its own leader post in this structure. */
	EFPSCommandTier GetHighestTier() const;

	/**
	 * Default structure for a team of the given size:
	 * 16 -> 1 platoon x 2 squads, 32 -> 2 platoons x 2 squads, 64 -> 2 platoons x 4 squads.
	 * Only teams of more than four squads (64) get a company leader.
	 */
	static FFPSCommandStructure ForTeamSize(int32 TeamSize, int32 InSquadSize = 8);
};
