#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Player/FPSCharacterLook.h"
#include "FPSCharacter.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UFPSHealthComponent;
class UFPSWeaponComponent;
class UFPSEquipmentComponent;
class UFPSGrenadeComponent;
class UFPSCharacterMovementComponent;
struct FFPSFitting;

/** The infantry pawn. Its stats and weapon come from the fitting its player brought. */
UCLASS()
class FPSCORE_API AFPSCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFPSCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	/** Sprint, slide and stamina live on the movement component. */
	UFUNCTION(BlueprintPure, Category = "Character")
	UFPSCharacterMovementComponent* GetFPSMovement() const;
	virtual void PostInitializeComponents() override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;

	/**
	 * Where the character is looking: the player's aim plus however far recoil has thrown the gun
	 * off it. The camera, the gun fixed to it and the server's shots all follow this, so the
	 * centre of the screen is always where the next bullet goes.
	 */
	virtual FRotator GetViewRotation() const override;

	/**
	 * Server only. Sets shield, armour and weapon from the fitting, and the body everyone sees from its frame.
	 * The body is that of the faction of the character's team; one with no team (a dummy) can be given a faction.
	 */
	void ApplyFitting(const FFPSFitting& Fitting, const UFPSFactionDef* FactionIfNoTeam = nullptr);

	/** The body and armour this soldier is shown in. */
	const FFPSCharacterLook& GetLook() const { return Look; }

	UFUNCTION(BlueprintPure, Category = "Character")
	UFPSHealthComponent* GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Character")
	UFPSWeaponComponent* GetWeaponComponent() const { return Weapon; }

	UFUNCTION(BlueprintPure, Category = "Character")
	UFPSEquipmentComponent* GetEquipment() const { return Equipment; }

	UFUNCTION(BlueprintPure, Category = "Character")
	UFPSGrenadeComponent* GetGrenades() const { return Grenades; }

	UFUNCTION(BlueprintPure, Category = "Character")
	bool IsDead() const { return bDead; }

	/** Sights up with a weapon in hand. Only meaningful on the server and the owning client. */
	UFUNCTION(BlueprintPure, Category = "Character")
	bool IsAiming() const;

	/** How far the local player's sights have come up: 0 at the hip, 1 fully aimed. Cosmetic. */
	UFUNCTION(BlueprintPure, Category = "Character")
	float GetAimAlpha() const { return AimAlpha; }

	/** This character's gun has just fired, on this machine. Shows the muzzle flash and shoves the local player's gun back; cosmetic. */
	void NotifyShotFired();

	/**
	 * Where the held gun's muzzle is as this machine sees it: the first-person gun for the
	 * local player, the one on the body for everyone else. False, leaving Out alone, when the
	 * gun has no model.
	 */
	bool GetMuzzleLocation(FVector& Out) const;

	/** Server only. Kills the character with no killer, at the usual cost of a death. */
	void KillSelf();

	/** The owning player's team, or AFPSPlayerState::NoTeam. */
	UFUNCTION(BlueprintPure, Category = "Character")
	uint8 GetTeamId() const;

	UFUNCTION(Server, Reliable)
	void ServerSetTriggerHeld(bool bHeld);

	UFUNCTION(Server, Reliable)
	void ServerReload();

	/**
	 * The equipment key. Pressing it places the selected deployable where the player is
	 * looking; holding it with a repair tool selected repairs the friendly structure in view.
	 */
	UFUNCTION(Server, Reliable)
	void ServerSetEquipmentHeld(bool bHeld);

	UFUNCTION(Server, Reliable)
	void ServerNextEquipment();

	/**
	 * The grenade key. Pressing it primes a grenade, whose fuse runs while it is held; letting
	 * go throws it. The gun cannot be fired with a grenade in the hand.
	 */
	UFUNCTION(Server, Reliable)
	void ServerSetGrenadeHeld(bool bHeld);

protected:
	void Die(AController* Killer);

	/** Server only. Repairs the friendly structure in view while the equipment key is held. */
	void TickRepair(float DeltaSeconds);

	/** Eases the camera to the height the current stance calls for. */
	void TickCameraHeight(float DeltaSeconds);

	/** Brings the local player's gun up to the eye and zooms the view as they aim. Purely cosmetic. */
	void TickAim(float DeltaSeconds);

	/** The footfall movement of the local player's view. Purely cosmetic; aim is unaffected. */
	void TickHeadBob(float DeltaSeconds);

	/** Sizes the placeholder body to the capsule, which crouching changes. */
	void FitPlaceholderBody();

	/** Shows the equipped weapon's model, or nothing if it has none. Cosmetic; never runs on a dedicated server. */
	void RefreshWeaponMesh();

	/** Dresses the body in Look, and shows the placeholder instead if there is no body to dress. Cosmetic; never runs on a dedicated server. */
	void RefreshLook();

	UFUNCTION()
	void OnRep_Look();

	/** Set by the server when the fitting is applied. */
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	FFPSCharacterLook Look;

	/**
	 * The body is drawn at this scale, which brings the top of its helmet level with the top of
	 * the capsule: what can be seen of a soldier is what can be hit.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (ClampMin = 0.1))
	float BodyScale = 0.95f;

	/** The frame's plates, worn over the body (ACharacter's mesh) and following its pose. */
	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<USkeletalMeshComponent> ArmourMesh;

	/** Camera height above the capsule centre during a slide, lower than a crouch. */
	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (Units = "cm"))
	float SlideEyeHeight = 20.f;

	/** How quickly the camera follows a change of stance. */
	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (ClampMin = 0))
	float StanceCameraSpeed = 12.f;

	/** How far the view dips on each footfall, at a jog and at a full sprint. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Head Bob", meta = (ClampMin = 0, Units = "cm"))
	float BobDipJog = 1.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Character|Head Bob", meta = (ClampMin = 0, Units = "cm"))
	float BobDipSprint = 2.6f;

	/** How far the view sways towards the planted foot. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Head Bob", meta = (ClampMin = 0, Units = "cm"))
	float BobSwayJog = 0.8f;

	UPROPERTY(EditDefaultsOnly, Category = "Character|Head Bob", meta = (ClampMin = 0, Units = "cm"))
	float BobSwaySprint = 1.8f;

	/** How far the view rolls with the sway. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Head Bob", meta = (ClampMin = 0, Units = "deg"))
	float BobRollJog = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Character|Head Bob", meta = (ClampMin = 0, Units = "deg"))
	float BobRollSprint = 0.9f;

	/** How far the view nods down on each footfall. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Head Bob", meta = (ClampMin = 0, Units = "deg"))
	float BobNodJog = 0.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Character|Head Bob", meta = (ClampMin = 0, Units = "deg"))
	float BobNodSprint = 0.6f;

	/** Ground covered per step; sets the bob's rhythm from the speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Head Bob", meta = (ClampMin = 1, Units = "cm"))
	float StepLengthJog = 140.f;

	UPROPERTY(EditDefaultsOnly, Category = "Character|Head Bob", meta = (ClampMin = 1, Units = "cm"))
	float StepLengthSprint = 195.f;

	/** How much of the head bob is left when fully aimed, so the sights stay usable on the move. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Head Bob", meta = (ClampMin = 0, ClampMax = 1))
	float AimBobScale = 0.25f;

	/** How far a shot drives the first-person gun back towards the eye, at the peak of its kick. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Gun Kick", meta = (ClampMin = 0, Units = "cm"))
	float GunKickBack = 2.2f;

	/** How far the same shot flips the muzzle up. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Gun Kick", meta = (ClampMin = 0, Units = "deg"))
	float GunKickPitch = 1.1f;

	/** How much of the gun's kick is left when fully aimed, so the sights stay on the target. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Gun Kick", meta = (ClampMin = 0, ClampMax = 1))
	float AimGunKickScale = 0.45f;

	/** How stiffly the gun comes back to rest; higher is a shorter, sharper kick. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Gun Kick", meta = (ClampMin = 1))
	float GunKickStiffness = 26.f;

	/** The gun's kick: 1 at the peak of a single shot, more when shots pile up. Springs back to 0. */
	float GunKick = 0.f;
	float GunKickVelocity = 0.f;

	/** 0 at the hip, 1 fully aimed. */
	float AimAlpha = 0.f;

	/** The camera's field of view at the hip, which aiming zooms in from. */
	float HipFieldOfView = 90.f;

	/** Where in the stride the view is; pi per step. */
	float BobPhase = 0.f;

	/** 0 when still or off the ground, 1 when striding. */
	float BobStrength = 0.f;

	/** 0 at a jog, 1 at a full sprint. */
	float BobSprintBlend = 0.f;

	UFUNCTION()
	void OnRep_Dead();

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UCameraComponent> Camera;

	/** Stands in for the body when the faction has none, or its content is missing. */
	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	/** The flash at the muzzle of each gun mesh, shown for an instant on every shot. */
	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UStaticMeshComponent> ViewMuzzleFlash;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UStaticMeshComponent> WorldMuzzleFlash;

	/** How long a muzzle flash shows. Always at least one frame. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Muzzle Flash", meta = (ClampMin = 0, Units = "s"))
	float MuzzleFlashSeconds = 0.045f;

	/** Length and width of the flash. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Muzzle Flash", meta = (Units = "cm"))
	FVector2D MuzzleFlashSize = FVector2D(26., 10.);

	/** The local player's flash is this much smaller when fully aimed, so it does not blot out the sights. */
	UPROPERTY(EditDefaultsOnly, Category = "Character|Muzzle Flash", meta = (ClampMin = 0, ClampMax = 1))
	float AimMuzzleFlashScale = 0.45f;

	/** When the flash showing now goes out; zero when none is showing. */
	double MuzzleFlashUntil = 0.;

	void SetUpMuzzleFlash(UStaticMeshComponent* Flash, USkeletalMeshComponent* Gun);

	/** The gun as its holder sees it, fixed to the camera. */
	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<USkeletalMeshComponent> ViewWeaponMesh;

	/** The holder's arms (their faction's), fixed to the first-person gun and posed to hold it. */
	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<USkeletalMeshComponent> ViewArmsMesh;

	/** The gun as everyone else sees it, in the body's right hand. */
	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<USkeletalMeshComponent> WorldWeaponMesh;

	/** Where the world gun's grip sits relative to the capsule centre when there is no hand to put it in. */
	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (Units = "cm"))
	FVector WorldWeaponOffset = FVector(22., 16., 28.);

	/**
	 * First-person models are drawn shrunk towards the camera by this factor so they cannot
	 * poke through walls. It does not change where they appear on screen.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (ClampMin = 0.05, ClampMax = 1))
	float FirstPersonScale = 0.5f;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UFPSHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UFPSWeaponComponent> Weapon;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UFPSEquipmentComponent> Equipment;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UFPSGrenadeComponent> Grenades;

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	/** How far away equipment can be placed or a structure repaired. */
	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (ClampMin = 0, Units = "cm"))
	float EquipmentRange = 400.f;

	bool bEquipmentHeld = false;

	/** How long the body stays after death. */
	UPROPERTY(EditDefaultsOnly, Category = "Character", meta = (ClampMin = 0.1, Units = "s"))
	float CorpseLifetime = 3.f;
};
