#include "Player/FPSHUD.h"
#include "Player/FPSCharacter.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSWeaponComponent.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Command/FPSCommandEffect.h"
#include "Game/FPSObjective.h"
#include "Player/FPSPlayerController.h"
#include "EngineUtils.h"
#include "Fitting/FPSWeaponDef.h"
#include "Game/FPSGameState.h"
#include "Game/FPSPlayerState.h"
#include "Game/FPSTeamState.h"
#include "Infrastructure/FPSInfrastructure.h"
#include "Infrastructure/FPSInfrastructureSubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void AFPSHUD::DrawBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), X, Y, Width, Height);
	DrawRect(Color, X, Y, Width * FMath::Clamp(Fraction, 0.f, 1.f), Height);
}

void AFPSHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas || !PlayerOwner)
	{
		return;
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float TextScale = 1.5f;
	const AFPSPlayerState* Player = PlayerOwner->GetPlayerState<AFPSPlayerState>();
	const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();

	// Reserves, own team first.
	if (GameState && Player)
	{
		FString Mine = TEXT("-");
		FString Theirs;
		for (const AFPSTeamState* Team : GameState->GetTeams())
		{
			if (!Team)
			{
				continue;
			}
			if (Team->GetTeamId() == Player->GetTeamId())
			{
				Mine = FString::FromInt(Team->GetReserves());
			}
			else
			{
				Theirs += (Theirs.IsEmpty() ? TEXT("") : TEXT(" / ")) + FString::FromInt(Team->GetReserves());
			}
		}
		DrawText(FString::Printf(TEXT("Reserves  %s  vs  %s"), *Mine, *Theirs), FLinearColor::White, W * 0.5f - 110.f, 20.f, nullptr, TextScale);
		if (const AFPSTeamState* MyTeam = GameState->GetTeam(Player->GetTeamId()))
		{
			if (MyTeam->GetRole() != EFPSTeamRole::None)
			{
				DrawText(MyTeam->GetRole() == EFPSTeamRole::Attacker ? TEXT("ATTACKING") : TEXT("DEFENDING"),
					FLinearColor::White, W * 0.5f - 50.f, 46.f, nullptr, 1.2f);
			}
		}
		DrawText(FString::Printf(TEXT("K %d   D %d   Fitting copies %d"), Player->GetKills(), Player->GetDeaths(), Player->GetLoadout().Copies),
			FLinearColor::White, 30.f, 20.f, nullptr, TextScale);

		if (GameState->HasMatchEnded())
		{
			const uint8 Winner = GameState->GetWinningTeamId();
			const TCHAR* Result = Winner == AFPSPlayerState::NoTeam ? TEXT("MATCH OVER") : Winner == Player->GetTeamId() ? TEXT("VICTORY") : TEXT("DEFEAT");
			DrawText(Result, FLinearColor::Yellow, W * 0.5f - 90.f, H * 0.35f, nullptr, 2.5f);
		}
	}

	const AFPSCharacter* Character = Cast<AFPSCharacter>(PlayerOwner->GetPawn());
	if (!Character || Character->IsDead())
	{
		if (!GameState || !GameState->HasMatchEnded())
		{
			DrawText(TEXT("Awaiting redeployment"), FLinearColor::White, W * 0.5f - 120.f, H * 0.5f, nullptr, TextScale);
		}
		return;
	}

	// Command abilities this player can use, right edge. [E] cycles the selection, [Q] uses it.
	if (const AFPSPlayerController* Controller = Cast<AFPSPlayerController>(PlayerOwner))
	{
		const AFPSTeamState* Team = GameState && Player ? GameState->GetTeam(Player->GetTeamId()) : nullptr;
		TArray<const UFPSCommandAbilityDef*> Abilities;
		Controller->GetAvailableCommandAbilities(Abilities);
		const UFPSCommandAbilityDef* Selected = Controller->GetSelectedCommandAbility();

		float Y = H * 0.4f;
		if (Team && Abilities.Num() > 0)
		{
			DrawText(TEXT("[E] next   [Q] use"), FLinearColor(0.6f, 0.6f, 0.6f), W - 440.f, Y - 26.f, nullptr, 1.1f);
		}
		for (const UFPSCommandAbilityDef* Ability : Abilities)
		{
			FString Status;
			FLinearColor Color = FLinearColor(0.6f, 0.6f, 0.6f);
			switch (Team->GetCommandAbilityStatus(Player, Ability))
			{
			case EFPSCommandAbilityStatus::Ready:
				Status = TEXT("READY");
				Color = FLinearColor::Green;
				break;
			case EFPSCommandAbilityStatus::OnCooldown:
				Status = FString::Printf(TEXT("%.0fs"), FMath::CeilToFloat(Team->GetCommandCooldownRemaining(Player, Ability)));
				break;
			case EFPSCommandAbilityStatus::MissingInfrastructure:
				Status = FString::Printf(TEXT("needs %s"), *Ability->RequiredInfrastructure.GetTagName().ToString().Replace(TEXT("Infrastructure."), TEXT("")));
				break;
			case EFPSCommandAbilityStatus::Blocked:
				Status = FString::Printf(TEXT("blocked by enemy %s"), *Ability->BlockedByEnemyInfrastructure.GetTagName().ToString().Replace(TEXT("Infrastructure."), TEXT("")));
				break;
			case EFPSCommandAbilityStatus::Jammed:
				Status = TEXT("JAMMED");
				break;
			default:
				break;
			}
			DrawText(FString::Printf(TEXT("%s %s: %s"), Ability == Selected ? TEXT(">") : TEXT("  "), *Ability->DisplayName.ToString(), *Status),
				Color, W - 440.f, Y, nullptr, 1.3f);
			Y += 24.f;
		}
	}

	// Objectives: progress while being captured, TAKEN once lost.
	for (TActorIterator<AFPSObjective> It(GetWorld()); It; ++It)
	{
		const FVector Screen = Canvas->Project(It->GetActorLocation() + FVector(0., 0., 450.));
		if (Screen.Z <= 0. || Screen.X < 0. || Screen.X > W || Screen.Y < 0. || Screen.Y > H)
		{
			continue;
		}
		const FString Label = It->IsCaptured() ? FString::Printf(TEXT("OBJ %s  TAKEN"), *It->GetObjectiveName())
			: It->GetProgress() > 0.f ? FString::Printf(TEXT("OBJ %s  %.0f%%"), *It->GetObjectiveName(), It->GetProgress() * 100.f)
			: FString::Printf(TEXT("OBJ %s"), *It->GetObjectiveName());
		DrawText(Label, It->IsCaptured() ? FLinearColor(0.6f, 0.6f, 0.6f) : FLinearColor::Yellow, Screen.X - 40.f, Screen.Y, nullptr, 1.4f);
	}

	// Enemies revealed by a friendly recon sweep.
	if (Player)
	{
		for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
		{
			if (AFPSReconSweep::IsRevealed(GetWorld(), Player->GetTeamId(), *It))
			{
				const FVector Screen = Canvas->Project(It->GetActorLocation() + FVector(0., 0., 110.));
				if (Screen.Z > 0.)
				{
					DrawRect(FLinearColor(1.f, 0.2f, 0.2f), Screen.X - 5.f, Screen.Y - 5.f, 10.f, 10.f);
				}
			}
		}
	}

	// Structure markers: friendly blue, enemy red, offline grey.
	if (const UFPSInfrastructureSubsystem* Structures = GetWorld()->GetSubsystem<UFPSInfrastructureSubsystem>())
	{
		for (const AFPSInfrastructure* Structure : Structures->GetAll())
		{
			if (!Structure)
			{
				continue;
			}
			const FVector Screen = Canvas->Project(Structure->GetActorLocation() + FVector(0., 0., 250.));
			if (Screen.Z <= 0. || Screen.X < 0. || Screen.X > W || Screen.Y < 0. || Screen.Y > H)
			{
				continue;
			}
			const bool bFriendly = Player && Structure->GetTeamId() == Player->GetTeamId();
			const FLinearColor Color = !Structure->IsOperational() ? FLinearColor(0.6f, 0.6f, 0.6f)
				: bFriendly ? FLinearColor(0.3f, 0.7f, 1.f) : FLinearColor(1.f, 0.3f, 0.25f);
			const float Percent = 100.f * Structure->GetIntegrity() / FMath::Max(1.f, Structure->GetMaxIntegrity());
			DrawText(FString::Printf(TEXT("%s  %.0f%%%s"), *Structure->GetShortName(), Percent,
				Structure->IsOperational() ? TEXT("") : TEXT("  OFFLINE")), Color, Screen.X - 70.f, Screen.Y, nullptr, 1.1f);
		}
	}

	// Repair prompt when facing a damaged friendly structure.
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PlayerOwner->GetPlayerViewPoint(ViewLocation, ViewRotation);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSHUDTrace), false, Character);
		if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * 400., ECC_Visibility, Params))
		{
			const AFPSInfrastructure* Structure = Cast<AFPSInfrastructure>(Hit.GetActor());
			if (Structure && Player && Structure->GetTeamId() == Player->GetTeamId() && Structure->GetIntegrity() < Structure->GetMaxIntegrity())
			{
				DrawText(TEXT("Hold [F] to repair"), FLinearColor::White, W * 0.5f - 90.f, H * 0.6f, nullptr, TextScale);
			}
		}
	}

	// Crosshair.
	const float CX = W * 0.5f;
	const float CY = H * 0.5f;
	DrawRect(FLinearColor::White, CX - 8.f, CY - 1.f, 6.f, 2.f);
	DrawRect(FLinearColor::White, CX + 2.f, CY - 1.f, 6.f, 2.f);
	DrawRect(FLinearColor::White, CX - 1.f, CY - 8.f, 2.f, 6.f);
	DrawRect(FLinearColor::White, CX - 1.f, CY + 2.f, 2.f, 6.f);

	// Shield over armour, bottom left.
	const FFPSVitals& Vitals = Character->GetHealth()->GetVitals();
	const float BarW = 260.f;
	DrawBar(30.f, H - 70.f, BarW, 14.f, Vitals.MaxShield > 0.f ? Vitals.Shield / Vitals.MaxShield : 0.f, FLinearColor(0.2f, 0.6f, 1.f));
	DrawBar(30.f, H - 50.f, BarW, 14.f, Vitals.MaxArmor > 0.f ? Vitals.Armor / Vitals.MaxArmor : 0.f, FLinearColor(0.9f, 0.6f, 0.15f));
	DrawText(FString::Printf(TEXT("%.0f / %.0f"), Vitals.Shield, Vitals.Armor), FLinearColor::White, 40.f + BarW, H - 72.f, nullptr, TextScale);

	// Ammo, bottom right.
	const UFPSWeaponComponent* Weapon = Character->GetWeaponComponent();
	if (const UFPSWeaponDef* Def = Weapon->GetWeapon())
	{
		const FString Ammo = Weapon->IsReloading()
			? FString(TEXT("Reloading"))
			: FString::Printf(TEXT("%d / %d"), Weapon->GetAmmoInMagazine(), Def->MagazineSize);
		DrawText(Ammo, FLinearColor::White, W - 200.f, H - 72.f, nullptr, 2.f);
		DrawText(Def->DisplayName.ToString(), FLinearColor::White, W - 200.f, H - 40.f, nullptr, 1.f);
	}
}
