#include "Combat/FPSShell.h"
#include "Combat/FPSBallistics.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

AFPSShell::AFPSShell()
{
	bReplicates = true;
	// Shells are few, and are seen (and heard coming) from across the map.
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	auto MakePart = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(RootComponent);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		return Part;
	};
	Body = MakePart(TEXT("Body"));
	Trail = MakePart(TEXT("Trail"));
	Trail->SetCastShadow(false);
}

void AFPSShell::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFPSShell, LaunchOrigin, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AFPSShell, LaunchVelocity, COND_InitialOnly);
}

AFPSShell* AFPSShell::Launch(UWorld* World, TSubclassOf<AFPSShell> ShellClass, const FVector& Origin, const FVector& Velocity,
	const FFPSExplosionSpec& Explosion, AController* Instigator, AActor* IgnoredActor)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return nullptr;
	}

	const FTransform Transform(FRotationMatrix::MakeFromX(Velocity).ToQuat(), Origin);
	AFPSShell* Shell = World->SpawnActorDeferred<AFPSShell>(ShellClass ? ShellClass.Get() : StaticClass(), Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Shell)
	{
		Shell->LaunchOrigin = Origin;
		Shell->LaunchVelocity = Velocity;
		Shell->Explosion = Explosion;
		Shell->ShellInstigator = Instigator;
		Shell->IgnoredActor = IgnoredActor;
		Shell->FinishSpawning(Transform);
	}
	return Shell;
}

void AFPSShell::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() != NM_DedicatedServer)
	{
		if (UStaticMesh* Model = Mesh.LoadSynchronous())
		{
			Body->SetStaticMesh(Model);
		}
		else if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, FFPSEffectAssets::SpherePath))
		{
			Body->SetStaticMesh(Sphere);
			Body->SetRelativeScale3D(FVector(PlaceholderSize.X, PlaceholderSize.Y, PlaceholderSize.Y) / 100.);
		}

		// The streak is a stretched sphere (100 units across) trailing from the tail.
		UStaticMesh* Streak = TrailSize.X > 0. ? LoadObject<UStaticMesh>(nullptr, FFPSEffectAssets::SpherePath) : nullptr;
		Trail->SetStaticMesh(Streak);
		if (Streak)
		{
			Trail->SetRelativeLocation(FVector(-TrailSize.X * 0.5, 0., 0.));
			Trail->SetRelativeScale3D(FVector(TrailSize.X, TrailSize.Y, TrailSize.Y) / 100.);
			Trail->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, FFPSEffectAssets::GlowMaterialPath));
			if (UMaterialInstanceDynamic* Material = Trail->CreateDynamicMaterialInstance(0))
			{
				Material->SetVectorParameterValue(FFPSEffectAssets::ColorParameter, TrailColor);
				Material->SetScalarParameterValue(FFPSEffectAssets::OpacityParameter, 0.7f);
				Material->SetScalarParameterValue(FFPSEffectAssets::EdgePowerParameter, 2.f);
			}
		}
	}

	// A client starts the flight from the launch it was told about, not from wherever the server's shell had got to.
	SetActorLocationAndRotation(LaunchOrigin, FRotationMatrix::MakeFromX(LaunchVelocity).ToQuat());
}

void AFPSShell::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bLanded)
	{
		return;
	}

	const FVector From = GetActorLocation();
	Age += DeltaSeconds;
	const FVector To = FFPSBallistics::GetPosition(LaunchOrigin, LaunchVelocity, GravityScale, Age);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSShellTrace), /*bTraceComplex*/ true, this);
	Params.AddIgnoredActor(IgnoredActor.Get());
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params))
	{
		bLanded = true;
		if (HasAuthority())
		{
			AFPSExplosion::Detonate(GetWorld(), Hit.ImpactPoint, Hit.ImpactNormal, Explosion, ShellInstigator.Get(), this);
			Destroy();
		}
		else
		{
			// The server's explosion is on its way. Until it arrives, do not show the shell sinking into the ground.
			SetActorLocation(Hit.ImpactPoint);
			SetActorHiddenInGame(true);
		}
		return;
	}

	SetActorLocationAndRotation(To, FRotationMatrix::MakeFromX(FFPSBallistics::GetVelocity(LaunchVelocity, GravityScale, Age)).ToQuat());

	if (HasAuthority() && Age >= MaxFlightSeconds)
	{
		Destroy();
	}
}

AFPSMortarShell::AFPSMortarShell()
{
	Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Effects/Ordnance/SM_MortarShell.SM_MortarShell")));
	PlaceholderSize = FVector2D(45., 9.);
}

AFPSArtilleryShell::AFPSArtilleryShell()
{
	Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Effects/Ordnance/SM_ArtilleryShell.SM_ArtilleryShell")));
	PlaceholderSize = FVector2D(75., 16.);
	TrailSize = FVector2D(600., 22.);
}

AFPSBomb::AFPSBomb()
{
	Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Effects/Ordnance/SM_Bomb.SM_Bomb")));
	PlaceholderSize = FVector2D(160., 32.);
	// A bomb only falls; nothing burns behind it.
	TrailSize = FVector2D::ZeroVector;
}
