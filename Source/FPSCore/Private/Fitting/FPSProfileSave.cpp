#include "Fitting/FPSProfileSave.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* ProfileSlot = TEXT("Profile");
}

UFPSProfileSave* UFPSProfileSave::LoadOrCreate()
{
	UFPSProfileSave* Profile = nullptr;
	if (UGameplayStatics::DoesSaveGameExist(ProfileSlot, 0))
	{
		Profile = Cast<UFPSProfileSave>(UGameplayStatics::LoadGameFromSlot(ProfileSlot, 0));
	}
	return Profile ? Profile : NewObject<UFPSProfileSave>();
}

bool UFPSProfileSave::Save()
{
	return UGameplayStatics::SaveGameToSlot(this, ProfileSlot, 0);
}

FString UFPSProfileSave::CleanFittingName(const FString& Name)
{
	return Name.TrimStartAndEnd().Left(MaxFittingNameLength).TrimEnd();
}

int32 UFPSProfileSave::FindFitting(const FString& Name) const
{
	const FString Clean = CleanFittingName(Name);
	return Fittings.IndexOfByPredicate([&Clean](const FFPSSavedFitting& Saved) { return Saved.Name.Equals(Clean, ESearchCase::IgnoreCase); });
}

bool UFPSProfileSave::SetFitting(const FString& Name, const FFPSFittingSpec& Spec)
{
	const FString Clean = CleanFittingName(Name);
	if (Clean.IsEmpty())
	{
		return false;
	}

	const int32 Existing = FindFitting(Clean);
	FFPSSavedFitting& Saved = Fittings.IsValidIndex(Existing) ? Fittings[Existing] : Fittings.AddDefaulted_GetRef();
	Saved.Name = Clean;
	Saved.Spec = Spec;
	return true;
}

bool UFPSProfileSave::RemoveFitting(const FString& Name)
{
	const int32 Existing = FindFitting(Name);
	if (!Fittings.IsValidIndex(Existing))
	{
		return false;
	}
	Fittings.RemoveAt(Existing);
	return true;
}
