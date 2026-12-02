#include "Combat/FPSProjectileSubsystem.h"
#include "Combat/FPSBallistics.h"
#include "Combat/FPSExplosion.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	/** A bullet that has hit nothing in this long has left the map. */
	const float MaxBulletSeconds = 10.f;

	/** Tracer look. Lengths in cm. */
	const float TracerLength = 700.f;
	const float TracerWidth = 2.4f;
	const FLinearColor TracerColor(30.f, 15.f, 3.5f);

	/** A tracer or flash is never drawn thinner than this fraction of its distance from the camera, so it reads at range. */
	const float MinWidthPerDistance = 0.002f;

	/**
	 * The tracer leaves the muzzle and has merged with the bullet's true path, which starts at
	 * the eye, by this distance. Long enough that the shooter sees their own shots streak away
	 * from the gun rather than only a dot under the crosshair.
	 */
	const float TracerBlendDistance = 4000.f;

	const float ImpactSeconds = 0.16f;
	const float ImpactRadius = 10.f;

	/** Marks left where bullets land. Sizes in cm. */
	const float MarkSeconds = 6.f;
	const float MarkFadeSeconds = 0.6f;
	const float MarkScorchRadius = 6.f;
	const float MarkChipRadius = 2.f;
	const int32 MaxMarks = 400;
	const FLinearColor MarkScorchColor(0.015f, 0.014f, 0.013f);
	const FLinearColor MarkChipColor(0.8f, 0.76f, 0.68f);
}

bool UFPSProjectileSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFPSProjectileSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UFPSProjectileSubsystem, STATGROUP_Tickables);
}

void UFPSProjectileSubsystem::FireBullet(const FFPSBulletShot& Shot)
{
	FBullet& Bullet = Bullets.AddDefaulted_GetRef();
	Bullet.Shot = Shot;
	Bullet.Position = Shot.Origin;
	Bullet.bHadInstigator = Shot.Instigator.IsValid();

	// Only the server's bullets hurt.
	if (GetWorld()->GetNetMode() == NM_Client)
	{
		Bullet.Shot.Damage = 0.f;
	}
}

void UFPSProjectileSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	for (int32 Index = Bullets.Num() - 1; Index >= 0; --Index)
	{
		if (!Advance(Bullets[Index], DeltaTime))
		{
			Bullets.RemoveAtSwap(Index, EAllowShrinking::No);
		}
	}

	UpdateRenderer(DeltaTime);
}

bool UFPSProjectileSubsystem::Advance(FBullet& Bullet, float DeltaTime)
{
	const FFPSBulletShot& Shot = Bullet.Shot;
	const FVector From = Bullet.Position;

	Bullet.Age += DeltaTime;
	FVector To = FFPSBallistics::GetPosition(Shot.Origin, Shot.Velocity, Shot.GravityScale, Bullet.Age);

	// Stop exactly at the end of its range.
	float Step = static_cast<float>(FVector::Dist(From, To));
	bool bSpent = Bullet.Age >= MaxBulletSeconds;
	if (Step > 0.f && Bullet.Travelled + Step >= Shot.MaxDistance)
	{
		const float Left = FMath::Max(0.f, Shot.MaxDistance - Bullet.Travelled);
		To = From + (To - From) * (Left / Step);
		Step = Left;
		bSpent = true;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSBulletTrace), /*bTraceComplex*/ true, Shot.Shooter.Get());
	FHitResult Hit;
	if (Step > 0.f && GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params))
	{
		// A bullet whose shooter has left the match hurts nobody: without them there is no telling friend from foe.
		AActor* HitActor = Hit.GetActor();
		if (Shot.Damage > 0.f && HitActor && (!Bullet.bHadInstigator || Shot.Instigator.IsValid()))
		{
			UGameplayStatics::ApplyPointDamage(HitActor, Shot.Damage, (To - From).GetSafeNormal(), Hit, Shot.Instigator.Get(), Shot.Shooter.Get(), nullptr);
		}
		if (GetWorld()->GetNetMode() != NM_DedicatedServer)
		{
			Impacts.Add({ Hit.ImpactPoint, 0.f });

			// A mark stays where it was made, so nothing that walks away gets one.
			if (!HitActor || !HitActor->IsA<APawn>())
			{
				if (Marks.Num() >= MaxMarks)
				{
					Marks.RemoveAt(0, 1, EAllowShrinking::No);
				}
				Marks.Add({ Hit.ImpactPoint, Hit.ImpactNormal, 0.f });
			}
		}
		return false;
	}

	Bullet.Position = To;
	Bullet.Travelled += Step;
	return !bSpent;
}

bool UFPSProjectileSubsystem::EnsureRenderer()
{
	if (Renderer)
	{
		return true;
	}
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || World->bIsTearingDown)
	{
		return false;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.ObjectFlags |= RF_Transient;
	Renderer = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SpawnParameters);
	if (!Renderer)
	{
		return false;
	}

	USceneComponent* Root = NewObject<USceneComponent>(Renderer, TEXT("Root"));
	Renderer->SetRootComponent(Root);
	Root->RegisterComponent();

	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, FFPSEffectAssets::SpherePath);
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, FFPSEffectAssets::GlowMaterialPath);
	auto MakeInstances = [&](const TCHAR* Name, const FLinearColor& Color, float EdgePower = 1.f, int32 SortPriority = 0)
	{
		UInstancedStaticMeshComponent* Instances = NewObject<UInstancedStaticMeshComponent>(Renderer, Name);
		Instances->SetupAttachment(Root);
		Instances->SetStaticMesh(Sphere);
		Instances->SetMaterial(0, Glow);
		Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Instances->SetCastShadow(false);
		Instances->SetCanEverAffectNavigation(false);
		Instances->RegisterComponent();
		if (UMaterialInstanceDynamic* Material = Instances->CreateDynamicMaterialInstance(0))
		{
			Material->SetVectorParameterValue(FFPSEffectAssets::ColorParameter, Color);
			Material->SetScalarParameterValue(FFPSEffectAssets::EdgePowerParameter, EdgePower);
		}
		Instances->SetTranslucentSortPriority(SortPriority);
		return Instances;
	};
	Tracers = MakeInstances(TEXT("Tracers"), TracerColor);
	ImpactFlashes = MakeInstances(TEXT("ImpactFlashes"), TracerColor * 1.5f);

	// Marks are flat discs seen from any angle, so they must not fade towards their outline as the glowing balls do.
	MarkScorches = MakeInstances(TEXT("MarkScorches"), MarkScorchColor, 0.1f, -2);
	MarkChips = MakeInstances(TEXT("MarkChips"), MarkChipColor, 0.1f, -1);
	return true;
}

void UFPSProjectileSubsystem::UpdateRenderer(float DeltaTime)
{
	for (int32 Index = Impacts.Num() - 1; Index >= 0; --Index)
	{
		Impacts[Index].Age += DeltaTime;
		if (Impacts[Index].Age >= ImpactSeconds)
		{
			Impacts.RemoveAtSwap(Index, EAllowShrinking::No);
		}
	}

	// Marks only age: the oldest are at the front.
	int32 Expired = 0;
	for (FMark& Mark : Marks)
	{
		Mark.Age += DeltaTime;
		Expired += Mark.Age >= MarkSeconds ? 1 : 0;
	}
	if (Expired > 0)
	{
		Marks.RemoveAt(0, Expired, EAllowShrinking::No);
	}

	const bool bAnything = Bullets.Num() > 0 || Impacts.Num() > 0 || Marks.Num() > 0;
	if ((!bAnything && !Renderer) || !EnsureRenderer())
	{
		return;
	}

	FVector Camera = FVector::ZeroVector;
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	const bool bHasCamera = Viewer && Viewer->PlayerCameraManager;
	if (bHasCamera)
	{
		Camera = Viewer->PlayerCameraManager->GetCameraLocation();
	}
	auto WidthAt = [&](const FVector& Location, float Width)
	{
		return bHasCamera ? FMath::Max(Width, static_cast<float>(FVector::Dist(Camera, Location)) * MinWidthPerDistance) : Width;
	};

	// The engine sphere is 100 units across, so a scale of 0.01 is one centimetre.
	TArray<FTransform> Transforms;
	Transforms.Reserve(FMath::Max(Bullets.Num(), Impacts.Num()));
	for (const FBullet& Bullet : Bullets)
	{
		// The streak trails behind the bullet, and is never longer than the distance flown.
		const float Length = FMath::Min(TracerLength, Bullet.Travelled);
		if (Length < 1.f)
		{
			continue;
		}

		// Each end is pulled towards the muzzle by how near the gun it still is.
		const FVector Direction = FFPSBallistics::GetVelocity(Bullet.Shot.Velocity, Bullet.Shot.GravityScale, Bullet.Age).GetSafeNormal();
		auto MuzzlePull = [&Bullet](float Distance)
		{
			return Bullet.Shot.TracerOffset * (1.f - FMath::Clamp(Distance / TracerBlendDistance, 0.f, 1.f));
		};
		const FVector Head = Bullet.Position + MuzzlePull(Bullet.Travelled);
		const FVector Tail = Bullet.Position - Direction * Length + MuzzlePull(Bullet.Travelled - Length);
		const FVector Middle = (Head + Tail) * 0.5;
		const float Width = WidthAt(Middle, TracerWidth);
		Transforms.Emplace(FRotationMatrix::MakeFromX(Head - Tail).ToQuat(), Middle, FVector(FVector::Dist(Head, Tail), Width, Width) * 0.01);
	}
	Tracers->ClearInstances();
	if (Transforms.Num() > 0)
	{
		Tracers->AddInstances(Transforms, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true);
	}

	// A flash that swells and is gone.
	Transforms.Reset();
	for (const FImpact& Impact : Impacts)
	{
		const float Radius = WidthAt(Impact.Location, ImpactRadius) * FMath::Sin(UE_PI * Impact.Age / ImpactSeconds);
		Transforms.Emplace(FQuat::Identity, Impact.Location, FVector(FMath::Max(Radius, 0.01f) * 0.02));
	}
	ImpactFlashes->ClearInstances();
	if (Transforms.Num() > 0)
	{
		ImpactFlashes->AddInstances(Transforms, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true);
	}

	// Marks: a thin disc lying on the surface with a chip standing proud of it, so that a mark on
	// the floor still shows from a shallow angle. They are a fixed size in the world, unlike the
	// tracers and flashes, and shrink away at the end of their time.
	TArray<FTransform> Chips;
	Transforms.Reset();
	Chips.Reserve(Marks.Num());
	for (const FMark& Mark : Marks)
	{
		const float Fade = FMath::Clamp((MarkSeconds - Mark.Age) / MarkFadeSeconds, 0.f, 1.f);
		const FQuat Facing = FRotationMatrix::MakeFromZ(Mark.Normal).ToQuat();
		const float Scorch = MarkScorchRadius * Fade * 0.02f;
		const float Chip = MarkChipRadius * Fade * 0.02f;
		Transforms.Emplace(Facing, Mark.Location + Mark.Normal * 0.3, FVector(Scorch, Scorch, 0.004f));
		Chips.Emplace(Facing, Mark.Location, FVector(Chip, Chip, Chip * 0.8f));
	}
	MarkScorches->ClearInstances();
	MarkChips->ClearInstances();
	if (Transforms.Num() > 0)
	{
		MarkScorches->AddInstances(Transforms, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true);
		MarkChips->AddInstances(Chips, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true);
	}
}
