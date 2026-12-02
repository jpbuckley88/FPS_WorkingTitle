#include "Player/FPSCharacter.h"
#include "Player/FPSBodyAnimInstance.h"
#include "Player/FPSCharacterMovementComponent.h"
#include "Combat/FPSExplosion.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSWeaponComponent.h"
#include "Combat/FPSEquipmentComponent.h"
#include "Combat/FPSGrenadeComponent.h"
#include "Fitting/FPSEquipmentDef.h"
#include "Deployable/FPSDeployable.h"
#include "Fitting/FPSFittingTypes.h"
#include "Fitting/FPSWeaponDef.h"
#include "Game/FPSFactionDef.h"
#include "Game/FPSGameMode.h"
#include "Game/FPSGameState.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSTeamState.h"
#include "Infrastructure/FPSInfrastructure.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Animation/AnimationAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	TAutoConsoleVariable<float> CVarAimGunShrink(
		TEXT("fps.AimGunShrink"),
		1.f,
		TEXT("How much of the aiming zoom the first-person gun is spared: 1 keeps it the size it is at the hip, 0 lets it be magnified with the view."));
}

AFPSCharacter::AFPSCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFPSCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	BaseEyeHeight = 64.f;
	CrouchedEyeHeight = 40.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0., 0., BaseEyeHeight));
	Camera->bUsePawnControlRotation = true;
	Camera->SetEnableFirstPersonScale(true);
	Camera->SetFirstPersonScale(FirstPersonScale);
	HipFieldOfView = Camera->FieldOfView;
	// No motion blur in first person: it smears the gun whenever the view moves against it, and
	// turns a fast turn to mush.
	Camera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	Camera->PostProcessSettings.MotionBlurAmount = 0.f;

	// The body everyone but its owner sees: feet on the floor, facing the way the capsule does
	// (the mannequin skeleton faces +Y). Its mesh comes from the faction once that is known.
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetRelativeLocation(FVector(0., 0., -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
	Body->SetRelativeRotation(FRotator(0., -90., 0.));
	Body->SetRelativeScale3D(FVector(BodyScale));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetOwnerNoSee(true);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	ArmourMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ArmourMesh"));
	ArmourMesh->SetupAttachment(Body);
	ArmourMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ArmourMesh->SetOwnerNoSee(true);

	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(GetCapsuleComponent());
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetOwnerNoSee(true);
	FitPlaceholderBody();
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(Cylinder.Object);
	}

	ViewWeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ViewWeaponMesh"));
	ViewWeaponMesh->SetupAttachment(Camera);
	ViewWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ViewWeaponMesh->SetOnlyOwnerSee(true);
	ViewWeaponMesh->SetCastShadow(false);
	ViewWeaponMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);

	ViewArmsMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ViewArmsMesh"));
	ViewArmsMesh->SetupAttachment(ViewWeaponMesh);
	ViewArmsMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ViewArmsMesh->SetOnlyOwnerSee(true);
	ViewArmsMesh->SetCastShadow(false);
	ViewArmsMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);

	WorldWeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WorldWeaponMesh"));
	WorldWeaponMesh->SetupAttachment(GetCapsuleComponent());
	WorldWeaponMesh->SetRelativeLocation(WorldWeaponOffset);
	WorldWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WorldWeaponMesh->SetOwnerNoSee(true);

	ViewMuzzleFlash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ViewMuzzleFlash"));
	ViewMuzzleFlash->SetupAttachment(ViewWeaponMesh);
	ViewMuzzleFlash->SetOnlyOwnerSee(true);
	ViewMuzzleFlash->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);

	WorldMuzzleFlash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WorldMuzzleFlash"));
	WorldMuzzleFlash->SetupAttachment(WorldWeaponMesh);
	WorldMuzzleFlash->SetOwnerNoSee(true);

	for (UStaticMeshComponent* Flash : { ViewMuzzleFlash.Get(), WorldMuzzleFlash.Get() })
	{
		Flash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Flash->SetCastShadow(false);
		Flash->SetCanEverAffectNavigation(false);
		Flash->SetVisibility(false);
		// It points where the gun points whichever way the muzzle bone happens to face.
		Flash->SetUsingAbsoluteRotation(true);
	}

	// Weapon traces use the visibility channel; the capsule is the hit volume for now.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	Health = CreateDefaultSubobject<UFPSHealthComponent>(TEXT("Health"));
	Weapon = CreateDefaultSubobject<UFPSWeaponComponent>(TEXT("Weapon"));
	Equipment = CreateDefaultSubobject<UFPSEquipmentComponent>(TEXT("Equipment"));
	Grenades = CreateDefaultSubobject<UFPSGrenadeComponent>(TEXT("Grenades"));
}

void AFPSCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSCharacter, bDead);
	DOREPLIFETIME(AFPSCharacter, Look);
}

void AFPSCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	Weapon->OnWeaponChanged.AddUObject(this, &AFPSCharacter::RefreshWeaponMesh);
	RefreshLook();
}

void AFPSCharacter::OnRep_Look()
{
	RefreshLook();
}

void AFPSCharacter::RefreshLook()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	USkeletalMeshComponent* Body = GetMesh();
	Look.Dress(Body, ArmourMesh);
	const bool bHasBody = Body->GetSkeletalMeshAsset() != nullptr;
	if (bHasBody && !Cast<UFPSBodyAnimInstance>(Body->GetAnimInstance()))
	{
		Body->SetAnimInstanceClass(UFPSBodyAnimInstance::StaticClass());
	}
	PlaceholderBody->SetVisibility(!bHasBody);

	// The gun's place and the arms both depend on the body.
	RefreshWeaponMesh();
}

void AFPSCharacter::RefreshWeaponMesh()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const UFPSWeaponDef* Def = Weapon->GetWeapon();
	USkeletalMesh* GunMesh = Def ? Def->Mesh.LoadSynchronous() : nullptr;
	ViewWeaponMesh->SetSkeletalMesh(GunMesh);
	WorldWeaponMesh->SetSkeletalMesh(GunMesh);
	if (Def)
	{
		ViewWeaponMesh->SetRelativeLocation(Def->ViewOffset);
	}

	// In the body's right hand if it has one, else floating beside the placeholder.
	if (!GunMesh || !FFPSCharacterLook::AttachWeapon(WorldWeaponMesh, GetMesh(), Def))
	{
		WorldWeaponMesh->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		WorldWeaponMesh->SetRelativeTransform(FTransform(WorldWeaponOffset));
	}

	SetUpMuzzleFlash(ViewMuzzleFlash, ViewWeaponMesh);
	SetUpMuzzleFlash(WorldMuzzleFlash, WorldWeaponMesh);

	// The arms only make sense with the gun and a pose, made for their skeleton, that puts their hands on it.
	USkeletalMesh* ArmsMesh = GunMesh && Look.Faction ? Look.Faction->ArmsMesh.LoadSynchronous() : nullptr;
	UAnimationAsset* HoldPose = ArmsMesh ? Def->ArmsHoldPose.LoadSynchronous() : nullptr;
	if (HoldPose && HoldPose->GetSkeleton() != ArmsMesh->GetSkeleton())
	{
		HoldPose = nullptr;
	}
	ViewArmsMesh->SetSkeletalMesh(HoldPose ? ArmsMesh : nullptr);
	if (HoldPose)
	{
		ViewArmsMesh->PlayAnimation(HoldPose, /*bLooping*/ true);
	}
}

bool AFPSCharacter::IsAiming() const
{
	const UFPSCharacterMovementComponent* Movement = GetFPSMovement();
	return !bDead && Movement && Movement->IsAiming() && Weapon->GetWeapon() != nullptr;
}

FRotator AFPSCharacter::GetViewRotation() const
{
	FRotator View = Super::GetViewRotation();
	const FVector2D Recoil = Weapon ? Weapon->GetRecoilOffset() : FVector2D::ZeroVector;
	if (!Recoil.IsZero())
	{
		// Recoil cannot push the view over the top any more than the mouse can.
		View.Pitch = FMath::Clamp(FRotator::NormalizeAxis(View.Pitch) + Recoil.Y, -89.9, 89.9);
		View.Yaw += Recoil.X;
	}
	return View;
}

void AFPSCharacter::TickAim(float DeltaSeconds)
{
	const UFPSWeaponDef* Def = Weapon->GetWeapon();
	const float Seconds = Def ? Def->AimSeconds : 0.2f;
	AimAlpha = FMath::FInterpConstantTo(AimAlpha, IsAiming() ? 1.f : 0.f, DeltaSeconds, 1.f / Seconds);

	// Ease both ends so the gun settles into the eye instead of stopping dead.
	const float Eased = FMath::SmoothStep(0.f, 1.f, AimAlpha);
	const float FieldOfView = FMath::Lerp(HipFieldOfView, Def ? Def->AimFieldOfView : HipFieldOfView, Eased);
	Camera->SetFieldOfView(FieldOfView);

	// Zooming the view in would magnify the gun with everything else, until its receiver and
	// front sight fill the middle of the screen. Squeezing it towards the line of sight by the
	// same amount keeps it the size it is at the hip, as if it were drawn at the hip's field of view.
	const float Magnified = FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5f)) / FMath::Tan(FMath::DegreesToRadians(HipFieldOfView * 0.5f));
	const float GunZoom = FMath::Lerp(1.f, Magnified, FMath::Clamp(CVarAimGunShrink.GetValueOnGameThread(), 0.f, 1.f));
	ViewWeaponMesh->SetRelativeScale3D(FVector(1., GunZoom, GunZoom));

	// The gun's own kick: a damped spring back to rest, stepped finely so a slow frame cannot blow it up.
	float Remaining = FMath::Min(DeltaSeconds, 0.1f);
	while (Remaining > 0.f)
	{
		const float Step = FMath::Min(Remaining, 1.f / 240.f);
		Remaining -= Step;
		GunKickVelocity += (-GunKickStiffness * GunKickStiffness * GunKick - 2.f * GunKickStiffness * GunKickVelocity) * Step;
		GunKick += GunKickVelocity * Step;
	}

	if (Def)
	{
		const float Kick = GunKick * FMath::Lerp(1.f, AimGunKickScale, Eased);
		FVector Offset = FMath::Lerp(Def->ViewOffset, Def->AimViewOffset, Eased);
		Offset.Y *= GunZoom;
		Offset.Z *= GunZoom;
		ViewWeaponMesh->SetRelativeLocation(Offset + FVector(-GunKickBack * Kick, 0., 0.));
		ViewWeaponMesh->SetRelativeRotation(FRotator(GunKickPitch * Kick, 0., 0.));
	}
}

void AFPSCharacter::SetUpMuzzleFlash(UStaticMeshComponent* Flash, USkeletalMeshComponent* Gun)
{
	Flash->SetVisibility(false);
	const bool bHasMuzzle = Gun->GetSkeletalMeshAsset() && Gun->DoesSocketExist(UFPSWeaponDef::MuzzleSocketName);
	if (!bHasMuzzle)
	{
		Flash->SetStaticMesh(nullptr);
		return;
	}

	// The same glowing ball the tracers and explosions are made of; no flash without that content.
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, FFPSEffectAssets::GlowMaterialPath);
	Flash->SetStaticMesh(Glow ? LoadObject<UStaticMesh>(nullptr, FFPSEffectAssets::SpherePath) : nullptr);
	Flash->AttachToComponent(Gun, FAttachmentTransformRules::SnapToTargetNotIncludingScale, UFPSWeaponDef::MuzzleSocketName);
	if (Glow && !Cast<UMaterialInstanceDynamic>(Flash->GetMaterial(0)))
	{
		Flash->SetMaterial(0, Glow);
		if (UMaterialInstanceDynamic* Material = Flash->CreateDynamicMaterialInstance(0))
		{
			Material->SetVectorParameterValue(FFPSEffectAssets::ColorParameter, FLinearColor(40.f, 24.f, 7.f));
			Material->SetScalarParameterValue(FFPSEffectAssets::EdgePowerParameter, 1.5f);
		}
	}
}

void AFPSCharacter::NotifyShotFired()
{
	const bool bLocal = IsLocallyControlled();
	UStaticMeshComponent* Flash = bLocal ? ViewMuzzleFlash : WorldMuzzleFlash;
	const USkeletalMeshComponent* Gun = bLocal ? ViewWeaponMesh : WorldWeaponMesh;
	if (Flash->GetStaticMesh() && GetNetMode() != NM_DedicatedServer)
	{
		// No two flashes alike: a different size and a different twist each shot.
		const float Size = FMath::FRandRange(0.75f, 1.25f) * (bLocal ? FMath::Lerp(1.f, AimMuzzleFlashScale, AimAlpha) : 1.f);
		const FRotator Barrel = Gun->GetComponentRotation();
		Flash->SetWorldRotation(FRotator(Barrel.Pitch, Barrel.Yaw, FMath::FRandRange(0.f, 360.f)));
		// The engine sphere is 100 units across.
		Flash->SetRelativeScale3D(FVector(MuzzleFlashSize.X, MuzzleFlashSize.Y, MuzzleFlashSize.Y * FMath::FRandRange(0.7f, 1.f)) * Size * 0.01);
		Flash->SetVisibility(true);
		MuzzleFlashUntil = GetWorld()->GetTimeSeconds() + MuzzleFlashSeconds;
	}

	if (bLocal)
	{
		// The speed that carries a critically damped spring to a peak of 1. Shots in a burst add
		// up, but not without limit: the gun is held, it does not walk back into the camera.
		GunKickVelocity = FMath::Min(GunKickVelocity + GunKickStiffness * UE_EULERS_NUMBER, GunKickStiffness * UE_EULERS_NUMBER * 1.6f);
	}
}

bool AFPSCharacter::GetMuzzleLocation(FVector& Out) const
{
	const USkeletalMeshComponent* Gun = IsLocallyControlled() ? ViewWeaponMesh : WorldWeaponMesh;
	if (!Gun->GetSkeletalMeshAsset() || !Gun->DoesSocketExist(UFPSWeaponDef::MuzzleSocketName))
	{
		return false;
	}
	Out = Gun->GetSocketLocation(UFPSWeaponDef::MuzzleSocketName);
	return true;
}

void AFPSCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	const AFPSPlayerState* Player = GetPlayerState<AFPSPlayerState>();
	ApplyFitting(Player ? Player->GetActiveFitting() : UFPSFittingLibrary::GetStarterFitting());
}

void AFPSCharacter::ApplyFitting(const FFPSFitting& Fitting, const UFPSFactionDef* FactionIfNoTeam)
{
	if (HasAuthority())
	{
		// Before the weapon, whose model is placed on the body.
		const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();
		const AFPSTeamState* Team = GameState ? GameState->GetTeam(GetTeamId()) : nullptr;
		Look.Faction = Team ? Team->GetFaction() : FactionIfNoTeam;
		Look.Frame = Fitting.Frame;
		RefreshLook();

		const FFPSFittingStats Stats = UFPSFittingLibrary::GetFittingStats(Fitting);
		Health->InitVitals(Stats.MaxShield, Stats.MaxArmor);
		Weapon->SetWeapon(UFPSFittingLibrary::GetPrimaryWeapon(Fitting));
		Equipment->SetEquipment(Fitting);
		Grenades->SetGrenades(Fitting);
	}
}

float AFPSCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bDead)
	{
		return 0.f;
	}

	// No friendly fire. Self-damage is allowed.
	if (EventInstigator && EventInstigator != GetController())
	{
		const AFPSPlayerState* Mine = GetPlayerState<AFPSPlayerState>();
		const AFPSPlayerState* Theirs = EventInstigator->GetPlayerState<AFPSPlayerState>();
		if (Mine && Theirs && Mine->GetTeamId() != AFPSPlayerState::NoTeam && Mine->GetTeamId() == Theirs->GetTeamId())
		{
			return 0.f;
		}
	}

	const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	const float Taken = Health->ApplyDamage(Damage);
	if (Health->IsDead())
	{
		Die(EventInstigator);
	}
	return Taken;
}

void AFPSCharacter::KillSelf()
{
	if (HasAuthority())
	{
		Die(nullptr);
	}
}

void AFPSCharacter::FellOutOfWorld(const UDamageType& DamageType)
{
	// Below the map's KillZ (into the sea, say). A death like any other, so it costs a reserve
	// and returns the player to the deploy screen, rather than the pawn just vanishing.
	if (HasAuthority() && !bDead)
	{
		KillSelf();
	}
	else
	{
		Super::FellOutOfWorld(DamageType);
	}
}

void AFPSCharacter::Die(AController* Killer)
{
	if (bDead)
	{
		return;
	}
	bDead = true;
	bEquipmentHeld = false;
	// A primed grenade falls where its holder does, and goes off when its fuse says.
	Grenades->Drop();
	Weapon->SetWeapon(nullptr);

	AController* Victim = GetController();
	if (AFPSGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSGameMode>())
	{
		GameMode->NotifyKilled(Killer, Victim);
	}

	DetachFromControllerPendingDestroy();
	OnRep_Dead();
	SetLifeSpan(CorpseLifetime);
}

void AFPSCharacter::OnRep_Dead()
{
	if (bDead)
	{
		SetActorEnableCollision(false);
		GetCharacterMovement()->DisableMovement();
		// The body plays a death of its own (UFPSBodyAnimInstance); the placeholder just tips over.
		PlaceholderBody->SetRelativeRotation(FRotator(90., 0., 0.));
	}
}

void AFPSCharacter::ServerSetTriggerHeld_Implementation(bool bHeld)
{
	// Not with a grenade in the hand.
	if (!bDead && !(bHeld && Grenades->IsCooking()))
	{
		Weapon->SetTriggerHeld(bHeld);
	}
}

void AFPSCharacter::ServerSetGrenadeHeld_Implementation(bool bHeld)
{
	if (bDead)
	{
		return;
	}
	if (!bHeld)
	{
		Grenades->Throw();
	}
	else if (Grenades->StartCooking())
	{
		Weapon->SetTriggerHeld(false);
	}
}

void AFPSCharacter::ServerReload_Implementation()
{
	if (!bDead)
	{
		Weapon->StartReload();
	}
}

void AFPSCharacter::ServerNextEquipment_Implementation()
{
	if (!bDead)
	{
		Equipment->SelectNext();
	}
}

void AFPSCharacter::ServerSetEquipmentHeld_Implementation(bool bHeld)
{
	bEquipmentHeld = bHeld && !bDead;
	if (!bEquipmentHeld)
	{
		return;
	}

	// A deployable is placed on the press, on a surface flat enough to stand on.
	const FFPSEquipmentSlot* Slot = Equipment->GetSelected();
	if (Slot && Slot->Def && Slot->Def->DeployableClass)
	{
		const FVector Start = GetPawnViewLocation();
		const FVector End = Start + GetBaseAimRotation().Vector() * EquipmentRange;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSDeployTrace), false, this);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && Hit.ImpactNormal.Z > 0.7f)
		{
			Equipment->DeploySelected(Hit.ImpactPoint + FVector(0., 0., 25.), GetActorRotation().Yaw);
		}
	}
}

UFPSCharacterMovementComponent* AFPSCharacter::GetFPSMovement() const
{
	return Cast<UFPSCharacterMovementComponent>(GetCharacterMovement());
}

void AFPSCharacter::FitPlaceholderBody()
{
	// The engine cylinder is 100 units tall.
	PlaceholderBody->SetRelativeScale3D(FVector(0.6, 0.6, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * 2.f / 100.f));
}

void AFPSCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	FitPlaceholderBody();

	// On the ground the capsule centre has just dropped; hold the camera where it was and let
	// the tick ease it down. In the air the capsule shrinks about its centre instead.
	if (GetCharacterMovement()->IsMovingOnGround())
	{
		Camera->AddRelativeLocation(FVector(0., 0., HalfHeightAdjust));
	}
}

void AFPSCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	FitPlaceholderBody();

	if (GetCharacterMovement()->IsMovingOnGround())
	{
		Camera->AddRelativeLocation(FVector(0., 0., -HalfHeightAdjust));
	}
}

void AFPSCharacter::TickCameraHeight(float DeltaSeconds)
{
	const UFPSCharacterMovementComponent* Movement = GetFPSMovement();
	const float Target = Movement && Movement->IsSliding() ? SlideEyeHeight
		: bIsCrouched ? CrouchedEyeHeight
		: GetDefault<AFPSCharacter>(GetClass())->BaseEyeHeight;

	FVector Location = Camera->GetRelativeLocation();
	Location.Z = FMath::FInterpTo(Location.Z, Target, DeltaSeconds, StanceCameraSpeed);
	Camera->SetRelativeLocation(Location);
}

void AFPSCharacter::TickHeadBob(float DeltaSeconds)
{
	const UFPSCharacterMovementComponent* Movement = GetFPSMovement();
	const float Speed = static_cast<float>(GetVelocity().Size2D());
	const bool bStriding = Movement && Movement->IsMovingOnGround() && !Movement->IsSliding() && Speed > 50.f;

	// Fade in and out so stopping, jumping and sliding never snap the view.
	BobStrength = FMath::FInterpTo(BobStrength, bStriding ? 1.f : 0.f, DeltaSeconds, 8.f);

	const float JogSpeed = Movement ? Movement->MaxWalkSpeed : 0.f;
	const float FullSprint = Movement ? Movement->SprintSpeed : 0.f;
	const float SprintTarget = FullSprint > JogSpeed ? FMath::Clamp((Speed - JogSpeed) / (FullSprint - JogSpeed), 0.f, 1.f) : 0.f;
	BobSprintBlend = FMath::FInterpTo(BobSprintBlend, SprintTarget, DeltaSeconds, 6.f);

	// Slower than a jog (crouched, or just setting off) the steps are smaller.
	const float Scale = BobStrength * (JogSpeed > 0.f ? FMath::Clamp(Speed / JogSpeed, 0.4f, 1.f) : 1.f);

	if (bStriding)
	{
		const float StepLength = FMath::Lerp(StepLengthJog, StepLengthSprint, BobSprintBlend);
		BobPhase = FMath::Fmod(BobPhase + UE_PI * Speed / StepLength * DeltaSeconds, UE_TWO_PI);
	}

	// A foot lands at each multiple of pi, where the view is at its lowest; it rises through the
	// stride and comes down a little faster onto the next step, which gives it weight. The curve
	// is level where it wraps, so the view never jumps: a step in the view reads as a stutter,
	// and throws the gun (which does not bob) across the screen for a frame.
	const float Stride = FMath::Fmod(BobPhase, UE_PI) / UE_PI;
	const float Dip = 0.5f + 0.5f * FMath::Cos(UE_TWO_PI * FMath::Pow(Stride, 1.2f));
	const float Sway = FMath::Sin(BobPhase);

	const FVector Offset(
		0.,
		Sway * FMath::Lerp(BobSwayJog, BobSwaySprint, BobSprintBlend) * Scale,
		-Dip * FMath::Lerp(BobDipJog, BobDipSprint, BobSprintBlend) * Scale);
	const FRotator Tilt(
		-Dip * FMath::Lerp(BobNodJog, BobNodSprint, BobSprintBlend) * Scale,
		0.,
		Sway * FMath::Lerp(BobRollJog, BobRollSprint, BobSprintBlend) * Scale);

	// The gun is fixed to the camera, not to the bobbing view, so bob would swing the sights off the target.
	const float Steady = FMath::Lerp(1.f, AimBobScale, AimAlpha);
	Camera->ClearAdditiveOffset();
	Camera->AddAdditiveOffset(FTransform(Tilt * Steady, Offset * Steady), 0.f);
}

void AFPSCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bDead)
	{
		TickCameraHeight(DeltaSeconds);
		if (IsLocallyControlled())
		{
			TickAim(DeltaSeconds);
			TickHeadBob(DeltaSeconds);

			// The gun is put down while a grenade is in the hand.
			const bool bGrenadeInHand = Grenades->IsCooking();
			if (static_cast<bool>(ViewWeaponMesh->bHiddenInGame) != bGrenadeInHand)
			{
				ViewWeaponMesh->SetHiddenInGame(bGrenadeInHand, /*bPropagateToChildren*/ true);
			}
		}
	}
	if (MuzzleFlashUntil > 0. && GetWorld()->GetTimeSeconds() >= MuzzleFlashUntil)
	{
		MuzzleFlashUntil = 0.;
		ViewMuzzleFlash->SetVisibility(false);
		WorldMuzzleFlash->SetVisibility(false);
	}
	if (bEquipmentHeld && HasAuthority())
	{
		TickRepair(DeltaSeconds);
	}
}

void AFPSCharacter::TickRepair(float DeltaSeconds)
{

	// Holding the key with a repair tool selected repairs the friendly structure in view.
	const FFPSEquipmentSlot* Slot = Equipment->GetSelected();
	if (!Slot || !Slot->Def || !Slot->Def->IsRepairTool())
	{
		return;
	}

	const FVector Start = GetPawnViewLocation();
	const FVector End = Start + GetBaseAimRotation().Vector() * EquipmentRange;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSRepairTrace), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		AFPSInfrastructure* Structure = Cast<AFPSInfrastructure>(Hit.GetActor());
		if (Structure && Structure->GetTeamId() == GetTeamId())
		{
			Structure->Repair(Slot->Def->StructureRepairRate * DeltaSeconds);
		}
	}
}

uint8 AFPSCharacter::GetTeamId() const
{
	const AFPSPlayerState* Player = GetPlayerState<AFPSPlayerState>();
	return Player ? Player->GetTeamId() : AFPSPlayerState::NoTeam;
}
