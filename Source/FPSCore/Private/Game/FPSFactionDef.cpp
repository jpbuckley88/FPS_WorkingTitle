#include "Game/FPSFactionDef.h"
#include "Engine/SkeletalMesh.h"

UFPSBuiltInFactions::UFPSBuiltInFactions()
{
	auto Add = [this](const TCHAR* Id, const FText& DisplayName, const FText& ShortName, const FText& Description, const FLinearColor& Colour)
	{
		UFPSFactionDef* Def = CreateDefaultSubobject<UFPSFactionDef>(Id);
		Def->FactionId = Id;
		Def->DisplayName = DisplayName;
		Def->ShortName = ShortName;
		Def->Description = Description;
		Def->Colour = Colour;

		// Stand-in until each faction has its own soldier: everyone wears the Cinder one.
		auto Mesh = [](const TCHAR* Name)
		{
			return TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/Characters/Cinder/%s.%s"), Name, Name)));
		};
		Def->BodyMesh = Mesh(TEXT("SK_Cinder_Body"));
		Def->ArmsMesh = Mesh(TEXT("SK_Cinder_Arms"));
		Def->ArmourMeshes.Add(EFPSArmourWeight::Light, Mesh(TEXT("SK_Cinder_Armour_Light")));
		Def->ArmourMeshes.Add(EFPSArmourWeight::Medium, Mesh(TEXT("SK_Cinder_Armour_Medium")));
		Def->ArmourMeshes.Add(EFPSArmourWeight::Heavy, Mesh(TEXT("SK_Cinder_Armour_Heavy")));
		Factions.Add(Def);
	};

	Add(TEXT("Halcyon"), INVTEXT("Halcyon Mandate"), INVTEXT("HM"),
		INVTEXT("A chartered authority that holds its districts by contract, survey and overwhelming logistics."),
		FLinearColor(0.05f, 0.65f, 0.6f));
	Add(TEXT("Cinder"), INVTEXT("Cinder Accord"), INVTEXT("CA"),
		INVTEXT("A pact of foundry clans who would rather burn a district down than pay rent on it."),
		FLinearColor(0.95f, 0.45f, 0.1f));
	Add(TEXT("Veyra"), INVTEXT("Veyra Free Holds"), INVTEXT("VFH"),
		INVTEXT("Independent holds that band together only for as long as the fight lasts."),
		FLinearColor(0.55f, 0.35f, 0.9f));
}

const TArray<TObjectPtr<UFPSFactionDef>>& UFPSBuiltInFactions::Get()
{
	return GetDefault<UFPSBuiltInFactions>()->Factions;
}
