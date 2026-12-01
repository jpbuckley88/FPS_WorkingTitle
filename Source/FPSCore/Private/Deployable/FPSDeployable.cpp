#include "Deployable/FPSDeployable.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSWeaponComponent.h"
#include "Game/FPSPlayerState.h"
#include "Player/FPSCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AFPSDeployable::AFPSDeployable()
{
	bReplicates = true;
	bAlwaysRelevant = true;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetRelativeScale3D(FVector(0.5, 0.5, 0.5));
	// World-dynamic so radial damage finds it; ignores pawns so it can never block a doorway.
	Body->SetCollisionObjectType(ECC_WorldDynamic);
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Body->SetStaticMesh(Cube.Object);
	}
}

void AFPSDeployable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSDeployable, TeamId);
	DOREPLIFETIME(AFPSDeployable, OwningPlayer);
}

void AFPSDeployable::InitDeployable(AFPSPlayerState* InOwner)
{
	OwningPlayer = InOwner;
	TeamId = InOwner ? InOwner->GetTeamId() : AFPSPlayerState::NoTeam;
}

void AFPSDeployable::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		Health = MaxHealth;
		if (Lifetime > 0.f)
		{
			SetLifeSpan(Lifetime);
		}
		if (PulseInterval > 0.f)
		{
			GetWorldTimerManager().SetTimer(PulseTimer, this, &AFPSDeployable::Pulse, PulseInterval, true);
		}
	}
}

float AFPSDeployable::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Health <= 0.f)
	{
		return 0.f;
	}

	const AFPSPlayerState* Attacker = EventInstigator ? EventInstigator->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (Attacker && Attacker->GetTeamId() == TeamId)
	{
		return 0.f;
	}

	const float Damage = FMath::Min(Health, Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser));
	Health -= Damage;
	if (Health <= 0.f)
	{
		Destroy();
	}
	return Damage;
}

void AFPSDeployable::ForEachFriendlyInRadius(TFunctionRef<void(AFPSCharacter&)> Function) const
{
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && It->GetTeamId() == TeamId
			&& FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) <= FMath::Square(Radius))
		{
			Function(**It);
		}
	}
}

AFPSSpawnBeacon::AFPSSpawnBeacon()
{
	DisplayName = TEXT("Spawn Beacon");
}

AFPSAmmoKit::AFPSAmmoKit()
{
	DisplayName = TEXT("Ammo Kit");
	Lifetime = 120.f;
	PulseInterval = 1.f;
}

void AFPSAmmoKit::Pulse()
{
	ForEachFriendlyInRadius([this](AFPSCharacter& Character)
	{
		Character.GetWeaponComponent()->AddReserveAmmo(RoundsPerPulse);
	});
}

AFPSRepairKit::AFPSRepairKit()
{
	DisplayName = TEXT("Repair Kit");
	Lifetime = 120.f;
	PulseInterval = 1.f;
}

void AFPSRepairKit::Pulse()
{
	ForEachFriendlyInRadius([this](AFPSCharacter& Character)
	{
		Character.GetHealth()->RestoreArmor(ArmorPerPulse);
	});
}

AFPSScanner::AFPSScanner()
{
	DisplayName = TEXT("Scanner");
	Lifetime = 90.f;
	Radius = 2500.f;
}
