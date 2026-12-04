#include "Combat/FPSExplosion.h"
#include "Combat/FPSBallistics.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

const TCHAR* const FFPSEffectAssets::SpherePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
const TCHAR* const FFPSEffectAssets::GlowMaterialPath = TEXT("/Game/Effects/M_Effect_Glow.M_Effect_Glow");
const TCHAR* const FFPSEffectAssets::SmokeMaterialPath = TEXT("/Game/Effects/M_Effect_Smoke.M_Effect_Smoke");
const FName FFPSEffectAssets::ColorParameter(TEXT("Color"));
const FName FFPSEffectAssets::OpacityParameter(TEXT("Opacity"));
const FName FFPSEffectAssets::EdgePowerParameter(TEXT("EdgePower"));
const FName FFPSEffectAssets::RimParameter(TEXT("Rim"));

namespace
{
	/** The engine sphere is 100 units across. */
	FVector SphereScale(float Radius)
	{
		return FVector(Radius / 50.f);
	}

	/** Fast at first, settling at 1. */
	float EaseOut(float Alpha)
	{
		const float Left = 1.f - FMath::Clamp(Alpha, 0.f, 1.f);
		return 1.f - Left * Left * Left;
	}

	void MakeCosmetic(UPrimitiveComponent* Component)
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCastShadow(false);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
	}
}

// ---------------------------------------------------------------------------------------------
// Explosion

AFPSExplosion::AFPSExplosion()
{
	bReplicates = true;
	// Seen from much further away than the default, which is tuned for things the size of a person.
	SetNetCullDistanceSquared(FMath::Square(60000.f));
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(FFPSEffectAssets::SpherePath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(FFPSEffectAssets::GlowMaterialPath);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SmokeLook(FFPSEffectAssets::SmokeMaterialPath);

	auto Setup = [this](UStaticMeshComponent* Component, UMaterialInterface* Material)
	{
		Component->SetupAttachment(RootComponent);
		Component->SetStaticMesh(Sphere.Object);
		Component->SetMaterial(0, Material);
		Component->SetVisibility(false);
		MakeCosmetic(Component);
	};

	Fireball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fireball"));
	Setup(Fireball, Glow.Object);
	ShockWave = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShockWave"));
	Setup(ShockWave, Glow.Object);
	Smoke = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Smoke"));
	Setup(Smoke, SmokeLook.Object);
	Sparks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Sparks"));
	Setup(Sparks, Glow.Object);

	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(RootComponent);
	Flash->SetIntensityUnits(ELightUnits::Candelas);
	Flash->SetIntensity(0.f);
	Flash->SetLightColor(FLinearColor(1.f, 0.62f, 0.3f));
	Flash->SetCastShadows(false);
	Flash->SetVisibility(false);
}

void AFPSExplosion::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AFPSExplosion, Radius, COND_InitialOnly);
}

AFPSExplosion* AFPSExplosion::Detonate(UWorld* World, const FVector& Location, const FVector& SurfaceNormal, const FFPSExplosionSpec& Spec,
	AController* Instigator, AActor* Causer)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return nullptr;
	}

	const FVector Normal = SurfaceNormal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);

	// Lift the origin off the surface, so the surface does not shield everything around it.
	UGameplayStatics::ApplyRadialDamage(World, Spec.Damage, Location + Normal * 30., Spec.Radius, nullptr,
		TArray<AActor*>(), Causer, Instigator, /*bDoFullDamage*/ false, ECC_Visibility);

	// The actor's up is the surface normal, which is the way the fire and sparks are thrown.
	const FTransform Transform(FRotationMatrix::MakeFromZ(Normal).ToQuat(), Location);
	AFPSExplosion* Explosion = World->SpawnActorDeferred<AFPSExplosion>(StaticClass(), Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Explosion)
	{
		Explosion->Radius = Spec.Radius;
		Explosion->FinishSpawning(Transform);
	}
	return Explosion;
}

void AFPSExplosion::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		SetLifeSpan(Duration);
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		StartEffect();
	}
}

void AFPSExplosion::StartEffect()
{
	const FVector Up = GetActorUpVector();
	Centre = GetActorLocation() + Up * (Radius * 0.15f);

	FireballMaterial = Fireball->CreateDynamicMaterialInstance(0);
	ShockMaterial = ShockWave->CreateDynamicMaterialInstance(0);
	SmokeMaterial = Smoke->CreateDynamicMaterialInstance(0);
	if (ShockMaterial)
	{
		ShockMaterial->SetScalarParameterValue(FFPSEffectAssets::RimParameter, 1.f);
		ShockMaterial->SetScalarParameterValue(FFPSEffectAssets::EdgePowerParameter, 3.f);
		ShockMaterial->SetVectorParameterValue(FFPSEffectAssets::ColorParameter, FLinearColor(3.f, 2.6f, 2.2f));
	}
	if (SmokeMaterial)
	{
		SmokeMaterial->SetVectorParameterValue(FFPSEffectAssets::ColorParameter, SmokeColor);
		SmokeMaterial->SetScalarParameterValue(FFPSEffectAssets::EdgePowerParameter, 1.f);
	}
	if (UMaterialInstanceDynamic* SparkMaterial = Sparks->CreateDynamicMaterialInstance(0))
	{
		SparkMaterial->SetVectorParameterValue(FFPSEffectAssets::ColorParameter, HotColor);
		SparkMaterial->SetScalarParameterValue(FFPSEffectAssets::EdgePowerParameter, 0.5f);
	}

	// Thrown outwards and upwards from the surface, never into it.
	auto RandomThrow = [&Up](float Upward)
	{
		FVector Direction = FMath::VRand();
		if ((Direction | Up) < 0.)
		{
			Direction = Direction.MirrorByVector(Up);
		}
		return (Direction + Up * Upward).GetSafeNormal();
	};

	Puffs.Reset(NumSmokePuffs);
	for (int32 Index = 0; Index < NumSmokePuffs; ++Index)
	{
		FPuff& Puff = Puffs.AddDefaulted_GetRef();
		// Some stay low and spread, some climb, so the cloud keeps a foot on the ground.
		Puff.Drift = RandomThrow(0.1f) * Radius * FMath::FRandRange(0.15f, 0.55f);
		Puff.Size = FMath::FRandRange(0.6f, 1.1f);
		Puff.Rise = Radius * FMath::FRandRange(0.f, 0.6f);
		Smoke->AddInstance(FTransform(Centre), /*bWorldSpace*/ true);
	}

	SparkVelocities.Reset(NumSparks);
	for (int32 Index = 0; Index < NumSparks; ++Index)
	{
		SparkVelocities.Add(RandomThrow(0.6f) * Radius * FMath::FRandRange(1.5f, 4.f));
		Sparks->AddInstance(FTransform(Centre), /*bWorldSpace*/ true);
	}

	Flash->SetWorldLocation(Centre);
	Flash->SetAttenuationRadius(Radius * 5.f);

	UGameplayStatics::PlayWorldCameraShake(this, UFPSExplosionShake::StaticClass(), GetActorLocation(), Radius, Radius * ShakeRadii);

	SetActorTickEnabled(true);
	Tick(0.f);
}

void AFPSExplosion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	// Fireball: bursts out in a third of a second, cooling from white-hot to ember as it thins.
	const float FireOpacity = FMath::Clamp((0.65f - Age) / 0.4f, 0.f, 1.f);
	Fireball->SetVisibility(FireOpacity > 0.f);
	if (FireOpacity > 0.f)
	{
		Fireball->SetWorldLocation(Centre);
		Fireball->SetWorldScale3D(SphereScale(Radius * FMath::Lerp(0.12f, 0.5f, EaseOut(Age / 0.3f))));
		if (FireballMaterial)
		{
			const float Heat = FMath::Square(FMath::Clamp(1.f - Age / 0.45f, 0.f, 1.f));
			FireballMaterial->SetVectorParameterValue(FFPSEffectAssets::ColorParameter, FMath::Lerp(EmberColor, HotColor, Heat));
			FireballMaterial->SetScalarParameterValue(FFPSEffectAssets::OpacityParameter, FireOpacity);
		}
	}

	// Shock wave: a faint shell that races out to the edge of the damage, which shows how far it reached.
	const float ShockOpacity = FMath::Clamp(1.f - Age / 0.3f, 0.f, 1.f);
	ShockWave->SetVisibility(ShockOpacity > 0.f);
	if (ShockOpacity > 0.f)
	{
		ShockWave->SetWorldLocation(GetActorLocation());
		ShockWave->SetWorldScale3D(SphereScale(Radius * FMath::Lerp(0.2f, 1.f, EaseOut(Age / 0.25f))));
		if (ShockMaterial)
		{
			ShockMaterial->SetScalarParameterValue(FFPSEffectAssets::OpacityParameter, ShockOpacity * 0.6f);
		}
	}

	// Flash.
	const float FlashAlpha = FMath::Square(FMath::Clamp(1.f - Age / 0.35f, 0.f, 1.f));
	Flash->SetVisibility(FlashAlpha > 0.f);
	Flash->SetIntensity(1500.f * FMath::Square(Radius / 400.f) * FlashAlpha);

	// Sparks: thrown clear and pulled down by gravity, drawn as streaks along their flight.
	const float SparkLife = 0.8f;
	const bool bSparks = Age < SparkLife && SparkVelocities.Num() > 0;
	Sparks->SetVisibility(bSparks);
	if (bSparks)
	{
		const float Thickness = Radius * 0.012f * (1.f - Age / SparkLife);
		TArray<FTransform> Transforms;
		Transforms.Reserve(SparkVelocities.Num());
		for (const FVector& Launch : SparkVelocities)
		{
			const FVector Velocity = FFPSBallistics::GetVelocity(Launch, 1., Age);
			const float Length = FMath::Max(Thickness, static_cast<float>(Velocity.Size()) * 0.035f);
			Transforms.Emplace(FRotationMatrix::MakeFromX(Velocity).ToQuat(), FFPSBallistics::GetPosition(Centre, Launch, 1., Age),
				FVector(Length, Thickness, Thickness) / 50.);
		}
		Sparks->BatchUpdateInstancesTransforms(0, Transforms, /*bWorldSpace*/ true, /*bMarkRenderStateDirty*/ true);
	}

	// Smoke: swells out of the fireball, then rises and thins.
	const float SmokeOpacity = FMath::Clamp((Age - 0.05f) / 0.2f, 0.f, 1.f) * FMath::Clamp((Duration - 0.1f - Age) / (Duration * 0.6f), 0.f, 1.f);
	const bool bSmoke = SmokeOpacity > 0.f && Puffs.Num() > 0;
	Smoke->SetVisibility(bSmoke);
	if (bSmoke)
	{
		if (SmokeMaterial)
		{
			SmokeMaterial->SetScalarParameterValue(FFPSEffectAssets::OpacityParameter, SmokeOpacity * 0.85f);
		}
		const float Rise = 1.f - FMath::Exp(-Age * 0.8f);
		TArray<FTransform> Transforms;
		Transforms.Reserve(Puffs.Num());
		for (const FPuff& Puff : Puffs)
		{
			const FVector Location = Centre + Puff.Drift * EaseOut(Age / 0.6f) + FVector(0., 0., Puff.Rise * Rise);
			const float PuffRadius = Radius * Puff.Size * FMath::Lerp(0.14f, 0.36f, EaseOut(Age / (Duration * 0.8f)));
			Transforms.Emplace(FQuat::Identity, Location, SphereScale(PuffRadius));
		}
		Smoke->BatchUpdateInstancesTransforms(0, Transforms, /*bWorldSpace*/ true, /*bMarkRenderStateDirty*/ true);
	}

	if (Age >= Duration)
	{
		SetActorTickEnabled(false);
	}
}

// ---------------------------------------------------------------------------------------------
// Camera shake

UFPSExplosionShake::UFPSExplosionShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UFPSExplosionShakePattern>(TEXT("RootShakePattern")))
{
}

void UFPSExplosionShakePattern::GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const
{
	OutInfo.Duration = FCameraShakeDuration(Duration);
}

void UFPSExplosionShakePattern::StartShakePatternImpl(const FCameraShakePatternStartParams& Params)
{
	Elapsed = 0.f;
	Phase = FVector(FMath::FRand(), FMath::FRand(), FMath::FRand()) * UE_TWO_PI;
}

void UFPSExplosionShakePattern::UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult)
{
	Elapsed += Params.DeltaTime;

	// Three sines that never line up, dying away quickly. The base class applies the distance scale.
	const float Swing = Degrees * FMath::Square(FMath::Clamp(1.f - Elapsed / Duration, 0.f, 1.f));
	const float Angle = Elapsed * Frequency * UE_TWO_PI;
	OutResult.Rotation = FRotator(
		FMath::Sin(Angle + Phase.X) * Swing,
		FMath::Sin(Angle * 0.83f + Phase.Y) * Swing * 0.6f,
		FMath::Sin(Angle * 1.31f + Phase.Z) * Swing * 0.8f);
}

bool UFPSExplosionShakePattern::IsFinishedImpl() const
{
	return Elapsed >= Duration;
}
