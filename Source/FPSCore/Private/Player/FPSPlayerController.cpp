#include "Player/FPSPlayerController.h"
#include "Backend/FPSBackendSubsystem.h"
#include "Economy/FPSEconomy.h"
#include "Engine/GameInstance.h"
#include "Player/FPSCharacter.h"
#include "Player/FPSCharacterMovementComponent.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Fitting/FPSProfileSave.h"
#include "Game/FPSGameMode.h"
#include "Game/FPSGameState.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSTeamState.h"
#include "UI/FPSMenuSubsystem.h"
#include "Deployable/FPSDeployable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

// Holds the sights up with no key held, for looking at the aimed view in unattended runs.
static TAutoConsoleVariable<int32> CVarForceAim(TEXT("fps.ForceAim"), 0, TEXT("1 keeps the local player aiming down the sights."));

void AFPSPlayerController::BuildInput()
{
	if (MappingContext)
	{
		return;
	}

	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};
	MoveAction = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	JumpAction = MakeAction(TEXT("IA_Jump"), EInputActionValueType::Boolean);
	SprintAction = MakeAction(TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	CrouchAction = MakeAction(TEXT("IA_Crouch"), EInputActionValueType::Boolean);
	FireAction = MakeAction(TEXT("IA_Fire"), EInputActionValueType::Boolean);
	AimAction = MakeAction(TEXT("IA_Aim"), EInputActionValueType::Boolean);
	ReloadAction = MakeAction(TEXT("IA_Reload"), EInputActionValueType::Boolean);
	CommandAction = MakeAction(TEXT("IA_Command"), EInputActionValueType::Boolean);
	EquipmentAction = MakeAction(TEXT("IA_Equipment"), EInputActionValueType::Boolean);
	NextEquipmentAction = MakeAction(TEXT("IA_NextEquipment"), EInputActionValueType::Boolean);
	GrenadeAction = MakeAction(TEXT("IA_Grenade"), EInputActionValueType::Boolean);
	CalloutAction = MakeAction(TEXT("IA_Callout"), EInputActionValueType::Boolean);
	MenuAction = MakeAction(TEXT("IA_Menu"), EInputActionValueType::Boolean);

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Default"));
	UInputMappingContext* Context = MappingContext;

	// Move is X = right, Y = forward. A key reports on X, so forward/back swizzle it onto Y.
	auto MapMove = [this, Context](FKey Key, bool bSwizzle, bool bNegate)
	{
		FEnhancedActionKeyMapping& Mapping = Context->MapKey(MoveAction, Key);
		if (bSwizzle)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Context));
		}
		if (bNegate)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Context));
		}
	};
	MapMove(EKeys::W, true, false);
	MapMove(EKeys::S, true, true);
	MapMove(EKeys::D, false, false);
	MapMove(EKeys::A, false, true);

	// Mouse up is positive Y, but positive pitch input looks down.
	UInputModifierNegate* InvertY = NewObject<UInputModifierNegate>(Context);
	InvertY->bX = false;
	InvertY->bZ = false;
	Context->MapKey(LookAction, EKeys::Mouse2D).Modifiers.Add(InvertY);

	Context->MapKey(JumpAction, EKeys::SpaceBar);
	Context->MapKey(SprintAction, EKeys::LeftShift);
	// Crouch is held. Pressing it at a sprint slides.
	Context->MapKey(CrouchAction, EKeys::C);
	Context->MapKey(FireAction, EKeys::LeftMouseButton);
	Context->MapKey(AimAction, EKeys::RightMouseButton);
	Context->MapKey(ReloadAction, EKeys::R);
	Context->MapKey(CommandAction, EKeys::Q);
	Context->MapKey(EquipmentAction, EKeys::F);
	Context->MapKey(NextEquipmentAction, EKeys::X);
	// Held to cook, let go to throw.
	Context->MapKey(GrenadeAction, EKeys::G);
	Context->MapKey(CalloutAction, EKeys::MiddleMouseButton);

	// F10 as well as Escape, because Escape stops play-in-editor before the game sees it.
	// While a menu is up input is UI-only and the menu handles the same two keys itself.
	Context->MapKey(MenuAction, EKeys::Escape);
	Context->MapKey(MenuAction, EKeys::F10);
}

void AFPSPlayerController::AddMappingContext()
{
	if (const ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			BuildInput();
			if (!Subsystem->HasMappingContext(MappingContext))
			{
				Subsystem->AddMappingContext(MappingContext, 0);
			}
		}
	}
}

void AFPSPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();
	AddMappingContext();
}

void AFPSPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	BuildInput();
	AddMappingContext();

	if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent))
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AFPSPlayerController::Move);
		Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AFPSPlayerController::Look);
		Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AFPSPlayerController::JumpPressed);
		Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &AFPSPlayerController::JumpReleased);
		Input->BindAction(SprintAction, ETriggerEvent::Started, this, &AFPSPlayerController::SprintPressed);
		Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &AFPSPlayerController::SprintReleased);
		Input->BindAction(SprintAction, ETriggerEvent::Canceled, this, &AFPSPlayerController::SprintReleased);
		Input->BindAction(CrouchAction, ETriggerEvent::Started, this, &AFPSPlayerController::CrouchPressed);
		Input->BindAction(CrouchAction, ETriggerEvent::Completed, this, &AFPSPlayerController::CrouchReleased);
		Input->BindAction(CrouchAction, ETriggerEvent::Canceled, this, &AFPSPlayerController::CrouchReleased);
		Input->BindAction(FireAction, ETriggerEvent::Started, this, &AFPSPlayerController::FirePressed);
		Input->BindAction(FireAction, ETriggerEvent::Completed, this, &AFPSPlayerController::FireReleased);
		Input->BindAction(FireAction, ETriggerEvent::Canceled, this, &AFPSPlayerController::FireReleased);
		Input->BindAction(AimAction, ETriggerEvent::Started, this, &AFPSPlayerController::AimPressed);
		Input->BindAction(AimAction, ETriggerEvent::Completed, this, &AFPSPlayerController::AimReleased);
		Input->BindAction(AimAction, ETriggerEvent::Canceled, this, &AFPSPlayerController::AimReleased);
		Input->BindAction(ReloadAction, ETriggerEvent::Started, this, &AFPSPlayerController::ReloadPressed);
		Input->BindAction(CommandAction, ETriggerEvent::Started, this, &AFPSPlayerController::CommandPressed);
		Input->BindAction(CommandAction, ETriggerEvent::Completed, this, &AFPSPlayerController::CommandReleased);
		Input->BindAction(CommandAction, ETriggerEvent::Canceled, this, &AFPSPlayerController::CommandReleased);
		Input->BindAction(EquipmentAction, ETriggerEvent::Started, this, &AFPSPlayerController::EquipmentPressed);
		Input->BindAction(EquipmentAction, ETriggerEvent::Completed, this, &AFPSPlayerController::EquipmentReleased);
		Input->BindAction(EquipmentAction, ETriggerEvent::Canceled, this, &AFPSPlayerController::EquipmentReleased);
		Input->BindAction(NextEquipmentAction, ETriggerEvent::Started, this, &AFPSPlayerController::NextEquipmentPressed);
		Input->BindAction(GrenadeAction, ETriggerEvent::Started, this, &AFPSPlayerController::GrenadePressed);
		Input->BindAction(GrenadeAction, ETriggerEvent::Completed, this, &AFPSPlayerController::GrenadeReleased);
		Input->BindAction(GrenadeAction, ETriggerEvent::Canceled, this, &AFPSPlayerController::GrenadeReleased);
		Input->BindAction(CalloutAction, ETriggerEvent::Started, this, &AFPSPlayerController::CalloutPressed);
		Input->BindAction(CalloutAction, ETriggerEvent::Completed, this, &AFPSPlayerController::CalloutReleased);
		Input->BindAction(CalloutAction, ETriggerEvent::Canceled, this, &AFPSPlayerController::CalloutReleased);
		Input->BindAction(MenuAction, ETriggerEvent::Started, this, &AFPSPlayerController::MenuPressed);
	}
}

void AFPSPlayerController::Move(const FInputActionValue& Value)
{
	if (APawn* ControlledPawn = GetPawn())
	{
		const FVector2D Axis = Value.Get<FVector2D>();
		const FRotationMatrix Yaw(FRotator(0., GetControlRotation().Yaw, 0.));
		ControlledPawn->AddMovementInput(Yaw.GetUnitAxis(EAxis::X), Axis.Y);
		ControlledPawn->AddMovementInput(Yaw.GetUnitAxis(EAxis::Y), Axis.X);
	}
}

void AFPSPlayerController::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (bCalloutWheelOpen)
	{
		// The view holds still while the wheel is up. Mouse up arrives as negative Y, which is up the screen too.
		CalloutWheelCursor = FFPSCalloutWheel::MoveCursor(CalloutWheelCursor, Axis);
		return;
	}
	if (bCommandWheelOpen)
	{
		CommandWheelCursor = FFPSWheel::MoveCursor(CommandWheelCursor, Axis);
		return;
	}
	AddYawInput(Axis.X);
	AddPitchInput(Axis.Y);
}

void AFPSPlayerController::JumpPressed()
{
	if (ACharacter* ControlledCharacter = GetCharacter())
	{
		ControlledCharacter->Jump();
	}
}

void AFPSPlayerController::JumpReleased()
{
	if (ACharacter* ControlledCharacter = GetCharacter())
	{
		ControlledCharacter->StopJumping();
	}
}

void AFPSPlayerController::SprintPressed()
{
	bSprintHeld = true;
}

void AFPSPlayerController::SprintReleased()
{
	bSprintHeld = false;
}

void AFPSPlayerController::AimPressed()
{
	bAimHeld = true;
}

void AFPSPlayerController::AimReleased()
{
	bAimHeld = false;
}

void AFPSPlayerController::CrouchPressed()
{
	if (ACharacter* ControlledCharacter = GetCharacter())
	{
		ControlledCharacter->Crouch();
	}
}

void AFPSPlayerController::CrouchReleased()
{
	if (ACharacter* ControlledCharacter = GetCharacter())
	{
		ControlledCharacter->UnCrouch();
	}
}

void AFPSPlayerController::UpdateSprint()
{
	// Nobody fires at a sprint: holding the trigger drops to a jog for as long as it is held.
	// Set every frame so a freshly spawned pawn picks up a key that is already down.
	const AFPSCharacter* ControlledCharacter = Cast<AFPSCharacter>(GetPawn());
	if (UFPSCharacterMovementComponent* Movement = ControlledCharacter ? ControlledCharacter->GetFPSMovement() : nullptr)
	{
		Movement->SetWantsToSprint(bSprintHeld && !bFireHeld);
		Movement->SetWantsToAim(bAimHeld || CVarForceAim.GetValueOnGameThread() != 0);
	}
}

void AFPSPlayerController::FirePressed()
{
	bFireHeld = true;
	if (AFPSCharacter* ControlledCharacter = Cast<AFPSCharacter>(GetPawn()))
	{
		ControlledCharacter->ServerSetTriggerHeld(true);
	}
}

void AFPSPlayerController::FireReleased()
{
	bFireHeld = false;
	if (AFPSCharacter* ControlledCharacter = Cast<AFPSCharacter>(GetPawn()))
	{
		ControlledCharacter->ServerSetTriggerHeld(false);
	}
}

void AFPSPlayerController::ReloadPressed()
{
	if (AFPSCharacter* ControlledCharacter = Cast<AFPSCharacter>(GetPawn()))
	{
		ControlledCharacter->ServerReload();
	}
}

void AFPSPlayerController::GetAvailableCommandAbilities(TArray<const UFPSCommandAbilityDef*>& OutAbilities) const
{
	OutAbilities.Reset();
	const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();
	const AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();
	const AFPSTeamState* Team = GameState && FPSPlayer ? GameState->GetTeam(FPSPlayer->GetTeamId()) : nullptr;
	if (!Team)
	{
		return;
	}
	for (const UFPSCommandAbilityDef* Ability : GameState->GetCommandAbilities())
	{
		const EFPSCommandAbilityStatus Status = Team->GetCommandAbilityStatus(FPSPlayer, Ability);
		if (Ability && Status != EFPSCommandAbilityStatus::NoAuthority && Status != EFPSCommandAbilityStatus::WrongRole)
		{
			OutAbilities.Add(Ability);
		}
	}
}

void AFPSPlayerController::CommandPressed()
{
	// The wheel comes up at once and stays while the key is held. A player with no abilities has no wheel.
	TArray<const UFPSCommandAbilityDef*> Abilities;
	GetAvailableCommandAbilities(Abilities);
	if (GetPawn() && !bCalloutWheelOpen && Abilities.Num() > 0)
	{
		bCommandWheelOpen = true;
		CommandWheelCursor = FVector2D::ZeroVector;
	}
}

void AFPSPlayerController::CommandReleased()
{
	if (!bCommandWheelOpen)
	{
		return;
	}
	bCommandWheelOpen = false;

	// The same list the HUD drew the wheel from.
	TArray<const UFPSCommandAbilityDef*> Abilities;
	GetAvailableCommandAbilities(Abilities);
	const int32 Selection = FFPSWheel::GetSelection(CommandWheelCursor, Abilities.Num());
	if (Selection != INDEX_NONE)
	{
		UseCommandAbilityAtAim(Abilities[Selection]);
	}
}

void AFPSPlayerController::UseCommandAbilityAtAim(const UFPSCommandAbilityDef* Ability)
{
	const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();
	const AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();
	const AFPSTeamState* Team = GameState && FPSPlayer ? GameState->GetTeam(FPSPlayer->GetTeamId()) : nullptr;
	if (!Team || !Ability || !GetPawn() || !Team->CanUseCommandAbility(FPSPlayer, Ability))
	{
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	GetPlayerViewPoint(ViewLocation, ViewRotation);

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSCommandTarget), true, GetPawn());
	if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * 50000., ECC_Visibility, Params))
	{
		ServerUseCommandAbility(Ability, Hit.ImpactPoint);
	}
}

void AFPSPlayerController::ServerUseCommandAbility_Implementation(const UFPSCommandAbilityDef* Ability, FVector_NetQuantize TargetLocation)
{
	const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();
	const AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();
	AFPSTeamState* Team = GameState && FPSPlayer ? GameState->GetTeam(FPSPlayer->GetTeamId()) : nullptr;

	// Only abilities this match offers, and only from a living leader.
	if (Team && Ability && GetPawn() && GameState->GetCommandAbilities().Contains(Ability))
	{
		Team->UseCommandAbility(this, Ability, TargetLocation);
	}
}

bool AFPSPlayerController::IsCalloutTarget(const AActor* Actor, uint8 CallerTeamId)
{
	if (const AFPSCharacter* Soldier = Cast<AFPSCharacter>(Actor))
	{
		return !Soldier->IsDead() && Soldier->GetTeamId() != CallerTeamId && Soldier->GetTeamId() != AFPSPlayerState::NoTeam;
	}
	if (const AFPSDeployable* Deployable = Cast<AFPSDeployable>(Actor))
	{
		return Deployable->GetTeamId() != CallerTeamId;
	}
	return false;
}

void AFPSPlayerController::CalloutPressed()
{
	bCalloutHeld = true;
	CalloutPressTime = GetWorld()->GetRealTimeSeconds();
}

void AFPSPlayerController::UpdateWheels()
{
	if (!GetPawn())
	{
		// Died or left with a key down: there is nothing to call out or command from.
		bCalloutHeld = false;
		bCalloutWheelOpen = false;
		bCommandWheelOpen = false;
	}
	if (bCalloutHeld && !bCalloutWheelOpen && !bCommandWheelOpen
		&& GetWorld()->GetRealTimeSeconds() - CalloutPressTime >= FFPSCalloutWheel::HoldTime)
	{
		bCalloutWheelOpen = true;
		CalloutWheelCursor = FVector2D::ZeroVector;
	}
}

void AFPSPlayerController::CalloutReleased()
{
	if (!bCalloutHeld)
	{
		return;
	}
	bCalloutHeld = false;

	// A tap calls out whatever is under the crosshair; from the wheel, what the cursor is over, if anything.
	if (!bCalloutWheelOpen)
	{
		CallOutAtAim(TOptional<EFPSCalloutType>());
		return;
	}
	bCalloutWheelOpen = false;
	const int32 Selection = FFPSCalloutWheel::GetSelection(CalloutWheelCursor);
	if (Selection != INDEX_NONE)
	{
		CallOutAtAim(FFPSCalloutWheel::GetOptions()[Selection]);
	}
}

void AFPSPlayerController::CallOutAtAim(TOptional<EFPSCalloutType> Type)
{
	const AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();
	const AFPSCharacter* Caller = Cast<AFPSCharacter>(GetPawn());
	if (!FPSPlayer || FPSPlayer->GetTeamId() == AFPSPlayerState::NoTeam || !Caller || Caller->IsDead())
	{
		return;
	}
	const uint8 TeamId = FPSPlayer->GetTeamId();

	// A request goes on the caller, wherever they are looking.
	if (Type.IsSet() && FFPSCalloutRules::IsRequest(Type.GetValue()))
	{
		ServerCallOut(Type.GetValue(), Caller->GetActorLocation(), nullptr);
		return;
	}

	FVector Eye;
	FRotator ViewRotation;
	GetPlayerViewPoint(Eye, ViewRotation);
	const FVector Aim = ViewRotation.Vector();

	// Whatever is under the crosshair: an enemy, or else the place.
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSCallout), false, Caller);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Aim * FFPSCalloutRules::MaxRange, ECC_Visibility, Params);
	FVector Point = Hit.ImpactPoint;
	AActor* Target = bHit && IsCalloutTarget(Hit.GetActor(), TeamId) ? Hit.GetActor() : nullptr;

	// A near miss still counts: failing a direct hit, the visible enemy closest to the crosshair.
	const bool bWantsEnemy = !Type.IsSet() || Type.GetValue() == EFPSCalloutType::Enemy;
	if (!bWantsEnemy)
	{
		Target = nullptr;
	}
	else if (!Target)
	{
		double BestDegrees = 0.0;
		auto Consider = [&](AActor* Candidate)
		{
			double Degrees = 0.0;
			const FVector Centre = Candidate->GetActorLocation();
			if (!IsCalloutTarget(Candidate, TeamId) || !FFPSCalloutRules::IsInAimCone(Eye, Aim, Centre, Degrees) || (Target && Degrees >= BestDegrees))
			{
				return;
			}
			FHitResult Blocked;
			FCollisionQueryParams SightParams(SCENE_QUERY_STAT(FPSCalloutSight), false, Caller);
			SightParams.AddIgnoredActor(Candidate);
			if (!GetWorld()->LineTraceSingleByChannel(Blocked, Eye, Centre, ECC_Visibility, SightParams))
			{
				Target = Candidate;
				Point = Centre;
				BestDegrees = Degrees;
			}
		};
		for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
		{
			Consider(*It);
		}
		for (TActorIterator<AFPSDeployable> It(GetWorld()); It; ++It)
		{
			Consider(*It);
		}
	}

	if (Target || bHit)
	{
		ServerCallOut(Type.Get(Target ? EFPSCalloutType::Enemy : EFPSCalloutType::Location), Point, Target);
	}
}

void AFPSPlayerController::ServerCallOut_Implementation(EFPSCalloutType Type, FVector_NetQuantize Location, AActor* Target)
{
	const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();
	const AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();
	const AFPSCharacter* Caller = Cast<AFPSCharacter>(GetPawn());
	const double Now = GetWorld()->GetTimeSeconds();
	if (!GameState || !FPSPlayer || FPSPlayer->GetTeamId() == AFPSPlayerState::NoTeam || !Caller || Caller->IsDead()
		|| !FFPSCalloutRules::IsValidType(Type) || !FFPSCalloutRules::CanCallOut(Now, LastCalloutTime))
	{
		return;
	}

	// A mark follows a target only if the server agrees it is an enemy and has it about where
	// the caller saw it; otherwise the callout is just the place.
	const bool bRequest = FFPSCalloutRules::IsRequest(Type);
	const bool bTracks = Type == EFPSCalloutType::Enemy && IsCalloutTarget(Target, FPSPlayer->GetTeamId())
		&& FVector::DistSquared(Target->GetActorLocation(), Location) <= FMath::Square(FFPSCalloutRules::TargetSlack);

	// The caller must be able to see it. The trace stops just short, so the surface a place is on does not hide it.
	// A request needs no check: it goes where the server has the caller.
	const FVector Seen = bRequest ? Caller->GetActorLocation() : FVector(Location);
	if (!bRequest)
	{
		const FVector Eye = Caller->GetPawnViewLocation();
		if (FVector::DistSquared(Eye, Seen) > FMath::Square(FFPSCalloutRules::MaxRange + FFPSCalloutRules::TargetSlack))
		{
			return;
		}
		FHitResult Blocked;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSCalloutCheck), false, Caller);
		if (bTracks)
		{
			Params.AddIgnoredActor(Target);
		}
		if (GetWorld()->LineTraceSingleByChannel(Blocked, Eye, Seen + (Eye - Seen).GetSafeNormal() * 30., ECC_Visibility, Params))
		{
			return;
		}
	}
	LastCalloutTime = Now;

	FFPSCallout Callout;
	Callout.Type = Type;
	Callout.AuthorId = FPSPlayer->GetPlayerId();
	Callout.Target = bTracks ? Target : nullptr;
	Callout.Location = bTracks ? Target->GetActorLocation() : Seen;

	for (const APlayerState* Other : GameState->PlayerArray)
	{
		const AFPSPlayerState* Listener = Cast<AFPSPlayerState>(Other);
		AFPSPlayerController* Controller = Listener ? Cast<AFPSPlayerController>(Listener->GetOwningController()) : nullptr;
		if (Controller && FFPSCalloutRules::IsSeenBy(Callout.Type,
			Listener->GetTeamId() == FPSPlayer->GetTeamId(), Listener->GetSquadIndex() == FPSPlayer->GetSquadIndex()))
		{
			Controller->ClientReceiveCallout(Callout);
		}
	}
}

void AFPSPlayerController::ClientReceiveCallout_Implementation(const FFPSCallout& Callout)
{
	Callouts.Add(Callout, GetWorld()->GetTimeSeconds());
}

const TArray<FFPSCallout>& AFPSPlayerController::GetCallouts()
{
	Callouts.Prune(GetWorld()->GetTimeSeconds());

	// A mark ends with the enemy it was on, or when this player changes to that enemy's side.
	const AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();
	const uint8 TeamId = FPSPlayer ? FPSPlayer->GetTeamId() : AFPSPlayerState::NoTeam;
	Callouts.Entries.RemoveAll([TeamId](const FFPSCallout& Entry)
	{
		return Entry.bTracksTarget && !IsCalloutTarget(Entry.Target.Get(), TeamId);
	});
	return Callouts.Entries;
}

void AFPSPlayerController::EquipmentPressed()
{
	if (AFPSCharacter* ControlledCharacter = Cast<AFPSCharacter>(GetPawn()))
	{
		ControlledCharacter->ServerSetEquipmentHeld(true);
	}
}

void AFPSPlayerController::EquipmentReleased()
{
	if (AFPSCharacter* ControlledCharacter = Cast<AFPSCharacter>(GetPawn()))
	{
		ControlledCharacter->ServerSetEquipmentHeld(false);
	}
}

void AFPSPlayerController::NextEquipmentPressed()
{
	if (AFPSCharacter* ControlledCharacter = Cast<AFPSCharacter>(GetPawn()))
	{
		ControlledCharacter->ServerNextEquipment();
	}
}

void AFPSPlayerController::GrenadePressed()
{
	bGrenadeHeld = true;
	if (AFPSCharacter* ControlledCharacter = Cast<AFPSCharacter>(GetPawn()))
	{
		ControlledCharacter->ServerSetGrenadeHeld(true);
	}
}

void AFPSPlayerController::GrenadeReleased()
{
	if (!bGrenadeHeld)
	{
		return;
	}
	bGrenadeHeld = false;
	if (AFPSCharacter* ControlledCharacter = Cast<AFPSCharacter>(GetPawn()))
	{
		ControlledCharacter->ServerSetGrenadeHeld(false);
	}
}

void AFPSPlayerController::MenuPressed()
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (UFPSMenuSubsystem* Menu = LocalPlayer ? LocalPlayer->GetSubsystem<UFPSMenuSubsystem>() : nullptr)
	{
		// Let go of everything held: the releases will not reach the game.
		FireReleased();
		AimReleased();
		EquipmentReleased();
		// A grenade already cooking is thrown rather than left to go off behind the menu.
		GrenadeReleased();
		SprintReleased();
		CrouchReleased();
		bCalloutHeld = false;
		bCalloutWheelOpen = false;
		bCommandWheelOpen = false;
		Menu->ToggleMenu();
	}
}

void AFPSPlayerController::ServerRequestSquad_Implementation(int32 SquadIndex)
{
	const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();
	AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();
	if (AFPSTeamState* Team = GameState && FPSPlayer ? GameState->GetTeam(FPSPlayer->GetTeamId()) : nullptr)
	{
		Team->MovePlayerToSquad(FPSPlayer, SquadIndex);
	}
}

void AFPSPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdateSprint();
	UpdateWheels();
	UpdateMenu();
	UpdateWallet();
}

void AFPSPlayerController::UpdateWallet()
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UFPSMenuSubsystem* Menu = LocalPlayer ? LocalPlayer->GetSubsystem<UFPSMenuSubsystem>() : nullptr;
	const AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();
	if (!Menu || !FPSPlayer)
	{
		return;
	}

	if (UFPSBackendSubsystem* Backend = Menu->GetBackend(); Backend && Backend->IsEnabled())
	{
		// The balance is the back end's: nothing is reported and nothing is saved here.
		if (bWalletReported)
		{
			return;
		}
		switch (Backend->GetStatus())
		{
		case EFPSBackendStatus::Offline:
			// Straight into a map, past the main menu that would have logged in.
			Menu->ConnectBackend();
			break;
		case EFPSBackendStatus::Connecting:
			break;
		case EFPSBackendStatus::Online:
			bWalletReported = true;
			Backend->RequestTicket([WeakThis = TWeakObjectPtr<AFPSPlayerController>(this)](const FString& Ticket)
			{
				if (WeakThis.IsValid() && !Ticket.IsEmpty())
				{
					WeakThis->ServerPresentTicket(Ticket);
				}
			});
			break;
		default:
			// No account to show: the match is played on the free starters.
			bWalletReported = true;
			break;
		}
		return;
	}

	UFPSProfileSave* Profile = Menu->GetProfile();
	if (!bWalletReported)
	{
		bWalletReported = true;
		ServerReportWallet(Profile->Marks);
	}
	else if (FPSPlayer->IsWalletLoaded() && FPSPlayer->GetMarks() != Profile->Marks)
	{
		Profile->Marks = FPSPlayer->GetMarks();
		Menu->SaveProfile();
	}
}

void AFPSPlayerController::ServerReportWallet_Implementation(int32 Balance)
{
	// With a back end, a balance is only ever what it says.
	const UGameInstance* GameInstance = GetGameInstance();
	const UFPSBackendSubsystem* Backend = GameInstance ? GameInstance->GetSubsystem<UFPSBackendSubsystem>() : nullptr;
	AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();
	if (FPSPlayer && !(Backend && Backend->IsEnabled()))
	{
		FPSPlayer->LoadWallet(Balance);
	}
}

void AFPSPlayerController::ServerPresentTicket_Implementation(const FString& Ticket)
{
	constexpr int32 MaxTicketLength = 128;
	const UGameInstance* GameInstance = GetGameInstance();
	UFPSBackendSubsystem* Backend = GameInstance ? GameInstance->GetSubsystem<UFPSBackendSubsystem>() : nullptr;
	if (!Backend || !Backend->CanActAsServer() || bTicketPresented || Ticket.IsEmpty() || Ticket.Len() > MaxTicketLength)
	{
		return;
	}

	bTicketPresented = true;
	Backend->RedeemTicket(Ticket, [WeakThis = TWeakObjectPtr<AFPSPlayerController>(this)](bool bValid, const FFPSBackendPlayer& Redeemed)
	{
		AFPSPlayerState* FPSPlayer = WeakThis.IsValid() ? WeakThis->GetPlayerState<AFPSPlayerState>() : nullptr;
		if (!bValid || !FPSPlayer)
		{
			return;
		}

		FPSPlayer->SetAccountId(Redeemed.AccountId);
		FPSPlayer->LoadWallet(FFPSEconomy::ClampBalance(Redeemed.Marks));

		FFPSClanBadge Clan;
		Clan.ClanId = Redeemed.Clan.ClanId;
		Clan.Name = Redeemed.Clan.Name;
		Clan.Tag = Redeemed.Clan.Tag;
		FPSPlayer->SetClan(Clan);
	});
}

void AFPSPlayerController::UpdateMenu()
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UFPSMenuSubsystem* Menu = LocalPlayer ? LocalPlayer->GetSubsystem<UFPSMenuSubsystem>() : nullptr;
	if (!Menu)
	{
		return;
	}

	const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();
	const AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();

	FFPSMenuFlowState State;
	State.bReady = GameState && FPSPlayer;
	if (State.bReady)
	{
		State.bAutoDeploy = GameState->IsAutoDeploy();
		State.bHasTeam = FPSPlayer->GetTeamId() != AFPSPlayerState::NoTeam;
		State.bHasPawn = GetPawn() != nullptr;
		State.bMatchEnded = GameState->HasMatchEnded();
	}
	Menu->SetRequiredScreen(FPSMenuFlow::GetRequiredScreen(State));
}

void AFPSPlayerController::ServerRequestTeam_Implementation(uint8 TeamId)
{
	if (AFPSGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSGameMode>())
	{
		GameMode->RequestJoinTeam(this, TeamId);
	}
}

void AFPSPlayerController::ServerSelectStarter_Implementation(int32 Index)
{
	if (AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>())
	{
		// A starter replaces whatever loadout was chosen before.
		FPSPlayer->SetLoadout(FFPSLoadout());
		FPSPlayer->SetStarterIndex(Index);
	}
}

void AFPSPlayerController::ServerSelectFitting_Implementation(const FFPSFittingSpec& Spec)
{
	// More modules than any frame has slots for is not a fitting; do not look them all up.
	constexpr int32 MaxModules = 32;
	AFPSGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSGameMode>();
	AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();
	FFPSFitting Fitting;
	if (GameMode && FPSPlayer && Spec.ModuleIds.Num() <= MaxModules && UFPSCatalog::Get().ResolveSpec(Spec, Fitting))
	{
		GameMode->EquipLoadout(FPSPlayer, Fitting);
	}
}

void AFPSPlayerController::ServerRequestDeploy_Implementation(AActor* SpawnPoint)
{
	if (AFPSGameMode* GameMode = GetWorld()->GetAuthGameMode<AFPSGameMode>())
	{
		GameMode->RequestDeploy(this, SpawnPoint);
	}
}
