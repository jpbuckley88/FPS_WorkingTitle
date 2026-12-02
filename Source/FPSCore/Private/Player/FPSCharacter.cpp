#include "Player/FPSCharacter.h"
#include "Player/FPSCharacterMovementComponent.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSWeaponComponent.h"
#include "Combat/FPSEquipmentComponent.h"
#include "Fitting/FPSEquipmentDef.h"
#include "Deployable/FPSDeployable.h"
#include "Fitting/FPSFittingTypes.h"
#include "Fitting/FPSWeaponDef.h"
#include "Game/FPSGameMode.h"
#include "Game/FPSPlayerState.h"
#include "Infrastructure/FPSInfrastructure.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Animation/AnimationAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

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

	// Weapon traces use the visibility channel; the capsule is the hit volume for now.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	Health = CreateDefaultSubobject<UFPSHealthComponent>(TEXT("Health"));
	Weapon = CreateDefaultSubobject<UFPSWeaponComponent>(TEXT("Weapon"));
	Equipment = CreateDefaultSubobject<UFPSEquipmentComponent>(TEXT("Equipment"));
}

void AFPSCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSCharacter, bDead);
}

void AFPSCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	Weapon->OnWeaponChanged.AddUObject(this, &AFPSCharacter::RefreshWeaponMesh);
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

	// The arms only make sense with the gun and the pose that puts their hands on it.
	USkeletalMesh* ArmsMesh = GunMesh ? Def->ArmsMesh.LoadSynchronous() : nullptr;
	UAnimationAsset* HoldPose = ArmsMesh ? Def->ArmsHoldPose.LoadSynchronous() : nullptr;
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
	Camera->SetFieldOfView(FMath::Lerp(HipFieldOfView, Def ? Def->AimFieldOfView : HipFieldOfView, Eased));
	if (Def)
	{
		ViewWeaponMesh->SetRelativeLocation(FMath::Lerp(Def->ViewOffset, Def->AimViewOffset, Eased));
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

void AFPSCharacter::ApplyFitting(const FFPSFitting& Fitting)
{
	if (HasAuthority())
	{
		const FFPSFittingStats Stats = UFPSFittingLibrary::GetFittingStats(Fitting);
		Health->InitVitals(Stats.MaxShield, Stats.MaxArmor);
		Weapon->SetWeapon(UFPSFittingLibrary::GetPrimaryWeapon(Fitting));
		Equipment->SetEquipment(Fitting);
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
		// Placeholder for a death animation: tip the body over.
		PlaceholderBody->SetRelativeRotation(FRotator(90., 0., 0.));
	}
}

void AFPSCharacter::ServerSetTriggerHeld_Implementation(bool bHeld)
{
	if (!bDead)
	{
		Weapon->SetTriggerHeld(bHeld);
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

	// A foot lands at each multiple of pi. The view falls onto the step and is caught sharply,
	// then rises more slowly through the stride; that asymmetry is what gives it weight.
	const float Stride = FMath::Fmod(BobPhase, UE_PI) / UE_PI;
	const float Dip = FMath::Pow(1.f - Stride, 2.5f);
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
		}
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
