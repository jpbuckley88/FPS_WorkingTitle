#include "Game/FPSObjective.h"
#include "Game/FPSGameMode.h"
#include "Game/FPSGameState.h"
#include "Game/FPSTeamState.h"
#include "Player/FPSCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AFPSObjective::AFPSObjective()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;

	Marker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Marker"));
	RootComponent = Marker;
	Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Marker->SetRelativeScale3D(FVector(1., 1., 4.));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		Marker->SetStaticMesh(Cylinder.Object);
	}
}

void AFPSObjective::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSObjective, ObjectiveName);
	DOREPLIFETIME(AFPSObjective, Progress);
	DOREPLIFETIME(AFPSObjective, bCaptured);
}

void AFPSObjective::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AFPSGameMode* GameMode = HasAuthority() ? GetWorld()->GetAuthGameMode<AFPSGameMode>() : nullptr;
	const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();
	if (bCaptured || !GameMode || !GameState || !GameMode->IsMatchInProgress())
	{
		return;
	}

	int32 Attackers = 0;
	int32 Defenders = 0;
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsDead() || FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) > FMath::Square(CaptureRadius))
		{
			continue;
		}
		const AFPSTeamState* Team = GameState->GetTeam(It->GetTeamId());
		if (Team && Team->GetRole() == EFPSTeamRole::Attacker)
		{
			++Attackers;
		}
		else if (Team && Team->GetRole() == EFPSTeamRole::Defender)
		{
			++Defenders;
		}
	}

	// Attackers alone make progress, a contested point holds, an empty point slowly resets.
	if (Attackers > 0 && Defenders == 0)
	{
		Progress += DeltaSeconds * FMath::Min(Attackers, MaxCapturers) / CaptureSeconds;
	}
	else if (Attackers == 0)
	{
		Progress -= DeltaSeconds / CaptureSeconds;
	}
	Progress = FMath::Clamp(Progress, 0.f, 1.f);

	if (Progress >= 1.f)
	{
		bCaptured = true;
		ForceNetUpdate();
		GameMode->NotifyObjectiveCaptured(this);
	}
}
