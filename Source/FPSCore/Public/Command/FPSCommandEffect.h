#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/NetSerialization.h"
#include "FPSCommandEffect.generated.h"

class AController;
class AFPSCharacter;
class AFPSInfrastructure;
class AFPSShell;
class UFPSCommandAbilityDef;
class UStaticMeshComponent;

/**
 * Carries out a command ability in the world. Spawned by the team state on the server at
 * the target location; subclasses do the work in BeginPlay and destroy themselves when done.
 * Apart from the fire missions, visuals are debug-draw placeholders.
 */
UCLASS(Abstract)
class FPSCORE_API AFPSCommandEffect : public AActor
{
	GENERATED_BODY()

public:
	AFPSCommandEffect();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. Called before BeginPlay. The ability is the one being used, if any. */
	void InitEffect(AController* InLeader, uint8 InTeamId, const UFPSCommandAbilityDef* InAbility = nullptr);

	uint8 GetTeamId() const { return TeamId; }
	AController* GetLeader() const { return Leader.Get(); }

protected:
	/**
	 * Server only. The structure this use of the ability runs on: the team's nearest
	 * operational one of the type the ability requires. Null if the ability needs none.
	 */
	AFPSInfrastructure* FindSourceStructure() const;

	/** Draws a placeholder sphere on clients for the given time. */
	void DrawPlaceholderSphere(float Radius, const FColor& Color, float Seconds) const;

private:
	TWeakObjectPtr<AController> Leader;
	TWeakObjectPtr<const UFPSCommandAbilityDef> Ability;

	UPROPERTY(Replicated)
	uint8 TeamId = 0;
};

/**
 * Indirect fire: shells are launched one after another and land at random around the target.
 *
 * They are real projectiles (AFPSShell). The structure that powers the ability fires them, in
 * a high arc, so they take longer to arrive the further the target is from it, can be seen
 * coming, and burst on anything in the way: a roof is cover. If that structure is knocked out
 * during the mission, the shells still to come are never fired. With no structure (an ability
 * that needs none) the shells fall from straight above the target.
 */
UCLASS()
class FPSCORE_API AFPSFireMission : public AFPSCommandEffect
{
	GENERATED_BODY()

public:
	AFPSFireMission();

	TSubclassOf<AFPSShell> GetShellClass() const { return ShellClass; }

protected:
	virtual void BeginPlay() override;

	/** Where shell number ShellIndex is aimed, relative to the target. */
	virtual FVector2D GetShellOffset(int32 ShellIndex) const;

	/** Where the shell aimed at Target starts, and how long it flies to get there. */
	virtual void GetShellLaunch(const FVector& Target, FVector& OutOrigin, float& OutFlightSeconds) const;

	void FireShell();

	UPROPERTY(EditDefaultsOnly, Category = "Fire Mission")
	TSubclassOf<AFPSShell> ShellClass;

	/** Time between the call and the first shell being fired. Its flight comes on top. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire Mission", meta = (ClampMin = 0, Units = "s"))
	float Delay = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Fire Mission", meta = (ClampMin = 1))
	int32 NumShells = 8;

	UPROPERTY(EditDefaultsOnly, Category = "Fire Mission", meta = (ClampMin = 0.05, Units = "s"))
	float ShellInterval = 0.6f;

	/** Shells are aimed within this distance of the target. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire Mission", meta = (ClampMin = 0, Units = "cm"))
	float ScatterRadius = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "Fire Mission", meta = (ClampMin = 0))
	float ShellDamage = 150.f;

	/** Damage falls off linearly to zero at this distance from the impact. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire Mission", meta = (ClampMin = 1, Units = "cm"))
	float ShellRadius = 400.f;

	/** The angle above the horizontal the structure fires at. Steeper is slower to arrive but clears more on the way. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire Mission", meta = (ClampMin = 10, ClampMax = 85, Units = "deg"))
	float LaunchElevation = 55.f;

	/** No shell arrives sooner than this after being fired, however near the target. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire Mission", meta = (ClampMin = 0.5, Units = "s"))
	float MinFlightSeconds = 2.5f;

	/** With no structure to fire them, shells are released this far above the target. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire Mission", meta = (ClampMin = 100, Units = "cm"))
	float FallbackDropHeight = 6000.f;

	/** The mission ends early if the structure firing it is knocked out. */
	UPROPERTY(EditDefaultsOnly, Category = "Fire Mission")
	bool bNeedsStructureThroughout = true;

private:
	void EndMission();

	TWeakObjectPtr<AFPSInfrastructure> Source;
	bool bHasSource = false;
	int32 ShellsFired = 0;
	FTimerHandle ShellTimer;
};

/** A heavier, wider, longer fire mission. */
UCLASS()
class FPSCORE_API AFPSArtilleryBarrage : public AFPSFireMission
{
	GENERATED_BODY()

public:
	AFPSArtilleryBarrage();
};

/**
 * A bombing run: an aircraft crosses the target along the leader's facing, and its bombs land
 * in a straight line through it. The bombs are released at the aircraft's height and speed and
 * fall from there. The aircraft itself is not shown yet.
 */
UCLASS()
class FPSCORE_API AFPSAirStrike : public AFPSFireMission
{
	GENERATED_BODY()

public:
	AFPSAirStrike();

protected:
	virtual FVector2D GetShellOffset(int32 ShellIndex) const override;
	virtual void GetShellLaunch(const FVector& Target, FVector& OutOrigin, float& OutFlightSeconds) const override;

	UPROPERTY(EditDefaultsOnly, Category = "Air Strike", meta = (ClampMin = 0, Units = "cm"))
	float RunLength = 3000.f;

	/** How high above the target the aircraft flies. */
	UPROPERTY(EditDefaultsOnly, Category = "Air Strike", meta = (ClampMin = 1000, Units = "cm"))
	float RunAltitude = 8000.f;

	UPROPERTY(EditDefaultsOnly, Category = "Air Strike", meta = (ClampMin = 0, Units = "cm/s"))
	float RunSpeed = 7000.f;
};

/** A dropped crate that restores the armour and reserve ammunition of friendly infantry near it. */
UCLASS()
class FPSCORE_API AFPSSupplyCrate : public AFPSCommandEffect
{
	GENERATED_BODY()

public:
	AFPSSupplyCrate();

protected:
	virtual void BeginPlay() override;
	void Pulse();

	UPROPERTY(VisibleAnywhere, Category = "Supply")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(EditDefaultsOnly, Category = "Supply", meta = (ClampMin = 1, Units = "s"))
	float Lifetime = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Supply", meta = (ClampMin = 0, Units = "cm"))
	float Radius = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "Supply", meta = (ClampMin = 0))
	float ArmorPerSecond = 20.f;

	UPROPERTY(EditDefaultsOnly, Category = "Supply", meta = (ClampMin = 0))
	int32 RoundsPerSecond = 20;

private:
	FTimerHandle PulseTimer;
};

/** Reveals enemy infantry inside its radius to the owning team's HUD. */
UCLASS()
class FPSCORE_API AFPSReconSweep : public AFPSCommandEffect
{
	GENERATED_BODY()

public:
	/** True if a recon sweep of ViewerTeamId currently reveals the target. Jamming by the target's team hides it. */
	static bool IsRevealed(const UWorld* World, uint8 ViewerTeamId, const AFPSCharacter* Target);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Recon", meta = (ClampMin = 1, Units = "s"))
	float Lifetime = 20.f;

	UPROPERTY(EditDefaultsOnly, Category = "Recon", meta = (ClampMin = 0, Units = "cm"))
	float Radius = 4000.f;
};

/**
 * Enemy leaders standing inside the field cannot use command abilities, and the owning
 * team's infantry inside it are hidden from enemy recon.
 */
UCLASS()
class FPSCORE_API AFPSJammingField : public AFPSCommandEffect
{
	GENERATED_BODY()

public:
	/** True if the location is inside a jamming field owned by a team other than VictimTeamId. */
	static bool IsJammed(const UWorld* World, uint8 VictimTeamId, const FVector& Location);

	/** True if the location is inside a jamming field owned by OwnerTeamId. */
	static bool IsCoveredBy(const UWorld* World, uint8 OwnerTeamId, const FVector& Location);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Jamming", meta = (ClampMin = 1, Units = "s"))
	float Lifetime = 30.f;

	UPROPERTY(EditDefaultsOnly, Category = "Jamming", meta = (ClampMin = 0, Units = "cm"))
	float Radius = 5000.f;
};

/** Respawns every dead player on the team at once. */
UCLASS()
class FPSCORE_API AFPSReinforcementWave : public AFPSCommandEffect
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
};

/** While it lasts, members of the leader's squad respawn here instead of at base. */
UCLASS()
class FPSCORE_API AFPSRallyPoint : public AFPSCommandEffect
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	int32 GetSquadIndex() const { return SquadIndex; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category = "Rally", meta = (ClampMin = 1, Units = "s"))
	float Lifetime = 60.f;

private:
	/** Replicated so the deploy screen can offer it to the right squad. */
	UPROPERTY(Replicated)
	int32 SquadIndex = INDEX_NONE;
};
