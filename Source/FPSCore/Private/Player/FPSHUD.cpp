#include "Player/FPSHUD.h"
#include "Player/FPSCharacter.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSWeaponComponent.h"
#include "Combat/FPSEquipmentComponent.h"
#include "Deployable/FPSDeployable.h"
#include "Fitting/FPSEquipmentDef.h"
#include "Command/FPSCommandAbilityDef.h"
#include "Command/FPSCommandEffect.h"
#include "Game/FPSObjective.h"
#include "Player/FPSPlayerController.h"
#include "Player/FPSPingSubsystem.h"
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

FLinearColor AFPSHUD::GetObjectiveColour(const AFPSObjective& Objective) const
{
	const AFPSPlayerState* Player = PlayerOwner ? PlayerOwner->GetPlayerState<AFPSPlayerState>() : nullptr;
	if (Objective.IsCaptured())
	{
		return FLinearColor(0.6f, 0.6f, 0.6f);
	}
	if (Objective.GetOwnerTeamId() == AFPSPlayerState::NoTeam || !Player)
	{
		return FLinearColor::Yellow;
	}
	return Objective.GetOwnerTeamId() == Player->GetTeamId() ? FLinearColor(0.3f, 0.7f, 1.f) : FLinearColor(1.f, 0.3f, 0.25f);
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
			const TCHAR* RoleText = MyTeam->GetRole() == EFPSTeamRole::Attacker ? TEXT("  ATTACKING")
				: MyTeam->GetRole() == EFPSTeamRole::Defender ? TEXT("  DEFENDING") : TEXT("");
			DrawText(MyTeam->GetDisplayName().ToString() + RoleText, MyTeam->GetColour(), W * 0.5f - 110.f, 46.f, nullptr, 1.2f);
		}

		// The mode, and the race to the score limit in the modes that have one.
		FString ModeLine = FFPSMatchModes::GetDisplayName(GameState->GetMatchMode()).ToString();
		if (FFPSMatchModes::UsesScore(GameState->GetMatchMode()))
		{
			FString MyScore = TEXT("-");
			FString TheirScore;
			for (const AFPSTeamState* Team : GameState->GetTeams())
			{
				if (Team && Team->GetTeamId() == Player->GetTeamId())
				{
					MyScore = FString::FromInt(Team->GetScore());
				}
				else if (Team)
				{
					TheirScore += (TheirScore.IsEmpty() ? TEXT("") : TEXT(" / ")) + FString::FromInt(Team->GetScore());
				}
			}
			ModeLine += FString::Printf(TEXT("   %s  vs  %s   (first to %d)"), *MyScore, *TheirScore, GameState->GetScoreLimit());
		}
		DrawText(ModeLine, FLinearColor(0.6f, 0.6f, 0.6f), W * 0.5f - 110.f, 68.f, nullptr, 1.1f);

		// Starters and unlimited loadouts cost nothing to lose, so there is no count to show.
		const FFPSLoadout& Loadout = Player->GetLoadout();
		const FString Copies = Loadout.HasCopies() && !Loadout.HasUnlimitedCopies()
			? FString::Printf(TEXT("   Fitting copies %d"), Loadout.Copies) : FString();
		DrawText(FString::Printf(TEXT("K %d   D %d%s"), Player->GetKills(), Player->GetDeaths(), *Copies),
			FLinearColor::White, 30.f, 20.f, nullptr, TextScale);
		DrawText(FString::Printf(TEXT("Fitting: %s"), *Player->GetActiveFittingName().ToString()),
			FLinearColor(0.6f, 0.6f, 0.6f), 30.f, 46.f, nullptr, 1.1f);

		if (GameState->HasMatchEnded())
		{
			const uint8 Winner = GameState->GetWinningTeamId();
			const TCHAR* Result = Winner == AFPSPlayerState::NoTeam ? TEXT("MATCH OVER") : Winner == Player->GetTeamId() ? TEXT("VICTORY") : TEXT("DEFEAT");
			DrawText(Result, FLinearColor::Yellow, W * 0.5f - 90.f, H * 0.35f, nullptr, 2.5f);
		}
	}

	DrawMinimap();

	const AFPSCharacter* Character = Cast<AFPSCharacter>(PlayerOwner->GetPawn());
	if (!Character || Character->IsDead())
	{
		// Only when auto-deploying; otherwise the deploy screen is up and says so itself.
		if (GameState && GameState->IsAutoDeploy() && !GameState->HasMatchEnded())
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

		float Y = H * 0.55f;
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

	// Objectives in play, in their owner's colour: progress while being captured, TAKEN once lost for good.
	for (TActorIterator<AFPSObjective> It(GetWorld()); It; ++It)
	{
		const FVector Screen = Canvas->Project(It->GetActorLocation() + FVector(0., 0., 450.));
		if (!It->IsActive() || Screen.Z <= 0. || Screen.X < 0. || Screen.X > W || Screen.Y < 0. || Screen.Y > H)
		{
			continue;
		}
		const FString Label = It->IsCaptured() ? FString::Printf(TEXT("OBJ %s  TAKEN"), *It->GetObjectiveName())
			: It->GetProgress() > 0.f ? FString::Printf(TEXT("OBJ %s  %.0f%%"), *It->GetObjectiveName(), It->GetProgress() * 100.f)
			: FString::Printf(TEXT("OBJ %s"), *It->GetObjectiveName());
		DrawText(Label, GetObjectiveColour(**It), Screen.X - 40.f, Screen.Y, nullptr, 1.4f);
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

	// Structure markers: friendly blue, enemy red, offline grey. Far ones collapse to a dot
	// unless the player is looking at them, so labels do not pile up.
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

			const bool bNear = FVector::DistSquared(Structure->GetActorLocation(), Character->GetActorLocation()) < FMath::Square(2500.);
			const bool bAimedAt = FMath::Abs(Screen.X - W * 0.5f) < 90.f && FMath::Abs(Screen.Y - H * 0.5f) < 90.f;
			if (!bNear && !bAimedAt)
			{
				DrawRect(Color, Screen.X - 4.f, Screen.Y - 4.f, 8.f, 8.f);
				continue;
			}
			const float Percent = 100.f * Structure->GetIntegrity() / FMath::Max(1.f, Structure->GetMaxIntegrity());
			DrawText(FString::Printf(TEXT("%s  %.0f%%%s"), *Structure->GetShortName(), Percent,
				Structure->IsOperational() ? TEXT("") : TEXT("  OFFLINE")), Color, Screen.X - 70.f, Screen.Y, nullptr, 1.1f);
		}
	}

	// Friendly deployables nearby.
	if (Player)
	{
		for (TActorIterator<AFPSDeployable> It(GetWorld()); It; ++It)
		{
			if (It->GetTeamId() != Player->GetTeamId()
				|| FVector::DistSquared(It->GetActorLocation(), Character->GetActorLocation()) > FMath::Square(3000.))
			{
				continue;
			}
			const FVector Screen = Canvas->Project(It->GetActorLocation() + FVector(0., 0., 60.));
			if (Screen.Z > 0.)
			{
				DrawText(It->GetDisplayName(), FLinearColor(0.3f, 0.7f, 1.f), Screen.X - 30.f, Screen.Y, nullptr, 1.f);
			}
		}
	}

	// Equipment, bottom centre.
	const FFPSEquipmentSlot* Slot = Character->GetEquipment()->GetSelected();
	if (Slot && Slot->Def)
	{
		const bool bTool = Slot->Def->IsRepairTool();
		const FString Label = bTool
			? FString::Printf(TEXT("[F] %s (hold)"), *Slot->Def->DisplayName.ToString())
			: FString::Printf(TEXT("[F] %s  x%d"), *Slot->Def->DisplayName.ToString(), Slot->Charges);
		DrawText(Label, !bTool && Slot->Charges <= 0 ? FLinearColor(0.6f, 0.6f, 0.6f) : FLinearColor::White, W * 0.5f - 90.f, H - 72.f, nullptr, TextScale);
		if (Character->GetEquipment()->GetSlots().Num() > 1)
		{
			DrawText(TEXT("[X] next equipment"), FLinearColor(0.6f, 0.6f, 0.6f), W * 0.5f - 90.f, H - 44.f, nullptr, 1.f);
		}

		// Repair prompt when facing a damaged friendly structure with the tool out.
		if (bTool)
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
	}

	// Crosshair.
	const float CX = W * 0.5f;
	const float CY = H * 0.5f;
	// The gun's own sights take over once they are up.
	if (Character->GetAimAlpha() < 0.5f)
	{
		DrawRect(FLinearColor::White, CX - 8.f, CY - 1.f, 6.f, 2.f);
		DrawRect(FLinearColor::White, CX + 2.f, CY - 1.f, 6.f, 2.f);
		DrawRect(FLinearColor::White, CX - 1.f, CY - 8.f, 2.f, 6.f);
		DrawRect(FLinearColor::White, CX - 1.f, CY + 2.f, 2.f, 6.f);
	}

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
			: FString::Printf(TEXT("%d / %d"), Weapon->GetAmmoInMagazine(), Weapon->GetReserveAmmo());
		DrawText(Ammo, FLinearColor::White, W - 200.f, H - 72.f, nullptr, 2.f);
		DrawText(Def->DisplayName.ToString(), FLinearColor::White, W - 200.f, H - 40.f, nullptr, 1.f);
	}
}

void AFPSHUD::DrawMinimap()
{
	const AFPSPlayerState* Player = PlayerOwner->GetPlayerState<AFPSPlayerState>();
	if (!Player || Player->GetTeamId() == AFPSPlayerState::NoTeam)
	{
		return;
	}

	const float Half = MinimapSize * 0.5f;
	const float CentreX = Canvas->ClipX - Half - 20.f;
	const float CentreY = Half + 80.f;
	const float Scale = Half / MinimapRange;

	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerOwner->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const float YawRadians = FMath::DegreesToRadians(ViewRotation.Yaw);
	const FVector2D Forward(FMath::Cos(YawRadians), FMath::Sin(YawRadians));
	const FVector2D Right(-Forward.Y, Forward.X);

	// World position to minimap pixels. Returns false if it falls outside, unless bClamp pins it to the edge.
	auto ToMap = [&](const FVector& World, bool bClamp, FVector2D& Out)
	{
		const FVector2D Delta(World.X - ViewLocation.X, World.Y - ViewLocation.Y);
		FVector2D Local(FVector2D::DotProduct(Delta, Right) * Scale, -FVector2D::DotProduct(Delta, Forward) * Scale);
		const float Limit = Half - 5.f;
		const bool bInside = FMath::Abs(Local.X) <= Limit && FMath::Abs(Local.Y) <= Limit;
		if (!bInside && !bClamp)
		{
			return false;
		}
		Local.X = FMath::Clamp(Local.X, -Limit, Limit);
		Local.Y = FMath::Clamp(Local.Y, -Limit, Limit);
		Out = FVector2D(CentreX + Local.X, CentreY + Local.Y);
		return true;
	};
	auto Dot = [this](const FVector2D& At, float Size, const FLinearColor& Color)
	{
		DrawRect(Color, At.X - Size * 0.5f, At.Y - Size * 0.5f, Size, Size);
	};

	const FLinearColor Friendly(0.3f, 0.7f, 1.f);
	const FLinearColor Squad(0.3f, 1.f, 0.4f);
	const FLinearColor Enemy(1.f, 0.25f, 0.2f);
	const FLinearColor Offline(0.6f, 0.6f, 0.6f);

	// Frame.
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), CentreX - Half, CentreY - Half, MinimapSize, MinimapSize);
	const FLinearColor Border(1.f, 1.f, 1.f, 0.6f);
	DrawLine(CentreX - Half, CentreY - Half, CentreX + Half, CentreY - Half, Border);
	DrawLine(CentreX - Half, CentreY + Half, CentreX + Half, CentreY + Half, Border);
	DrawLine(CentreX - Half, CentreY - Half, CentreX - Half, CentreY + Half, Border);
	DrawLine(CentreX + Half, CentreY - Half, CentreX + Half, CentreY + Half, Border);
	DrawText(FString::Printf(TEXT("%.0f m"), MinimapRange / 100.f), Border, CentreX - Half + 4.f, CentreY + Half - 16.f, nullptr, 0.9f);

	FVector2D At;

	// Structures: hollow-looking squares, pinned to the edge when out of range so they work as a compass.
	if (const UFPSInfrastructureSubsystem* Structures = GetWorld()->GetSubsystem<UFPSInfrastructureSubsystem>())
	{
		for (const AFPSInfrastructure* Structure : Structures->GetAll())
		{
			if (Structure && ToMap(Structure->GetActorLocation(), true, At))
			{
				const FLinearColor Color = !Structure->IsOperational() ? Offline : Structure->GetTeamId() == Player->GetTeamId() ? Friendly : Enemy;
				Dot(At, 9.f, Color);
				Dot(At, 5.f, FLinearColor(0.f, 0.f, 0.f, 0.8f));
			}
		}
	}

	// Objectives: their letter, always shown.
	for (TActorIterator<AFPSObjective> It(GetWorld()); It; ++It)
	{
		if (It->IsActive() && ToMap(It->GetActorLocation(), true, At))
		{
			DrawText(It->GetObjectiveName(), GetObjectiveColour(**It), At.X - 5.f, At.Y - 8.f, nullptr, 1.2f);
		}
	}

	// Friendly deployables.
	for (TActorIterator<AFPSDeployable> It(GetWorld()); It; ++It)
	{
		if (It->GetTeamId() == Player->GetTeamId() && ToMap(It->GetActorLocation(), false, At))
		{
			Dot(At, 4.f, Friendly);
		}
	}

	// Infantry: squad mates green, other teammates blue, enemies only while revealed by recon or a scanner.
	const APawn* OwnPawn = PlayerOwner->GetPawn();
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		if (*It == OwnPawn || It->IsDead() || !ToMap(It->GetActorLocation(), false, At))
		{
			continue;
		}
		if (It->GetTeamId() == Player->GetTeamId())
		{
			const AFPSPlayerState* Other = It->GetPlayerState<AFPSPlayerState>();
			Dot(At, 6.f, Other && Other->GetSquadIndex() == Player->GetSquadIndex() ? Squad : Friendly);
		}
		else if (AFPSReconSweep::IsRevealed(GetWorld(), Player->GetTeamId(), *It))
		{
			Dot(At, 7.f, Enemy);
		}
	}

	// Enemies who fired recently: a ping where the shot came from, fading out.
	if (UFPSPingSubsystem* Pings = GetWorld()->GetSubsystem<UFPSPingSubsystem>())
	{
		const double Now = GetWorld()->GetTimeSeconds();
		for (const FFPSMapPing& Ping : Pings->GetPings())
		{
			if (Ping.TeamId != Player->GetTeamId() && Ping.Source.Get() != OwnPawn && ToMap(Ping.Location, false, At))
			{
				const float Alpha = 1.f - FMath::Clamp(static_cast<float>((Now - Ping.Time) / UFPSPingSubsystem::PingLifetime), 0.f, 1.f);
				Dot(At, 9.f, FLinearColor(Enemy.R, Enemy.G, Enemy.B, Alpha));
			}
		}
	}

	// The player: a marker with a tick pointing the way they face (always up).
	Dot(FVector2D(CentreX, CentreY), 7.f, FLinearColor::White);
	DrawLine(CentreX, CentreY, CentreX, CentreY - 12.f, FLinearColor::White, 2.f);
}
