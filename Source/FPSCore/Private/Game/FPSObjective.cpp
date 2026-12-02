#include "Game/FPSObjective.h"
#include "Game/FPSGameMode.h"
#include "Game/FPSGameState.h"
#include "Game/FPSTeamState.h"
#include "Game/FPSPlayerState.h"
#include "Economy/FPSEconomy.h"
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
	DOREPLIFETIME(AFPSObjective, Capture);
	DOREPLIFETIME(AFPSObjective, bCaptured);
	DOREPLIFETIME(AFPSObjective, bActive);
}

void AFPSObjective::SetActive(bool bInActive)
{
	if (HasAuthority())
	{
		bActive = bInActive;
		SetActorHiddenInGame(!bInActive);
		ForceNetUpdate();
	}
}

void AFPSObjective::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AFPSGameMode* GameMode = HasAuthority() ? GetWorld()->GetAuthGameMode<AFPSGameMode>() : nullptr;
	const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();
	ScoringTeamId = FFPSCaptureState::NoTeam;
	if (!bActive || bCaptured || !GameMode || !GameState || !GameMode->IsMatchInProgress())
	{
		return;
	}

	// In attack/defend only the attackers capture; everyone else on the point just holds them off.
	const EFPSMatchMode Mode = GameState->GetMatchMode();
	const bool bAttackDefend = Mode == EFPSMatchMode::AttackDefend;

	uint8 PresentTeamId = FFPSCaptureState::NoTeam;
	int32 NumPresent = 0;
	bool bContested = false;
	bool bBlocked = false;
	TArray<const AFPSCharacter*, TInlineAllocator<16>> OnPoint;
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsDead() || FVector::DistSquared(It->GetActorLocation(), GetActorLocation()) > FMath::Square(CaptureRadius))
		{
			continue;
		}
		OnPoint.Add(*It);
		const AFPSTeamState* Team = GameState->GetTeam(It->GetTeamId());
		if (!Team)
		{
			continue;
		}
		if (bAttackDefend && Team->GetRole() != EFPSTeamRole::Attacker)
		{
			bBlocked = true;
		}
		else if (PresentTeamId == FFPSCaptureState::NoTeam || PresentTeamId == Team->GetTeamId())
		{
			PresentTeamId = Team->GetTeamId();
			++NumPresent;
		}
		else
		{
			bContested = true;
		}
	}
	bContested |= bBlocked && NumPresent > 0;

	if (Capture.Advance(bContested ? FFPSCaptureState::NoTeam : PresentTeamId, NumPresent, bContested, DeltaSeconds, CaptureSeconds, MaxCapturers))
	{
		ForceNetUpdate();
		if (bAttackDefend)
		{
			bCaptured = true;
		}

		// Paid before the game mode hears of it, in case this capture ends the match.
		for (const AFPSCharacter* Character : OnPoint)
		{
			AFPSPlayerState* Capturer = Character->GetPlayerState<AFPSPlayerState>();
			if (Capturer && Capturer->GetTeamId() == Capture.OwnerTeamId)
			{
				Capturer->AddMarks(FFPSEconomy::CaptureReward);
			}
		}
		GameMode->NotifyObjectiveCaptured(this);
	}

	if (Mode == EFPSMatchMode::Domination)
	{
		ScoringTeamId = Capture.OwnerTeamId;
	}
	else if (Mode == EFPSMatchMode::KingOfTheHill && !bContested && PresentTeamId == Capture.OwnerTeamId)
	{
		// Holding the hill means being on it.
		ScoringTeamId = Capture.OwnerTeamId;
	}
}
