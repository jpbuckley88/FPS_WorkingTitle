#include "Infrastructure/FPSInfrastructure.h"
#include "Infrastructure/FPSInfrastructureSubsystem.h"
#include "Game/FPSPlayerState.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"

AFPSInfrastructure::AFPSInfrastructure()
{
	bReplicates = true;
	bAlwaysRelevant = true;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetRelativeScale3D(FVector(3., 3., 3.));
	Body->SetMobility(EComponentMobility::Static);
	// World-dynamic so radial damage (which only looks for dynamic objects) can find it.
	Body->SetCollisionObjectType(ECC_WorldDynamic);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded())
	{
		Body->SetStaticMesh(Cube.Object);
	}
}

float AFPSInfrastructure::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || Integrity <= 0.f)
	{
		return 0.f;
	}

	const AFPSPlayerState* Attacker = EventInstigator ? EventInstigator->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (Attacker && Attacker->GetTeamId() == TeamId)
	{
		return 0.f;
	}

	const float Damage = FMath::Min(Integrity, Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser));
	if (Damage > 0.f)
	{
		Integrity -= Damage;
		if (Integrity <= 0.f)
		{
			SetState(EFPSInfrastructureState::Disabled);
		}
	}
	return Damage;
}

void AFPSInfrastructure::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSInfrastructure, InfrastructureType);
	DOREPLIFETIME(AFPSInfrastructure, TeamId);
	DOREPLIFETIME(AFPSInfrastructure, State);
	DOREPLIFETIME(AFPSInfrastructure, Integrity);
}

void AFPSInfrastructure::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		Integrity = MaxIntegrity;
	}
	if (UFPSInfrastructureSubsystem* Subsystem = GetWorld()->GetSubsystem<UFPSInfrastructureSubsystem>())
	{
		Subsystem->Register(this);
	}
}

void AFPSInfrastructure::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UFPSInfrastructureSubsystem* Subsystem = GetWorld()->GetSubsystem<UFPSInfrastructureSubsystem>())
	{
		Subsystem->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AFPSInfrastructure::SetState(EFPSInfrastructureState NewState)
{
	if (HasAuthority() && State != NewState)
	{
		State = NewState;
		ForceNetUpdate();
		OnRep_State();
	}
}

void AFPSInfrastructure::SetTeamId(uint8 NewTeamId)
{
	if (HasAuthority() && TeamId != NewTeamId)
	{
		TeamId = NewTeamId;
		ForceNetUpdate();
	}
}

void AFPSInfrastructure::OnRep_State()
{
	OnStateChanged.Broadcast(this, State);
}

float AFPSInfrastructure::Repair(float Amount)
{
	if (!HasAuthority() || Amount <= 0.f)
	{
		return 0.f;
	}

	const float Restored = FMath::Min(Amount, MaxIntegrity - Integrity);
	Integrity += Restored;
	if (Integrity >= MaxIntegrity)
	{
		SetState(EFPSInfrastructureState::Operational);
	}
	return Restored;
}

FString AFPSInfrastructure::GetShortName() const
{
	FString Name = InfrastructureType.GetTagName().ToString();
	int32 Dot = INDEX_NONE;
	if (Name.FindLastChar(TEXT('.'), Dot))
	{
		Name.RightChopInline(Dot + 1);
	}
	// "MortarBattery" is the tag; players read "Mortar Battery".
	return FName::NameToDisplayString(Name, /*bIsBool*/ false);
}
