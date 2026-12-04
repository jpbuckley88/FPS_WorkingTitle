#include "Player/FPSHUD.h"
#include "Player/FPSCharacter.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSWeaponComponent.h"
#include "Combat/FPSBallistics.h"
#include "Combat/FPSEquipmentComponent.h"
#include "Combat/FPSGrenadeComponent.h"
#include "Combat/FPSGrenadeRules.h"
#include "Fitting/FPSGrenadeDef.h"
#include "Deployable/FPSDeployable.h"
#include "Economy/FPSEconomy.h"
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
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void AFPSHUD::DrawBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), X, Y, Width, Height);
	DrawRect(Color, X, Y, Width * FMath::Clamp(Fraction, 0.f, 1.f), Height);
}

void AFPSHUD::DrawLabel(const FString& Text, const FLinearColor& Color, float X, float Y, float Scale)
{
	if (!Canvas)
	{
		return;
	}
	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text), GEngine->GetMediumFont(), Color);
	Item.Scale = FVector2D(Scale, Scale);
	Item.bOutlined = true;
	Item.OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.85f * Color.A);
	Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.6f * Color.A), FVector2D(1., 1.));
	Canvas->DrawItem(Item);
}

bool AFPSHUD::IsUnderMinimap(const FVector& Screen) const
{
	// The minimap's corner (see DrawMinimap), with room for a label's width and height.
	return Canvas && Screen.X > Canvas->ClipX - MinimapSize - 20.f - 110.f && Screen.Y < 80.f + MinimapSize + 4.f;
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
		DrawLabel(FString::Printf(TEXT("Reserves  %s  vs  %s"), *Mine, *Theirs), FLinearColor::White, W * 0.5f - 110.f, 20.f, TextScale);
		if (const AFPSTeamState* MyTeam = GameState->GetTeam(Player->GetTeamId()))
		{
			const TCHAR* RoleText = MyTeam->GetRole() == EFPSTeamRole::Attacker ? TEXT("  ATTACKING")
				: MyTeam->GetRole() == EFPSTeamRole::Defender ? TEXT("  DEFENDING") : TEXT("");
			DrawLabel(MyTeam->GetDisplayName().ToString() + RoleText, MyTeam->GetColour(), W * 0.5f - 110.f, 46.f, 1.2f);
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
		DrawLabel(ModeLine, FLinearColor(0.6f, 0.6f, 0.6f), W * 0.5f - 110.f, 68.f, 1.1f);

		DrawLabel(FString::Printf(TEXT("K %d   D %d   %s"), Player->GetKills(), Player->GetDeaths(),
				*FFPSEconomy::FormatAmount(Player->GetMarks()).ToString()),
			FLinearColor::White, 30.f, 20.f, TextScale);
		DrawLabel(FString::Printf(TEXT("Fitting: %s"), *Player->GetActiveFittingName().ToString()),
			FLinearColor(0.6f, 0.6f, 0.6f), 30.f, 46.f, 1.1f);

		if (GameState->HasMatchEnded())
		{
			const uint8 Winner = GameState->GetWinningTeamId();
			const TCHAR* Result = Winner == AFPSPlayerState::NoTeam ? TEXT("MATCH OVER") : Winner == Player->GetTeamId() ? TEXT("VICTORY") : TEXT("DEFEAT");
			DrawLabel(Result, FLinearColor::Yellow, W * 0.5f - 90.f, H * 0.35f, 2.5f);
		}
	}

	DrawMinimap();

	const AFPSCharacter* Character = Cast<AFPSCharacter>(PlayerOwner->GetPawn());
	if (!Character || Character->IsDead())
	{
		// Only when auto-deploying; otherwise the deploy screen is up and says so itself.
		if (GameState && GameState->IsAutoDeploy() && !GameState->HasMatchEnded())
		{
			DrawLabel(TEXT("Awaiting redeployment"), FLinearColor::White, W * 0.5f - 120.f, H * 0.5f, TextScale);
		}
		return;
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
		DrawLabel(Label, GetObjectiveColour(**It), Screen.X - 40.f, Screen.Y, 1.4f);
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

	// Callouts: a squad mate's marker in its type's colour, pinned to the screen edge when out
	// of view, and enemies in a red box that follows a marked target.
	if (AFPSPlayerController* Controller = Cast<AFPSPlayerController>(PlayerOwner))
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		PlayerOwner->GetPlayerViewPoint(ViewLocation, ViewRotation);
		const float Margin = 40.f;

		for (const FFPSCallout& Callout : Controller->GetCallouts())
		{
			const bool bEnemy = Callout.Type == EFPSCalloutType::Enemy;
			const FVector World = Callout.GetCurrentLocation() + FVector(0., 0., bEnemy ? 110. : 30.);
			const FLinearColor Color = GetCalloutColour(Callout.Type);
			const FString Distance = FString::Printf(TEXT("%.0f m"), FVector::Dist(World, Character->GetActorLocation()) / 100.);
			// A plain place and a marked enemy need no words; the rest say what they are.
			const FString Range = Callout.Type == EFPSCalloutType::Location || Callout.bTracksTarget ? Distance
				: FString::Printf(TEXT("%s  %s"), *FFPSCalloutRules::GetDisplayName(Callout.Type).ToString().ToUpper(), *Distance);

			FVector Screen = Canvas->Project(World);
			const bool bInView = Screen.Z > 0. && Screen.X >= Margin && Screen.X <= W - Margin && Screen.Y >= Margin && Screen.Y <= H - Margin;
			if (!bInView)
			{
				if (Callout.bTracksTarget)
				{
					continue;
				}
				// Towards it from the centre of the screen, out to the margin.
				const FVector Local = ViewRotation.UnrotateVector(World - ViewLocation);
				FVector2D Direction(Local.Y, -Local.Z);
				if (!Direction.Normalize())
				{
					Direction = FVector2D(0., 1.);
				}
				const double Reach = FMath::Min(
					(W * 0.5 - Margin) / FMath::Max(FMath::Abs(Direction.X), UE_KINDA_SMALL_NUMBER),
					(H * 0.5 - Margin) / FMath::Max(FMath::Abs(Direction.Y), UE_KINDA_SMALL_NUMBER));
				Screen.X = W * 0.5 + Direction.X * Reach;
				Screen.Y = H * 0.5 + Direction.Y * Reach;
			}

			const float X = static_cast<float>(Screen.X);
			const float Y = static_cast<float>(Screen.Y);
			if (bEnemy)
			{
				const float Box = 9.f;
				DrawRect(Color, X - Box, Y - Box, Box * 2.f, 2.f);
				DrawRect(Color, X - Box, Y + Box - 2.f, Box * 2.f, 2.f);
				DrawRect(Color, X - Box, Y - Box, 2.f, Box * 2.f);
				DrawRect(Color, X + Box - 2.f, Y - Box, 2.f, Box * 2.f);
				DrawLabel(Range, Color, X - 16.f, Y - Box - 18.f, 1.f);
			}
			else
			{
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 7.f, Y - 7.f, 14.f, 14.f);
				DrawRect(Color, X - 5.f, Y - 5.f, 10.f, 10.f);
				DrawLabel(Range, Color, X - 16.f, Y + 9.f, 1.f);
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
			if (Screen.Z <= 0. || Screen.X < 0. || Screen.X > W || Screen.Y < 0. || Screen.Y > H || IsUnderMinimap(Screen))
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
			DrawLabel(FString::Printf(TEXT("%s  %.0f%%%s"), *Structure->GetShortName(), Percent,
				Structure->IsOperational() ? TEXT("") : TEXT("  OFFLINE")), Color, Screen.X - 70.f, Screen.Y, 1.1f);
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
				DrawLabel(It->GetDisplayName(), FLinearColor(0.3f, 0.7f, 1.f), Screen.X - 30.f, Screen.Y, 1.f);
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
		DrawLabel(Label, !bTool && Slot->Charges <= 0 ? FLinearColor(0.6f, 0.6f, 0.6f) : FLinearColor::White, W * 0.5f - 90.f, H - 72.f, TextScale);
		if (Character->GetEquipment()->GetSlots().Num() > 1)
		{
			DrawLabel(TEXT("[X] next equipment"), FLinearColor(0.6f, 0.6f, 0.6f), W * 0.5f - 90.f, H - 44.f, 1.f);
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
					DrawLabel(TEXT("Hold [F] to repair"), FLinearColor::White, W * 0.5f - 90.f, H * 0.6f, TextScale);
				}
			}
		}
	}

	DrawGrenade(*Character);
	DrawCalloutWheel();
	DrawCommandWheel();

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
	else if (Character->IsAiming())
	{
		// The sight's aiming dot. The sights are lined up on the centre of the screen, so that is
		// where it is; it fades in as they settle.
		const float Alpha = FMath::Clamp((Character->GetAimAlpha() - 0.5f) * 2.f, 0.f, 1.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * Alpha), CX - 2.5f, CY - 2.5f, 5.f, 5.f);
		DrawRect(FLinearColor(1.f, 0.12f, 0.08f, Alpha), CX - 1.5f, CY - 1.5f, 3.f, 3.f);
	}

	// Shield over armour, bottom left.
	const FFPSVitals& Vitals = Character->GetHealth()->GetVitals();
	const float BarW = 260.f;
	DrawBar(30.f, H - 70.f, BarW, 14.f, Vitals.MaxShield > 0.f ? Vitals.Shield / Vitals.MaxShield : 0.f, FLinearColor(0.2f, 0.6f, 1.f));
	DrawBar(30.f, H - 50.f, BarW, 14.f, Vitals.MaxArmor > 0.f ? Vitals.Armor / Vitals.MaxArmor : 0.f, FLinearColor(0.9f, 0.6f, 0.15f));
	DrawLabel(FString::Printf(TEXT("%.0f / %.0f"), Vitals.Shield, Vitals.Armor), FLinearColor::White, 40.f + BarW, H - 72.f, TextScale);

	// Ammo, bottom right.
	const UFPSWeaponComponent* Weapon = Character->GetWeaponComponent();
	if (const UFPSWeaponDef* Def = Weapon->GetWeapon())
	{
		const FString Ammo = Weapon->IsReloading()
			? FString(TEXT("Reloading"))
			: FString::Printf(TEXT("%d / %d"), Weapon->GetAmmoInMagazine(), Weapon->GetReserveAmmo());
		DrawLabel(Ammo, FLinearColor::White, W - 200.f, H - 72.f, 2.f);
		DrawLabel(Def->DisplayName.ToString(), FLinearColor::White, W - 200.f, H - 40.f, 1.f);
	}
}

void AFPSHUD::DrawGrenade(const AFPSCharacter& Character)
{
	const UFPSGrenadeComponent* Grenades = Character.GetGrenades();
	const UFPSGrenadeDef* Def = Grenades ? Grenades->GetGrenade() : nullptr;
	if (!Def)
	{
		return;
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;

	// Above the equipment, bottom centre. The one in the hand is still carried until it leaves it.
	const bool bCooking = Grenades->IsCooking();
	const FString Label = bCooking
		? FString::Printf(TEXT("[G] %s  x%d  (let go to throw)"), *Def->DisplayName.ToString(), Grenades->GetCount())
		: FString::Printf(TEXT("[G] %s  x%d"), *Def->DisplayName.ToString(), Grenades->GetCount());
	DrawLabel(Label, Grenades->GetCount() > 0 ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f), W * 0.5f - 90.f, H - 100.f, 1.5f);
	if (!bCooking)
	{
		return;
	}

	// The fuse, under the crosshair: it empties as the grenade cooks and reddens as it runs out.
	const float FuseLeft = Grenades->GetFuseLeft();
	const float Fraction = Def->FuseSeconds > 0.f ? FMath::Clamp(FuseLeft / Def->FuseSeconds, 0.f, 1.f) : 0.f;
	const FLinearColor FuseColor = FMath::Lerp(FLinearColor(1.f, 0.15f, 0.1f), FLinearColor(1.f, 0.85f, 0.2f), Fraction);
	DrawBar(W * 0.5f - 70.f, H * 0.5f + 46.f, 140.f, 8.f, Fraction, FuseColor);
	DrawLabel(FString::Printf(TEXT("%.1f"), FuseLeft), FuseColor, W * 0.5f + 78.f, H * 0.5f + 38.f, 1.2f);

	// The arc, from the same hand and view the server will throw from.
	const FVector Eye = Character.GetPawnViewLocation();
	const FRotator View = Character.GetBaseAimRotation();
	const FVector Origin = FFPSGrenadeRules::GetHandLocation(Eye, View);
	const FVector Velocity = FFPSGrenadeRules::GetThrowVelocity(Def->Flight, View, Character.GetVelocity());

	const FLinearColor ArcColor(1.f, 0.85f, 0.2f, 0.9f);
	const double Step = 0.04;
	const int32 MaxSteps = 100;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSGrenadeArc), /*bTraceComplex*/ true, &Character);
	FVector Previous = Origin;
	for (int32 Index = 1; Index <= MaxSteps; ++Index)
	{
		FVector Next = FFPSBallistics::GetPosition(Origin, Velocity, Def->Flight.GravityScale, Step * Index);
		FHitResult Hit;
		const bool bLands = GetWorld()->LineTraceSingleByChannel(Hit, Previous, Next, ECC_Visibility, Params);
		if (bLands)
		{
			Next = Hit.ImpactPoint;
		}

		// Dashed: every other piece, so the arc does not hide what it crosses.
		const FVector From = Canvas->Project(Previous);
		const FVector To = Canvas->Project(Next);
		if (From.Z > 0. && To.Z > 0. && (Index % 2 == 1 || bLands))
		{
			DrawLine(static_cast<float>(From.X), static_cast<float>(From.Y), static_cast<float>(To.X), static_cast<float>(To.Y), ArcColor, 2.f);
		}
		if (bLands)
		{
			if (To.Z > 0.)
			{
				const float X = static_cast<float>(To.X);
				const float Y = static_cast<float>(To.Y);
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 6.f, Y - 6.f, 12.f, 12.f);
				DrawRect(ArcColor, X - 4.f, Y - 4.f, 8.f, 8.f);
			}
			break;
		}
		Previous = Next;
	}
}

FLinearColor AFPSHUD::GetCalloutColour(EFPSCalloutType Type)
{
	switch (Type)
	{
	case EFPSCalloutType::Enemy: return FLinearColor(1.f, 0.2f, 0.2f);
	case EFPSCalloutType::Attack: return FLinearColor(1.f, 0.55f, 0.1f);
	case EFPSCalloutType::Defend: return FLinearColor(0.3f, 0.7f, 1.f);
	case EFPSCalloutType::NeedAmmo:
	case EFPSCalloutType::NeedRepair: return FLinearColor(1.f, 0.9f, 0.2f);
	default: return FLinearColor(0.3f, 1.f, 0.4f);
	}
}

void AFPSHUD::DrawCalloutWheel()
{
	const AFPSPlayerController* Controller = Cast<AFPSPlayerController>(PlayerOwner);
	if (!Controller || !Controller->IsCalloutWheelOpen())
	{
		return;
	}

	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;
	const float Ring = static_cast<float>(FFPSCalloutWheel::CursorRadius);

	// The options in a ring, the one under the cursor lit in its marker's colour.
	const FVector2D Cursor = Controller->GetCalloutWheelCursor();
	const int32 Selection = FFPSCalloutWheel::GetSelection(Cursor);
	DrawWheelBase(Cursor, Ring + 100.f, Selection == INDEX_NONE);
	const TConstArrayView<EFPSCalloutType> Options = FFPSCalloutWheel::GetOptions();
	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		const bool bSelected = Index == Selection;
		const FString Label = FFPSCalloutRules::GetDisplayName(Options[Index]).ToString();
		const float Scale = bSelected ? 1.5f : 1.2f;
		float LabelW = 0.f;
		float LabelH = 0.f;
		GetTextSize(Label, LabelW, LabelH, nullptr, Scale);

		const FVector2D At = FVector2D(CX, CY) + FFPSCalloutWheel::GetDirection(Index) * Ring;
		const FLinearColor Color = GetCalloutColour(Options[Index]);
		DrawLabel(Label, bSelected ? Color : FLinearColor(0.7f, 0.7f, 0.7f),
			static_cast<float>(At.X) - LabelW * 0.5f, static_cast<float>(At.Y) - LabelH * 0.5f, Scale);
		if (bSelected)
		{
			DrawRect(Color, static_cast<float>(At.X) - LabelW * 0.5f, static_cast<float>(At.Y) + LabelH * 0.5f + 2.f, LabelW, 2.f);
		}
	}
}

void AFPSHUD::DrawWheelBase(const FVector2D& Cursor, float Radius, bool bNothingSelected)
{
	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;

	// A dark disc with a pale rim, so the labels read over whatever is behind.
	FCanvasNGonItem Disc(FVector2D(CX, CY), FVector2D(Radius, Radius), 48, FLinearColor(0.f, 0.f, 0.f, 0.5f));
	Disc.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Disc);
	constexpr int32 RimSegments = 48;
	const FLinearColor Rim(1.f, 1.f, 1.f, 0.35f);
	for (int32 Segment = 0; Segment < RimSegments; ++Segment)
	{
		const float From = UE_TWO_PI * Segment / RimSegments;
		const float To = UE_TWO_PI * (Segment + 1) / RimSegments;
		DrawLine(CX + FMath::Cos(From) * Radius, CY + FMath::Sin(From) * Radius, CX + FMath::Cos(To) * Radius, CY + FMath::Sin(To) * Radius, Rim, 1.5f);
	}

	// The cursor, on a line from the centre.
	const float X = CX + static_cast<float>(Cursor.X);
	const float Y = CY + static_cast<float>(Cursor.Y);
	DrawLine(CX, CY, X, Y, FLinearColor(1.f, 1.f, 1.f, 0.5f));
	DrawRect(FLinearColor::White, X - 3.f, Y - 3.f, 6.f, 6.f);
	if (bNothingSelected)
	{
		DrawLabel(TEXT("release to cancel"), FLinearColor(0.7f, 0.7f, 0.7f), CX - 52.f, CY + 14.f, 1.f);
	}
}

void AFPSHUD::DrawCommandWheel()
{
	const AFPSPlayerController* Controller = Cast<AFPSPlayerController>(PlayerOwner);
	const AFPSPlayerState* Player = PlayerOwner->GetPlayerState<AFPSPlayerState>();
	const AFPSGameState* GameState = GetWorld()->GetGameState<AFPSGameState>();
	const AFPSTeamState* Team = GameState && Player ? GameState->GetTeam(Player->GetTeamId()) : nullptr;
	if (!Controller || !Controller->IsCommandWheelOpen() || !Team)
	{
		return;
	}

	TArray<const UFPSCommandAbilityDef*> Abilities;
	Controller->GetAvailableCommandAbilities(Abilities);

	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;
	const float Ring = static_cast<float>(FFPSWheel::CursorRadius) + 20.f;
	const FVector2D Cursor = Controller->GetCommandWheelCursor();
	const int32 Selection = FFPSWheel::GetSelection(Cursor, Abilities.Num());
	DrawWheelBase(Cursor, Ring + 120.f, Selection == INDEX_NONE);

	// Each ability with what state it is in beneath; the one under the cursor is the one letting go will use.
	const FLinearColor Grey(0.7f, 0.7f, 0.7f);
	for (int32 Index = 0; Index < Abilities.Num(); ++Index)
	{
		const UFPSCommandAbilityDef* Ability = Abilities[Index];
		FString Status;
		bool bReady = false;
		switch (Team->GetCommandAbilityStatus(Player, Ability))
		{
		case EFPSCommandAbilityStatus::Ready:
			Status = TEXT("READY");
			bReady = true;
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

		const bool bSelected = Index == Selection;
		const FString Name = Ability->DisplayName.ToString();
		const float NameScale = bSelected ? 1.5f : 1.2f;
		float NameW = 0.f;
		float NameH = 0.f;
		float StatusW = 0.f;
		float StatusH = 0.f;
		GetTextSize(Name, NameW, NameH, nullptr, NameScale);
		GetTextSize(Status, StatusW, StatusH, nullptr, 1.f);

		const FVector2D At = FVector2D(CX, CY) + FFPSWheel::GetDirection(Index, Abilities.Num()) * Ring;
		const float X = static_cast<float>(At.X);
		const float Y = static_cast<float>(At.Y);
		const FLinearColor StatusColor = bReady ? FLinearColor::Green : Grey;
		DrawLabel(Name, bSelected ? (bReady ? FLinearColor::White : FLinearColor(1.f, 0.55f, 0.1f)) : Grey, X - NameW * 0.5f, Y - NameH, NameScale);
		DrawLabel(Status, StatusColor, X - StatusW * 0.5f, Y + 2.f, 1.f);
		if (bSelected)
		{
			DrawRect(StatusColor, X - NameW * 0.5f, Y + StatusH + 5.f, NameW, 2.f);
		}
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
	// Nearly opaque: anything in the world seen through it reads as a blip.
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.85f), CentreX - Half, CentreY - Half, MinimapSize, MinimapSize);
	const FLinearColor Border(1.f, 1.f, 1.f, 0.6f);
	DrawLine(CentreX - Half, CentreY - Half, CentreX + Half, CentreY - Half, Border);
	DrawLine(CentreX - Half, CentreY + Half, CentreX + Half, CentreY + Half, Border);
	DrawLine(CentreX - Half, CentreY - Half, CentreX - Half, CentreY + Half, Border);
	DrawLine(CentreX + Half, CentreY - Half, CentreX + Half, CentreY + Half, Border);
	DrawLabel(FString::Printf(TEXT("%.0f m"), MinimapRange / 100.f), Border, CentreX - Half + 4.f, CentreY + Half - 16.f, 0.9f);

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
			DrawLabel(It->GetObjectiveName(), GetObjectiveColour(**It), At.X - 5.f, At.Y - 8.f, 1.2f);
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

	// Callouts: a cross in the marker's colour, pinned to the edge when out of range, and a dot on each marked enemy.
	if (AFPSPlayerController* Controller = Cast<AFPSPlayerController>(PlayerOwner))
	{
		for (const FFPSCallout& Callout : Controller->GetCallouts())
		{
			if (!ToMap(Callout.GetCurrentLocation(), !Callout.bTracksTarget, At))
			{
				continue;
			}
			if (Callout.bTracksTarget)
			{
				Dot(At, 7.f, Enemy);
			}
			else
			{
				const FLinearColor Color = GetCalloutColour(Callout.Type);
				DrawLine(At.X - 5.f, At.Y - 5.f, At.X + 5.f, At.Y + 5.f, Color, 2.f);
				DrawLine(At.X - 5.f, At.Y + 5.f, At.X + 5.f, At.Y - 5.f, Color, 2.f);
			}
		}
	}

	// The player: a marker with a tick pointing the way they face (always up).
	Dot(FVector2D(CentreX, CentreY), 7.f, FLinearColor::White);
	DrawLine(CentreX, CentreY, CentreX, CentreY - 12.f, FLinearColor::White, 2.f);
}
