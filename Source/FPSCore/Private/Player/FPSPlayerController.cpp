#include "Player/FPSPlayerController.h"
#include "Player/FPSCharacter.h"
#include "Player/FPSCharacterMovementComponent.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Fitting/FPSProfileSave.h"
#include "Game/FPSGameMode.h"
#include "Game/FPSGameState.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSTeamState.h"
#include "UI/FPSMenuSubsystem.h"
#include "Engine/World.h"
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
	NextCommandAction = MakeAction(TEXT("IA_NextCommand"), EInputActionValueType::Boolean);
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
	Context->MapKey(NextCommandAction, EKeys::E);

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
		Input->BindAction(NextCommandAction, ETriggerEvent::Started, this, &AFPSPlayerController::NextCommandPressed);
		Input->BindAction(EquipmentAction, ETriggerEvent::Started, this, &AFPSPlayerController::EquipmentPressed);
		Input->BindAction(EquipmentAction, ETriggerEvent::Completed, this, &AFPSPlayerController::EquipmentReleased);
		Input->BindAction(EquipmentAction, ETriggerEvent::Canceled, this, &AFPSPlayerController::EquipmentReleased);
		Input->BindAction(NextEquipmentAction, ETriggerEvent::Started, this, &AFPSPlayerController::NextEquipmentPressed);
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

const UFPSCommandAbilityDef* AFPSPlayerController::GetSelectedCommandAbility() const
{
	TArray<const UFPSCommandAbilityDef*> Abilities;
	GetAvailableCommandAbilities(Abilities);
	return Abilities.Num() > 0 ? Abilities[SelectedCommandIndex % Abilities.Num()] : nullptr;
}

void AFPSPlayerController::NextCommandPressed()
{
	TArray<const UFPSCommandAbilityDef*> Abilities;
	GetAvailableCommandAbilities(Abilities);
	SelectedCommandIndex = Abilities.Num() > 0 ? (SelectedCommandIndex + 1) % Abilities.Num() : 0;
}

void AFPSPlayerController::CommandPressed()
{
	// Uses the selected ability, aimed where the player is looking.
	const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();
	const AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>();
	const AFPSTeamState* Team = GameState && FPSPlayer ? GameState->GetTeam(FPSPlayer->GetTeamId()) : nullptr;
	const UFPSCommandAbilityDef* Ability = GetSelectedCommandAbility();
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

void AFPSPlayerController::MenuPressed()
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (UFPSMenuSubsystem* Menu = LocalPlayer ? LocalPlayer->GetSubsystem<UFPSMenuSubsystem>() : nullptr)
	{
		// Let go of everything held: the releases will not reach the game.
		FireReleased();
		AimReleased();
		EquipmentReleased();
		SprintReleased();
		CrouchReleased();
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
	if (AFPSPlayerState* FPSPlayer = GetPlayerState<AFPSPlayerState>())
	{
		FPSPlayer->LoadWallet(Balance);
	}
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
