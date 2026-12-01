#pragma once

#include "CoreMinimal.h"
#include "FPSMatchMode.generated.h"

/** How a match is won. Every mode also ends when a team runs out of reserves. */
UENUM(BlueprintType)
enum class EFPSMatchMode : uint8
{
	/** No objectives: every death costs a reserve and the team that runs out loses. */
	TeamDeathmatch,
	/** One control point. A team scores while it owns the hill and stands on it unopposed. */
	KingOfTheHill,
	/** Every control point scores for the team that owns it. */
	Domination,
	/** One side attacks and wins by capturing every objective; a captured objective stays captured. */
	AttackDefend
};

/**
 * Match mode rules as pure functions, shared by the server, the HUD and the menus. No world
 * needed, so they are unit tested directly.
 */
struct FPSCORE_API FFPSMatchModes
{
	/** The mode played at a match size: up to 16 a side is team deathmatch, up to 32 king of the hill, larger is domination. */
	static EFPSMatchMode ForTeamSize(int32 TeamSize);

	static FText GetDisplayName(EFPSMatchMode Mode);

	/** Reads the ?Mode= travel option (TDM, KOTH, Domination, AttackDefend; case does not matter). False if it is not a mode. */
	static bool Parse(const FString& Text, EFPSMatchMode& OutMode);

	/** True if teams earn score from control points in this mode. */
	static bool UsesScore(EFPSMatchMode Mode);

	/** True if the mode is played around objectives at all. */
	static bool UsesObjectives(EFPSMatchMode Mode);

	/**
	 * The team that has won on score: the one with the highest score once it has reached Limit.
	 * INDEX_NONE while nobody has, or while the leaders are level (play goes on until one is ahead).
	 */
	static int32 FindScoreWinner(TConstArrayView<int32> Scores, int32 Limit);

	/**
	 * Which of a map's objectives is the hill: the one nearest the middle of them all, so it is
	 * as fair as the map allows. Ties go to the lowest index. INDEX_NONE if there are none.
	 */
	static int32 PickHill(TConstArrayView<FVector> ObjectiveLocations);
};

/** Who holds a control point and how far a capture has got. */
USTRUCT()
struct FPSCORE_API FFPSCaptureState
{
	GENERATED_BODY()

	static constexpr uint8 NoTeam = 255;

	/** The team that holds the point, or NoTeam while it is neutral. */
	UPROPERTY()
	uint8 OwnerTeamId = NoTeam;

	/** The team whose capture Progress belongs to, or NoTeam when there is none. */
	UPROPERTY()
	uint8 CapturingTeamId = NoTeam;

	/** 0..1. */
	UPROPERTY()
	float Progress = 0.f;

	/**
	 * Moves the capture on by DeltaSeconds. CapturerTeamId is the one team standing on the point
	 * (NoTeam if it is empty) and NumCapturers how many of them there are; bContested means two
	 * sides are on it, which freezes it. A team alone on a point it does not own first wears
	 * down anyone else's progress, then builds its own; an empty point, or one with only its
	 * owner on it, loses progress. Returns true when the point changes hands.
	 */
	bool Advance(uint8 CapturerTeamId, int32 NumCapturers, bool bContested, float DeltaSeconds, float CaptureSeconds, int32 MaxCapturers);
};
