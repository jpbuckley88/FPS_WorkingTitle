#include "Command/FPSCommandEffect.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Combat/FPSBallistics.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSShell.h"
#include "Combat/FPSWeaponComponent.h"
#include "Deployable/FPSDeployable.h"
#include "FPSGameplayTags.h"
#include "Game/FPSGameMode.h"
#include "Game/FPSPlayerState.h"
#include "Infrastructure/FPSInfrastructure.h"
#include "Infrastructure/FPSInfrastructureSubsystem.h"
#include "Player/FPSCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

// ---------------------------------------------------------------------------------------------
// Built-in roster

UFPSBuiltInAbilities::UFPSBuiltInAbilities()
{
	auto Add = [this](const TCHAR* Name, const FText& DisplayName, EFPSCommandTier Tier, EFPSTeamRole TeamRole,
		const FGameplayTag& Structure, float Cooldown, UClass* Effect) -> UFPSCommandAbilityDef*
	{
		UFPSCommandAbilityDef* Def = CreateDefaultSubobject<UFPSCommandAbilityDef>(Name);
		Def->DisplayName = DisplayName;
		Def->RequiredTier = Tier;
		Def->RequiredRole = TeamRole;
		Def->RequiredInfrastructure = Structure;
		Def->CooldownSeconds = Cooldown;
		Def->EffectClass = Effect;
		Abilities.Add(Def);
		return Def;
	};

	// Squad
	Add(TEXT("MortarStrike"), INVTEXT("Mortar Strike"), EFPSCommandTier::Squad, EFPSTeamRole::None,
		FPSTags::Infrastructure_MortarBattery, 60.f, AFPSFireMission::StaticClass());
	Add(TEXT("SupplyDrop"), INVTEXT("Supply Drop"), EFPSCommandTier::Squad, EFPSTeamRole::None,
		FPSTags::Infrastructure_SupplyDepot, 90.f, AFPSSupplyCrate::StaticClass());
	Add(TEXT("Rally"), INVTEXT("Rally"), EFPSCommandTier::Squad, EFPSTeamRole::Attacker,
		FPSTags::Infrastructure_Bunker, 120.f, AFPSRallyPoint::StaticClass());

	// Platoon. Vehicle Call-in (attackers, Motor Pool) is added once vehicles exist.
	Add(TEXT("ReconSweep"), INVTEXT("Recon Sweep"), EFPSCommandTier::Platoon, EFPSTeamRole::Defender,
		FPSTags::Infrastructure_SensorArray, 120.f, AFPSReconSweep::StaticClass());
	Add(TEXT("AirStrike"), INVTEXT("Air Strike"), EFPSCommandTier::Platoon, EFPSTeamRole::Attacker,
		FPSTags::Infrastructure_Airfield, 180.f, AFPSAirStrike::StaticClass())
		->BlockedByEnemyInfrastructure = FPSTags::Infrastructure_AntiAirBattery;

	// Company
	Add(TEXT("ArtilleryBarrage"), INVTEXT("Artillery Barrage"), EFPSCommandTier::Company, EFPSTeamRole::Attacker,
		FPSTags::Infrastructure_ArtilleryEmplacement, 300.f, AFPSArtilleryBarrage::StaticClass());
	Add(TEXT("Jamming"), INVTEXT("Jamming"), EFPSCommandTier::Company, EFPSTeamRole::Defender,
		FPSTags::Infrastructure_SignalJammer, 240.f, AFPSJammingField::StaticClass());
	Add(TEXT("ReinforcementWave"), INVTEXT("Reinforcement Wave"), EFPSCommandTier::Company, EFPSTeamRole::Defender,
		FPSTags::Infrastructure_CommandUplink, 300.f, AFPSReinforcementWave::StaticClass());
}

const TArray<TObjectPtr<UFPSCommandAbilityDef>>& UFPSBuiltInAbilities::Get()
{
	return GetDefault<UFPSBuiltInAbilities>()->Abilities;
}

// ---------------------------------------------------------------------------------------------
// Base

AFPSCommandEffect::AFPSCommandEffect()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	bReplicates = true;
	bAlwaysRelevant = true;
}

void AFPSCommandEffect::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSCommandEffect, TeamId);
}

void AFPSCommandEffect::InitEffect(AController* InLeader, uint8 InTeamId, const UFPSCommandAbilityDef* InAbility)
{
	Leader = InLeader;
	TeamId = InTeamId;
	Ability = InAbility;
}

AFPSInfrastructure* AFPSCommandEffect::FindSourceStructure() const
{
	const UFPSInfrastructureSubsystem* Structures = GetWorld()->GetSubsystem<UFPSInfrastructureSubsystem>();
	if (!Structures || !Ability.IsValid() || !Ability->RequiredInfrastructure.IsValid())
	{
		return nullptr;
	}

	AFPSInfrastructure* Nearest = nullptr;
	double NearestDistance = TNumericLimits<double>::Max();
	for (AFPSInfrastructure* Structure : Structures->GetAll())
	{
		if (Structure && Structure->IsOperational() && Structure->GetTeamId() == TeamId
			&& Structure->GetInfrastructureType() == Ability->RequiredInfrastructure)
		{
			const double Distance = FVector::DistSquared(Structure->GetActorLocation(), GetActorLocation());
			if (Distance < NearestDistance)
			{
				Nearest = Structure;
				NearestDistance = Distance;
			}
		}
	}
	return Nearest;
}

void AFPSCommandEffect::DrawPlaceholderSphere(float Radius, const FColor& Color, float Seconds) const
{
#if ENABLE_DRAW_DEBUG
	if (GetNetMode() != NM_DedicatedServer)
	{
		DrawDebugSphere(GetWorld(), GetActorLocation(), Radius, 32, Color, false, Seconds);
	}
#endif
}

// ---------------------------------------------------------------------------------------------
// Fire missions

AFPSFireMission::AFPSFireMission()
{
	ShellClass = AFPSMortarShell::StaticClass();
}

void AFPSFireMission::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		Source = FindSourceStructure();
		bHasSource = Source.IsValid();
		GetWorldTimerManager().SetTimer(ShellTimer, this, &AFPSFireMission::FireShell, ShellInterval, true, FMath::Max(0.01f, Delay));
	}
}

FVector2D AFPSFireMission::GetShellOffset(int32 ShellIndex) const
{
	return FMath::RandPointInCircle(ScatterRadius);
}

void AFPSFireMission::GetShellLaunch(const FVector& Target, FVector& OutOrigin, float& OutFlightSeconds) const
{
	if (const AFPSInfrastructure* Structure = Source.Get())
	{
		// From just above the top of the structure, lobbed at a fixed angle.
		FVector Centre, Extent;
		Structure->GetActorBounds(/*bOnlyCollidingComponents*/ false, Centre, Extent);
		OutOrigin = Centre + FVector(0., 0., Extent.Z + 50.);
		OutFlightSeconds = static_cast<float>(FFPSBallistics::GetFlightSecondsAtElevation(OutOrigin, Target, 1., LaunchElevation, MinFlightSeconds));
	}
	else
	{
		OutOrigin = Target + FVector(0., 0., FallbackDropHeight);
		OutFlightSeconds = static_cast<float>(FFPSBallistics::GetFallSeconds(FallbackDropHeight, 1.));
	}
}

void AFPSFireMission::FireShell()
{
	// A structure that has been knocked out fires nothing more.
	if (bHasSource && bNeedsStructureThroughout && (!Source.IsValid() || !Source->IsOperational()))
	{
		EndMission();
		return;
	}

	const FVector2D Offset = GetShellOffset(ShellsFired);
	const FVector Target = GetActorLocation() + FVector(Offset.X, Offset.Y, 0.);

	FVector Origin;
	float FlightSeconds = 0.f;
	GetShellLaunch(Target, Origin, FlightSeconds);

	const AFPSShell* DefaultShell = (ShellClass ? ShellClass.Get() : AFPSShell::StaticClass())->GetDefaultObject<AFPSShell>();
	const FVector Velocity = FFPSBallistics::GetLaunchVelocity(Origin, Target, DefaultShell->GetGravityScale(), FlightSeconds);

	FFPSExplosionSpec Explosion;
	Explosion.Damage = ShellDamage;
	Explosion.Radius = ShellRadius;
	AFPSShell::Launch(GetWorld(), ShellClass, Origin, Velocity, Explosion, GetLeader(), Source.Get());

	if (++ShellsFired >= NumShells)
	{
		EndMission();
	}
}

void AFPSFireMission::EndMission()
{
	// The shells in the air look after themselves.
	GetWorldTimerManager().ClearTimer(ShellTimer);
	SetLifeSpan(1.f);
}

AFPSArtilleryBarrage::AFPSArtilleryBarrage()
{
	ShellClass = AFPSArtilleryShell::StaticClass();
	Delay = 2.f;
	NumShells = 30;
	ShellInterval = 0.4f;
	ScatterRadius = 1800.f;
	ShellDamage = 300.f;
	ShellRadius = 600.f;
	LaunchElevation = 45.f;
	MinFlightSeconds = 4.f;
	FallbackDropHeight = 10000.f;
}

AFPSAirStrike::AFPSAirStrike()
{
	ShellClass = AFPSBomb::StaticClass();
	Delay = 0.5f;
	NumShells = 12;
	ShellInterval = 0.15f;
	ScatterRadius = 150.f;
	ShellDamage = 200.f;
	ShellRadius = 450.f;
	// The aircraft is already inbound; losing the airfield does not call it back.
	bNeedsStructureThroughout = false;
}

FVector2D AFPSAirStrike::GetShellOffset(int32 ShellIndex) const
{
	const float Along = NumShells > 1 ? (static_cast<float>(ShellIndex) / (NumShells - 1) - 0.5f) * RunLength : 0.f;
	const FVector Forward = GetActorForwardVector();
	return FVector2D(Forward.X, Forward.Y).GetSafeNormal() * Along + FMath::RandPointInCircle(ScatterRadius);
}

void AFPSAirStrike::GetShellLaunch(const FVector& Target, FVector& OutOrigin, float& OutFlightSeconds) const
{
	// A bomb keeps the aircraft's speed as it falls, so it is let go that much short of where it is to land.
	OutFlightSeconds = static_cast<float>(FFPSBallistics::GetFallSeconds(RunAltitude, 1.));
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	OutOrigin = Target - Forward * (RunSpeed * OutFlightSeconds) + FVector(0., 0., RunAltitude);
}

// ---------------------------------------------------------------------------------------------
// Supply crate

AFPSSupplyCrate::AFPSSupplyCrate()
{
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetRelativeLocation(FVector(0., 0., 40.));
	Body->SetRelativeScale3D(FVector(0.8, 0.8, 0.8));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Body->SetStaticMesh(Cube.Object);
	}
}

void AFPSSupplyCrate::BeginPlay()
{
	Super::BeginPlay();

	DrawPlaceholderSphere(Radius, FColor::Green, Lifetime);
	if (HasAuthority())
	{
		SetLifeSpan(Lifetime);
		GetWorldTimerManager().SetTimer(PulseTimer, this, &AFPSSupplyCrate::Pulse, 1.f, true);
	}
}

void AFPSSupplyCrate::Pulse()
{
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && It->GetTeamId() == GetTeamId()
			&& FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) <= FMath::Square(Radius))
		{
			It->GetHealth()->RestoreArmor(ArmorPerSecond);
			It->GetWeaponComponent()->AddReserveAmmo(RoundsPerSecond);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Recon and jamming

void AFPSReconSweep::BeginPlay()
{
	Super::BeginPlay();

	DrawPlaceholderSphere(Radius, FColor::Cyan, Lifetime);
	if (HasAuthority())
	{
		SetLifeSpan(Lifetime);
	}
}

bool AFPSReconSweep::IsRevealed(const UWorld* World, uint8 ViewerTeamId, const AFPSCharacter* Target)
{
	if (!World || !Target || Target->IsDead() || Target->GetTeamId() == ViewerTeamId)
	{
		return false;
	}

	// Seen by either a recon sweep or a deployed scanner, unless the target's own team is jamming there.
	const FVector Location = Target->GetActorLocation();
	bool bSeen = false;
	for (TActorIterator<AFPSReconSweep> It(World); It && !bSeen; ++It)
	{
		bSeen = It->GetTeamId() == ViewerTeamId && FVector::DistSquared(It->GetActorLocation(), Location) <= FMath::Square(It->Radius);
	}
	for (TActorIterator<AFPSScanner> It(World); It && !bSeen; ++It)
	{
		bSeen = It->GetTeamId() == ViewerTeamId && FVector::DistSquared(It->GetActorLocation(), Location) <= FMath::Square(It->GetScanRadius());
	}
	return bSeen && !AFPSJammingField::IsCoveredBy(World, Target->GetTeamId(), Location);
}

void AFPSJammingField::BeginPlay()
{
	Super::BeginPlay();

	DrawPlaceholderSphere(Radius, FColor::Purple, Lifetime);
	if (HasAuthority())
	{
		SetLifeSpan(Lifetime);
	}
}

bool AFPSJammingField::IsJammed(const UWorld* World, uint8 VictimTeamId, const FVector& Location)
{
	for (TActorIterator<AFPSJammingField> It(World); It; ++It)
	{
		if (It->GetTeamId() != VictimTeamId && FVector::DistSquared(It->GetActorLocation(), Location) <= FMath::Square(It->Radius))
		{
			return true;
		}
	}
	return false;
}

bool AFPSJammingField::IsCoveredBy(const UWorld* World, uint8 OwnerTeamId, const FVector& Location)
{
	for (TActorIterator<AFPSJammingField> It(World); It; ++It)
	{
		if (It->GetTeamId() == OwnerTeamId && FVector::DistSquared(It->GetActorLocation(), Location) <= FMath::Square(It->Radius))
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------------------------
// Reinforcement and rally

void AFPSReinforcementWave::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		if (AFPSGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSGameMode>())
		{
			GameMode->RespawnTeamNow(GetTeamId());
		}
		SetLifeSpan(0.5f);
	}
}

void AFPSRallyPoint::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSRallyPoint, SquadIndex);
}

void AFPSRallyPoint::BeginPlay()
{
	Super::BeginPlay();

	DrawPlaceholderSphere(150.f, FColor::Blue, Lifetime);
	if (HasAuthority())
	{
		const AFPSPlayerState* Player = GetLeader() ? GetLeader()->GetPlayerState<AFPSPlayerState>() : nullptr;
		SquadIndex = Player ? Player->GetSquadIndex() : INDEX_NONE;
		SetLifeSpan(Lifetime);
	}
}
