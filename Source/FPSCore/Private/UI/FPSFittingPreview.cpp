#include "UI/FPSFittingPreview.h"
#include "Fitting/FPSFittingTypes.h"
#include "Fitting/FPSWeaponDef.h"
#include "Player/FPSBodyAnimInstance.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/App.h"

const FIntPoint AFPSFittingPreview::PictureSize(512, 768);
const FVector AFPSFittingPreview::StageLocation(0., 0., 200000.);

namespace
{
	/** How far the camera stands from the soldier, and the height it looks at. Its field of view is set to frame a soldier from there. */
	const float PreviewCameraDistance = 430.f;
	const float PreviewCameraHeight = 94.f;
	const float PreviewFieldOfView = 20.f;

	/** The soldier stands aiming, shoulders side-on to where the gun points; turned this much, their chest is to the camera. */
	const float PreviewStartTurn = -35.f;
}

AFPSFittingPreview::AFPSFittingPreview()
{
	PrimaryActorTick.bCanEverTick = true;
	// The menus are up while the game is paused in a standalone run.
	PrimaryActorTick.bTickEvenWhenPaused = true;

	Stage = CreateDefaultSubobject<USceneComponent>(TEXT("Stage"));
	SetRootComponent(Stage);

	Turntable = CreateDefaultSubobject<USceneComponent>(TEXT("Turntable"));
	Turntable->SetupAttachment(Stage);
	Turntable->SetRelativeRotation(FRotator(0., PreviewStartTurn, 0.));

	// Facing +X at no turn (the mannequin skeleton faces +Y), feet on the stage.
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Turntable);
	Body->SetRelativeRotation(FRotator(0., -90., 0.));
	Armour = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Armour"));
	Armour->SetupAttachment(Body);
	Gun = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Gun"));
	Gun->SetupAttachment(Body);

	for (USkeletalMeshComponent* Mesh : { Body.Get(), Armour.Get(), Gun.Get() })
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetLightingChannels(false, true, false);
		// Only the capture ever sees it, which does not count as being rendered.
		Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Mesh->PrimaryComponentTick.bTickEvenWhenPaused = true;
	}

	// A warm key from the front left, a cool fill from the right, and a rim from behind to lift
	// the dark suit off the dark background.
	AddLight(TEXT("KeyLight"), FVector(260., -220., 230.), FLinearColor(1.f, 0.94f, 0.86f), 30.f);
	AddLight(TEXT("FillLight"), FVector(240., 260., 90.), FLinearColor(0.72f, 0.82f, 1.f), 10.f);
	AddLight(TEXT("RimLight"), FVector(-260., 120., 210.), FLinearColor(1.f, 0.78f, 0.6f), 30.f);

	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(Stage);
	Capture->SetRelativeLocation(FVector(PreviewCameraDistance, 0., PreviewCameraHeight));
	Capture->SetRelativeRotation(FRotator(0., 180., 0.));
	Capture->FOVAngle = PreviewFieldOfView;
	Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->bAlwaysPersistRenderingState = true;
	Capture->PrimaryComponentTick.bTickEvenWhenPaused = true;
	// Nothing of the level: no sky, fog or clouds behind the soldier, and an exposure that does not hunt.
	Capture->ShowFlags.SetAtmosphere(false);
	Capture->ShowFlags.SetFog(false);
	Capture->ShowFlags.SetVolumetricFog(false);
	Capture->ShowFlags.SetCloud(false);
	Capture->ShowFlags.SetMotionBlur(false);
	Capture->ShowFlags.SetEyeAdaptation(false);
}

UPointLightComponent* AFPSFittingPreview::AddLight(const TCHAR* Name, const FVector& Location, const FLinearColor& Colour, float Intensity)
{
	UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
	Light->SetupAttachment(Stage);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetRelativeLocation(Location);
	Light->SetLightColor(Colour);
	// Plain falloff and unitless brightness: this is a photo studio, not a place.
	Light->bUseInverseSquaredFalloff = false;
	Light->LightFalloffExponent = 2.f;
	Light->Intensity = Intensity;
	Light->AttenuationRadius = 900.f;
	Light->LightingChannels.bChannel0 = false;
	Light->LightingChannels.bChannel1 = true;
	Light->SetCastShadows(true);
	return Light;
}

void AFPSFittingPreview::BeginPlay()
{
	Super::BeginPlay();
	SetActorLocation(StageLocation);

	// No picture where nothing is ever drawn (automation, a dedicated server).
	if (FApp::CanEverRender())
	{
		Picture = NewObject<UTextureRenderTarget2D>(this, TEXT("Picture"));
		Picture->RenderTargetFormat = RTF_RGBA8_SRGB;
		Picture->ClearColor = FLinearColor::Black;
		Picture->InitAutoFormat(PictureSize.X, PictureSize.Y);
		Picture->UpdateResourceImmediate(true);
		Capture->TextureTarget = Picture;
	}
	Capture->ShowOnlyActorComponents(this);
}

void AFPSFittingPreview::SetFitting(const UFPSFactionDef* Faction, const FFPSFitting& Fitting)
{
	const UFPSWeaponDef* NewWeapon = UFPSFittingLibrary::GetPrimaryWeapon(Fitting);
	FFPSCharacterLook NewLook;
	NewLook.Faction = Faction;
	NewLook.Frame = Fitting.Frame;
	if (NewLook == Look && NewWeapon == Weapon.Get() && Body->GetAnimInstance())
	{
		return;
	}
	Look = NewLook;
	Weapon = NewWeapon;

	Look.Dress(Body, Armour);
	if (Body->GetSkeletalMeshAsset() && !Cast<UFPSBodyAnimInstance>(Body->GetAnimInstance()))
	{
		Body->SetAnimInstanceClass(UFPSBodyAnimInstance::StaticClass());
	}

	// A gun is only shown in the hands; with nowhere to hold it there is none.
	USkeletalMesh* GunMesh = NewWeapon ? NewWeapon->Mesh.LoadSynchronous() : nullptr;
	Gun->SetSkeletalMesh(GunMesh && FFPSCharacterLook::AttachWeapon(Gun, Body, NewWeapon) ? GunMesh : nullptr);
}

void AFPSFittingPreview::AddTurn(float Degrees)
{
	Turntable->AddRelativeRotation(FRotator(0., Degrees, 0.));
}

void AFPSFittingPreview::KeepDrawing()
{
	LastAsked = FApp::GetCurrentTime();
}

UTextureRenderTarget2D* AFPSFittingPreview::GetPicture() const
{
	return Body->GetSkeletalMeshAsset() ? Picture.Get() : nullptr;
}

void AFPSFittingPreview::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const bool bDraw = Picture && LastAsked >= 0. && FApp::GetCurrentTime() - LastAsked < 0.25;
	Capture->bCaptureEveryFrame = bDraw;
	if (Body->IsComponentTickEnabled() != bDraw)
	{
		Body->SetComponentTickEnabled(bDraw);
	}
}
