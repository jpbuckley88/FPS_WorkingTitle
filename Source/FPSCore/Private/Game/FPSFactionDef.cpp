#include "Game/FPSFactionDef.h"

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
