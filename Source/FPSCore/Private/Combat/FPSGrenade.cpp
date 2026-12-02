#include "Combat/FPSGrenade.h"
#include "Combat/FPSBallistics.h"
#include "Combat/FPSExplosion.h"
#include "Combat/FPSGrenadeRules.h"
#include "Fitting/FPSGrenadeDef.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

AFPSGrenade::AFPSGrenade()
{
	bReplicates = true;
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
	Blink = MakePart(TEXT("Blink"));
	Blink->SetCastShadow(false);
}

void AFPSGrenade::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFPSGrenade, Def, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AFPSGrenade, FuseSeconds, COND_InitialOnly);
	DOREPLIFETIME(AFPSGrenade, ServerLeg);
}

AFPSGrenade* AFPSGrenade::Launch(UWorld* World, UFPSGrenadeDef* Def, const FVector& Origin, const FVector& Velocity, float FuseSeconds,
	AController* Thrower, APawn* Holder)
{
	if (!World || !Def || World->GetNetMode() == NM_Client)
	{
		return nullptr;
	}

	// The instigator replicates, which is how clients know who it passes through on the way out.
	const FTransform Transform(Origin);
	AFPSGrenade* Grenade = World->SpawnActorDeferred<AFPSGrenade>(StaticClass(), Transform, nullptr, Holder,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Grenade)
	{
		Grenade->Def = Def;
		Grenade->FuseSeconds = FMath::Max(0.f, FuseSeconds);
		Grenade->Thrower = Thrower;
		Grenade->ServerLeg.Origin = Origin;
		Grenade->ServerLeg.Velocity = Velocity;
		Grenade->Leg = Grenade->ServerLeg;
		Grenade->FinishSpawning(Transform);
	}
	return Grenade;
}

void AFPSGrenade::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() != NM_DedicatedServer)
	{
		// The engine sphere is 100 units across.
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, FFPSEffectAssets::SpherePath);
		if (UStaticMesh* Model = Mesh.LoadSynchronous())
		{
			Body->SetStaticMesh(Model);
		}
		else
		{
			Body->SetStaticMesh(Sphere);
			Body->SetRelativeScale3D(FVector(FFPSGrenadeRules::Radius * 2. / 100.));
		}

		UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, FFPSEffectAssets::GlowMaterialPath);
		Blink->SetStaticMesh(Glow ? Sphere : nullptr);
		if (Glow)
		{
			Blink->SetRelativeScale3D(FVector(FFPSGrenadeRules::Radius * 3.6 / 100.));
			Blink->SetMaterial(0, Glow);
			BlinkMaterial = Blink->CreateDynamicMaterialInstance(0);
			if (BlinkMaterial)
			{
				BlinkMaterial->SetVectorParameterValue(FFPSEffectAssets::ColorParameter, BlinkColor);
				BlinkMaterial->SetScalarParameterValue(FFPSEffectAssets::EdgePowerParameter, 2.f);
				BlinkMaterial->SetScalarParameterValue(FFPSEffectAssets::OpacityParameter, 0.f);
			}
		}
	}

	if (!HasAuthority())
	{
		OnRep_ServerLeg();
	}
}

void AFPSGrenade::OnRep_ServerLeg()
{
	// A client that has already worked out a later bounce keeps flying it; the server will catch
	// up. Where the server says it has come to rest is final.
	if (ServerLeg.Index < Leg.Index && !ServerLeg.bAtRest)
	{
		return;
	}
	if (ServerLeg.Index != Leg.Index)
	{
		LegAge = 0.f;
	}
	Leg = ServerLeg;

	const float GravityScale = Def ? Def->Flight.GravityScale : 1.f;
	SetActorLocation(Leg.bAtRest ? FVector(Leg.Origin) : FFPSBallistics::GetPosition(Leg.Origin, Leg.Velocity, GravityScale, LegAge));
}

void AFPSGrenade::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bExploded)
	{
		return;
	}

	Age += DeltaSeconds;
	if (!Leg.bAtRest)
	{
		Fly(DeltaSeconds);
	}

	if (HasAuthority() && Age >= FuseSeconds)
	{
		Explode();
		return;
	}

	if (BlinkMaterial)
	{
		const float FullFuse = Def ? Def->FuseSeconds : FuseSeconds;
		const float Spent = FullFuse > 0.f ? 1.f - FMath::Clamp(GetFuseLeft() / FullFuse, 0.f, 1.f) : 1.f;
		const float Rate = static_cast<float>(FMath::Lerp(BlinkRate.X, BlinkRate.Y, static_cast<double>(Spent)));
		BlinkPhase = FMath::Fmod(BlinkPhase + DeltaSeconds * Rate, 1.f);
		BlinkMaterial->SetScalarParameterValue(FFPSEffectAssets::OpacityParameter, BlinkPhase < 0.5f ? 0.9f : 0.f);
	}
}

void AFPSGrenade::Fly(float DeltaSeconds)
{
	const FFPSGrenadeFlight Flight = Def ? Def->Flight : FFPSGrenadeFlight();
	const FVector From = GetActorLocation();
	LegAge += DeltaSeconds;
	const FVector To = FFPSBallistics::GetPosition(Leg.Origin, Leg.Velocity, Flight.GravityScale, LegAge);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FPSGrenadeTrace), /*bTraceComplex*/ true, this);
	if (Leg.Index == 0)
	{
		// Out of the hand it passes through whoever held it; after a bounce it can come back and hit them.
		Params.AddIgnoredActor(GetInstigator());
	}

	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params))
	{
		SetActorLocation(To);
		return;
	}

	bool bAtRest = false;
	const FVector Arriving = FFPSBallistics::GetVelocity(Leg.Velocity, Flight.GravityScale, LegAge);
	const FVector Leaving = FFPSGrenadeRules::Bounce(Flight, Arriving, Hit.ImpactNormal, bAtRest);

	Leg.Origin = Hit.ImpactPoint + Hit.ImpactNormal * FFPSGrenadeRules::Radius;
	Leg.Velocity = bAtRest ? FVector::ZeroVector : Leaving;
	Leg.bAtRest = bAtRest;
	++Leg.Index;
	LegAge = 0.f;
	RestNormal = Hit.ImpactNormal;
	SetActorLocation(Leg.Origin);

	if (HasAuthority())
	{
		ServerLeg = Leg;
	}
}

void AFPSGrenade::Explode()
{
	bExploded = true;
	if (Def)
	{
		AFPSExplosion::Detonate(GetWorld(), GetActorLocation(), Leg.bAtRest ? RestNormal : FVector::UpVector, Def->Explosion, Thrower.Get(), this);
	}
	Destroy();
}
