#pragma once

#include "CoreMinimal.h"
#include "Fitting/FPSFittingTypes.h"
#include "FPSCatalog.generated.h"

/**
 * A fitting written as ids instead of object references: what is saved to disk and what a
 * client sends the server, which looks every id up in its own catalogue.
 */
USTRUCT()
struct FPSCORE_API FFPSFittingSpec
{
	GENERATED_BODY()

	UPROPERTY()
	FName FrameId;

	UPROPERTY()
	TArray<FName> ModuleIds;

	bool operator==(const FFPSFittingSpec& Other) const { return FrameId == Other.FrameId && ModuleIds == Other.ModuleIds; }
};

/**
 * Every frame and module a fitting can be built from, each under a stable id. Defined in code
 * so the fitting editor works with no content: the starter gear plus a few more frames,
 * weapons and modules, which are default subobjects of this class's default object (stable
 * names for replication). Ids are explicit, not object names, so renaming a class does not
 * break saved fittings. Placeholder numbers. The starter gear is free; everything else has a
 * price in marks.
 */
UCLASS(NotBlueprintable)
class FPSCORE_API UFPSCatalog : public UObject
{
	GENERATED_BODY()

public:
	UFPSCatalog();

	static const UFPSCatalog& Get();

	/** In display order. */
	const TArray<UFPSFrameDef*>& GetFrames() const;

	/** The modules that go in a slot of this type, in display order. */
	TArray<UFPSModuleDef*> GetModules(EFPSSlotType SlotType) const;

	UFPSFrameDef* FindFrame(FName Id) const;
	UFPSModuleDef* FindModule(FName Id) const;

	/** NAME_None if the definition is not in the catalogue. */
	FName GetId(const UObject* Def) const;

	/**
	 * Looks up every id. Ids that are not in the catalogue are skipped and counted in
	 * OutMissing; returns true only if none were. OutFitting is not checked against the budgets.
	 */
	bool ResolveSpec(const FFPSFittingSpec& Spec, FFPSFitting& OutFitting, int32* OutMissing = nullptr) const;

	FFPSFittingSpec MakeSpec(const FFPSFitting& Fitting) const;

private:
	UFPSFrameDef* AddFrame(const TCHAR* Id, const TCHAR* ObjectName, const FText& DisplayName);

	template <typename DefType>
	DefType* AddModule(const TCHAR* Id, const TCHAR* ObjectName, const FText& DisplayName, EFPSSlotType SlotType, int32 Processor, int32 Power, int32 Price);

	/** Adds the starter gear ahead of this class's own definitions. Done on first use, once every default object exists. */
	void BuildIndex() const;

	/** This class's own definitions, kept alive here. */
	UPROPERTY()
	TArray<TObjectPtr<UFPSFrameDef>> OwnFrames;

	UPROPERTY()
	TArray<TObjectPtr<UFPSModuleDef>> OwnModules;

	TArray<FName> OwnFrameIds;
	TArray<FName> OwnModuleIds;

	/** Everything, starters included. The definitions are default objects, so they are never collected. */
	mutable bool bIndexBuilt = false;
	mutable TArray<UFPSFrameDef*> Frames;
	mutable TArray<UFPSModuleDef*> Modules;
	mutable TMap<FName, UObject*> DefsById;
	mutable TMap<const UObject*, FName> IdsByDef;
};

/**
 * A fitting being edited: a frame and one entry per slot it has, filled or empty. FFPSFitting
 * itself is a flat module list with no notion of an empty slot.
 */
struct FPSCORE_API FFPSFittingDraft
{
	struct FSlot
	{
		EFPSSlotType Type = EFPSSlotType::Primary;
		UFPSModuleDef* Module = nullptr;
	};

	UFPSFrameDef* Frame = nullptr;

	/** Grouped by slot type, in EFPSSlotType order. */
	TArray<FSlot> Slots;

	/** Changes the frame and keeps every module the new frame still has a slot for. */
	void SetFrame(UFPSFrameDef* InFrame);

	/** Modules beyond what the frame has slots for are dropped. */
	void Load(const FFPSFitting& Fitting);

	/** False if the index is bad or the module is for another slot type. Null empties the slot. */
	bool SetModule(int32 SlotIndex, UFPSModuleDef* Module);

	FFPSFitting ToFitting() const;
};
