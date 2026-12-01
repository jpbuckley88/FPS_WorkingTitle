#include "Player/FPSCharacter.h"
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
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AFPSCharacter::AFPSCharacter()
{
	BaseEyeHeight = 64.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0., 0., BaseEyeHeight));
	Camera->bUsePawnControlRotation = true;

	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(GetCapsuleComponent());
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetOwnerNoSee(true);
	PlaceholderBody->SetRelativeScale3D(FVector(0.6, 0.6, 1.76));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(Cylinder.Object);
	}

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

void AFPSCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bEquipmentHeld || !HasAuthority())
	{
		return;
	}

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
