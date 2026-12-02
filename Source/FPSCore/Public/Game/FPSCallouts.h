#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "FPSCallouts.generated.h"

class AActor;

/**
 * What a callout says. Tapping the callout key picks Location or Enemy from what is under the
 * crosshair; holding it opens a wheel to choose any of them.
 */
UENUM()
enum class EFPSCalloutType : uint8
{
	/** A place, with nothing more to say about it. */
	Location,
	/** An enemy. On a soldier or deployable it follows the target; otherwise it marks where enemies are. Shown to the whole team. */
	Enemy,
	/** A place to attack. */
	Attack,
	/** A place to hold. */
	Defend,
	/** The caller wants ammunition. Placed on the caller. */
	NeedAmmo,
	/** The caller wants repairs. Placed on the caller. */
	NeedRepair,
};

/**
 * Something a player pointed out with the callout key. The server decides what it is and who
 * is told; each of those clients keeps it on a board until it runs out.
 */
USTRUCT()
struct FPSCORE_API FFPSCallout
{
	GENERATED_BODY()

	UPROPERTY()
	EFPSCalloutType Type = EFPSCalloutType::Location;

	/** Player id of whoever made it. */
	UPROPERTY()
	int32 AuthorId = INDEX_NONE;

	/** The enemy called out. Null for a place, and on a client that does not have the actor. */
	UPROPERTY()
	TWeakObjectPtr<AActor> Target;

	/** The place, or where the enemy was when called out. */
	UPROPERTY()
	FVector_NetQuantize Location = FVector::ZeroVector;

	/** Local world time it went on the board. Not sent. */
	double Time = 0.0;

	/** True if it had a target when it went on the board, so it ends when the target does. Not sent. */
	bool bTracksTarget = false;

	/** Where to draw it now: on the target while there is one, otherwise where it was made. */
	FVector GetCurrentLocation() const;
};

/** The rules of calling out, shared by the server and the client that asks. Pure. */
struct FPSCORE_API FFPSCalloutRules
{
	/** How long a called-out place stays up. */
	static constexpr double LocationLifetime = 12.0;

	/** How long a called-out enemy stays marked. Short: it follows them through cover. */
	static constexpr double EnemyLifetime = 6.0;

	/** Least time between one player's callouts. */
	static constexpr double MinInterval = 0.5;

	/** Furthest a callout can be made, in cm. */
	static constexpr double MaxRange = 30000.0;

	/** An enemy this close to the crosshair is called out even if the aim is not exactly on them. */
	static constexpr double AimConeDegrees = 1.5;

	/** How far the point an enemy was seen at may be from where the server has them, in cm. */
	static constexpr double TargetSlack = 300.0;

	static double GetLifetime(EFPSCalloutType Type);

	/** False for a value that is not one of the types, as a tampered client could send. */
	static bool IsValidType(EFPSCalloutType Type);

	/** True for the callouts that ask for something and so sit on the caller, not where they aim. */
	static bool IsRequest(EFPSCalloutType Type);

	/** Short name for the wheel and the marker. */
	static FText GetDisplayName(EFPSCalloutType Type);

	static bool CanCallOut(double Now, double LastCalloutTime);

	/** Enemies go to the whole team, everything else to the squad. Never to the other side. */
	static bool IsSeenBy(EFPSCalloutType Type, bool bSameTeam, bool bSameSquad);

	/**
	 * True if the point is in range and within the aim cone. Aim must be normalised.
	 * OutDegrees is how far off the aim it is, for choosing the closest of several.
	 */
	static bool IsInAimCone(const FVector& Eye, const FVector& Aim, const FVector& Point, double& OutDegrees);
};

/**
 * The wheel that comes up while the callout key is held. The options sit in a ring, the first
 * at the top and the rest clockwise; the mouse moves a cursor out from the centre, and letting
 * go makes the callout the cursor is over. Leaving the cursor in the middle cancels. Pure.
 */
struct FPSCORE_API FFPSCalloutWheel
{
	/** How long the key is held before the wheel opens. A shorter press is a tap. */
	static constexpr double HoldTime = 0.2;

	/** How far the cursor can travel from the centre, in pixels. */
	static constexpr double CursorRadius = 120.0;

	/** Inside this the cursor selects nothing. */
	static constexpr double DeadZone = 35.0;

	static TConstArrayView<EFPSCalloutType> GetOptions();

	/** The cursor after a mouse movement, kept inside the wheel. Y is down the screen. */
	static FVector2D MoveCursor(const FVector2D& Cursor, const FVector2D& Delta);

	/** Index of the option the cursor is over, or INDEX_NONE in the middle. */
	static int32 GetSelection(const FVector2D& Cursor);

	/** Unit direction from the centre of the wheel to an option, Y down the screen. */
	static FVector2D GetDirection(int32 Index);
};

/**
 * The callouts one client currently shows. Each enemy has one mark, and each player has one
 * other callout at a time (and one enemy marker that is not on a target).
 */
struct FPSCORE_API FFPSCalloutBoard
{
	TArray<FFPSCallout> Entries;

	/** Adds the callout, replacing the one it supersedes. */
	void Add(const FFPSCallout& Callout, double Now);

	/** Drops callouts that have run out or whose target is gone. */
	void Prune(double Now);
};
