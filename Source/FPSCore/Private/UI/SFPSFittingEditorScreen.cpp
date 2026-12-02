#include "SFPSFittingEditorScreen.h"
#include "FPSMenuStyle.h"
#include "SFPSFittingPreview.h"
#include "Fitting/FPSProfileSave.h"
#include "Game/FPSGameState.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FText GetSlotTypeName(EFPSSlotType Type)
	{
		switch (Type)
		{
		case EFPSSlotType::Primary: return INVTEXT("Primary");
		case EFPSSlotType::Sidearm: return INVTEXT("Sidearm");
		case EFPSSlotType::Grenade: return INVTEXT("Grenade");
		case EFPSSlotType::Equipment: return INVTEXT("Equipment");
		case EFPSSlotType::High: return INVTEXT("High");
		case EFPSSlotType::Low: return INVTEXT("Low");
		}
		return FText::GetEmpty();
	}

	TSharedRef<SWidget> MakeColumn(float Width, const TSharedRef<SWidget>& Content)
	{
		return SNew(SBox).WidthOverride(Width)
			[
				Content
			];
	}
}

void SFPSFittingEditorScreen::Construct(const FArguments& InArgs)
{
	Context = InArgs._Context;
	const FFPSMenuContext Ctx = Context;

	// Start from the first starter, so the editor opens on something valid to change.
	Draft.Load(UFPSFittingLibrary::GetStarterFitting());

	ChildSlot
	[
		FPSMenuStyle::Panel(
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 18.f)
			[
				FPSMenuStyle::Title(INVTEXT("FITTINGS"))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)

				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 24.f, 0.f)
				[
					MakeColumn(240.f,
						SNew(SVerticalBox)
						// The soldier as the draft would dress them; it follows every change.
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)
						[
							SNew(SFPSFittingPreview).Context(Context).Width(240.f)
							.Fitting(TAttribute<FFPSFitting>::CreateLambda([this]() { return Draft.ToFitting(); }))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							FPSMenuStyle::Heading(INVTEXT("SAVED"))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
						[
							SAssignNew(SavedList, SVerticalBox)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							FPSMenuStyle::Button(INVTEXT("New fitting"), FOnClicked::CreateLambda([this]()
							{
								NewFitting();
								return FReply::Handled();
							}))
						])
				]

				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 24.f, 0.f)
				[
					MakeColumn(400.f,
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							FPSMenuStyle::Heading(INVTEXT("FRAME"))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
						[
							SAssignNew(FrameList, SVerticalBox)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
						[
							FPSMenuStyle::Heading(INVTEXT("SLOTS"))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
						[
							SAssignNew(SlotList, SVerticalBox)
						])
				]

				+ SHorizontalBox::Slot().AutoWidth()
				[
					MakeColumn(360.f,
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							FPSMenuStyle::Heading(TAttribute<FText>::CreateLambda([this]()
							{
								return Draft.Slots.IsValidIndex(ActiveSlot)
									? FText::Format(INVTEXT("{0} SLOT"), GetSlotTypeName(Draft.Slots[ActiveSlot].Type).ToUpper())
									: INVTEXT("MODULES");
							}))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
						[
							SAssignNew(ModuleList, SVerticalBox)
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
						[
							MakeBudgetRow(INVTEXT("Processor"), true)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
						[
							MakeBudgetRow(INVTEXT("Power"), false)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
						[
							FPSMenuStyle::Text(TAttribute<FText>::CreateLambda([this]()
							{
								const FFPSFitting Fitting = Draft.ToFitting();
								const FFPSFittingStats Stats = UFPSFittingLibrary::GetFittingStats(Fitting);
								return FText::Format(INVTEXT("Shield {0}    Armour {1}\nEach deploy: {2}"),
									FText::AsNumber(FMath::RoundToInt(Stats.MaxShield)), FText::AsNumber(FMath::RoundToInt(Stats.MaxArmor)),
									FPSMenuStyle::DescribePrice(UFPSFittingLibrary::GetFittingPrice(Fitting)));
							}))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
						[
							FPSMenuStyle::Text(TAttribute<FText>::CreateLambda([this]() { return FPSMenuStyle::DescribeFittingError(GetError()); }),
								FPSMenuStyle::BadColour, 11)
						]

						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
						[
							SAssignNew(NameBox, SEditableTextBox)
							.HintText(INVTEXT("Name this fitting"))
							.Font(FPSMenuStyle::Font(12))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 6.f, 0.f)
							[
								FPSMenuStyle::Button(INVTEXT("Save"), FOnClicked::CreateSP(this, &SFPSFittingEditorScreen::Save),
									TAttribute<bool>::CreateLambda([this]() { return !GetName().IsEmpty() && GetError() == EFPSFittingError::None; }),
									true)
							]
							+ SHorizontalBox::Slot().FillWidth(1.f)
							[
								FPSMenuStyle::Button(INVTEXT("Delete"), FOnClicked::CreateSP(this, &SFPSFittingEditorScreen::Delete),
									TAttribute<bool>::CreateLambda([this]()
									{
										return Context.Menu.IsValid() && Context.Menu->GetProfile()->FindFitting(GetName()) != INDEX_NONE;
									}))
							]
						])
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 18.f, 0.f, 0.f)
			[
				FPSMenuStyle::Button(INVTEXT("Back"), FOnClicked::CreateLambda([Ctx]()
				{
					if (Ctx.Menu.IsValid())
					{
						Ctx.Menu->PopOverlay();
					}
					return FReply::Handled();
				}))
			])
	];

	RebuildSaved();
	RebuildFrames();
	RebuildSlots();
	RebuildModules();
}

TSharedRef<SWidget> SFPSFittingEditorScreen::MakeBudgetRow(const FText& Label, bool bProcessor)
{
	// Used and capacity of one of the two budgets, for the draft as it stands.
	auto GetUse = [this, bProcessor](int32& OutUsed, int32& OutCapacity)
	{
		int32 Processor = 0;
		int32 Power = 0;
		UFPSFittingLibrary::GetFittingBudgetUse(Draft.ToFitting(), Processor, Power);
		OutUsed = bProcessor ? Processor : Power;
		OutCapacity = !Draft.Frame ? 0 : bProcessor ? Draft.Frame->ProcessorCapacity : Draft.Frame->PowerCapacity;
	};
	auto GetFraction = [GetUse]()
	{
		int32 Used = 0;
		int32 Capacity = 0;
		GetUse(Used, Capacity);
		return Capacity > 0 ? FMath::Clamp(static_cast<float>(Used) / Capacity, 0.f, 1.f) : 0.f;
	};
	auto GetColour = [GetUse]()
	{
		int32 Used = 0;
		int32 Capacity = 0;
		GetUse(Used, Capacity);
		return FSlateColor(Used > Capacity ? FPSMenuStyle::BadColour : FPSMenuStyle::AccentColour);
	};

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FPSMenuStyle::Text(TAttribute<FText>::CreateLambda([GetUse, Label]()
			{
				int32 Used = 0;
				int32 Capacity = 0;
				GetUse(Used, Capacity);
				return FText::Format(INVTEXT("{0}  {1} / {2}"), Label, FText::AsNumber(Used), FText::AsNumber(Capacity));
			}), FPSMenuStyle::TextColour, 11)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)
		[
			SNew(SBox).HeightOverride(8.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(TAttribute<float>::CreateLambda(GetFraction))
				[
					SNew(SImage).Image(FPSMenuStyle::Brush()).ColorAndOpacity_Lambda(GetColour)
				]
				+ SHorizontalBox::Slot().FillWidth(TAttribute<float>::CreateLambda([GetFraction]() { return 1.f - GetFraction(); }))
				[
					SNew(SImage).Image(FPSMenuStyle::Brush()).ColorAndOpacity(FPSMenuStyle::ButtonColour)
				]
			]
		];
}

void SFPSFittingEditorScreen::RebuildSaved()
{
	SavedList->ClearChildren();
	if (!Context.Menu.IsValid())
	{
		return;
	}

	const TArray<FFPSSavedFitting>& Fittings = Context.Menu->GetProfile()->Fittings;
	for (int32 Index = 0; Index < Fittings.Num(); ++Index)
	{
		const FString Name = Fittings[Index].Name;
		SavedList->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			FPSMenuStyle::Button(FText::FromString(Name),
				FOnClicked::CreateLambda([this, Index]()
				{
					LoadSaved(Index);
					return FReply::Handled();
				}),
				true,
				TAttribute<bool>::CreateLambda([this, Name]() { return GetName().Equals(Name, ESearchCase::IgnoreCase); }))
		];
	}
	if (Fittings.IsEmpty())
	{
		SavedList->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
		[
			FPSMenuStyle::Text(INVTEXT("None yet."), FPSMenuStyle::MutedColour, 11)
		];
	}
}

void SFPSFittingEditorScreen::RebuildFrames()
{
	FrameList->ClearChildren();
	for (UFPSFrameDef* Frame : UFPSCatalog::Get().GetFrames())
	{
		FrameList->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			FPSMenuStyle::Button(
				FText::Format(INVTEXT("{0}   ({1} processor, {2} power, {3})"), Frame->DisplayName,
					FText::AsNumber(Frame->ProcessorCapacity), FText::AsNumber(Frame->PowerCapacity), FPSMenuStyle::DescribePrice(Frame->Price)),
				FOnClicked::CreateLambda([this, Frame]()
				{
					Draft.SetFrame(Frame);
					ActiveSlot = FMath::Clamp(ActiveSlot, 0, FMath::Max(0, Draft.Slots.Num() - 1));
					RebuildSlots();
					RebuildModules();
					return FReply::Handled();
				}),
				true,
				TAttribute<bool>::CreateLambda([this, Frame]() { return Draft.Frame == Frame; }))
		];
	}
}

void SFPSFittingEditorScreen::RebuildSlots()
{
	SlotList->ClearChildren();
	for (int32 Index = 0; Index < Draft.Slots.Num(); ++Index)
	{
		SlotList->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
		[
			FPSMenuStyle::Button(
				TAttribute<FText>::CreateLambda([this, Index]()
				{
					if (!Draft.Slots.IsValidIndex(Index))
					{
						return FText::GetEmpty();
					}
					const FFPSFittingDraft::FSlot& Slot = Draft.Slots[Index];
					return FText::Format(INVTEXT("{0}:  {1}"), GetSlotTypeName(Slot.Type), Slot.Module ? Slot.Module->DisplayName : INVTEXT("empty"));
				}),
				FOnClicked::CreateLambda([this, Index]()
				{
					ActiveSlot = Index;
					RebuildModules();
					return FReply::Handled();
				}),
				true,
				TAttribute<bool>::CreateLambda([this, Index]() { return ActiveSlot == Index; }))
		];
	}
}

void SFPSFittingEditorScreen::RebuildModules()
{
	ModuleList->ClearChildren();
	if (!Draft.Slots.IsValidIndex(ActiveSlot))
	{
		return;
	}

	const int32 SlotIndex = ActiveSlot;
	auto AddChoice = [this, SlotIndex](const FText& Label, UFPSModuleDef* Module)
	{
		ModuleList->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
		[
			FPSMenuStyle::Button(Label,
				FOnClicked::CreateLambda([this, SlotIndex, Module]()
				{
					Draft.SetModule(SlotIndex, Module);
					return FReply::Handled();
				}),
				true,
				TAttribute<bool>::CreateLambda([this, SlotIndex, Module]()
				{
					return Draft.Slots.IsValidIndex(SlotIndex) && Draft.Slots[SlotIndex].Module == Module;
				}))
		];
	};

	const TArray<UFPSModuleDef*> Choices = UFPSCatalog::Get().GetModules(Draft.Slots[SlotIndex].Type);
	AddChoice(Choices.IsEmpty() ? INVTEXT("Nothing available yet") : INVTEXT("Empty"), nullptr);
	for (UFPSModuleDef* Module : Choices)
	{
		const FText Tier = Module->Tier > 1 ? FText::Format(INVTEXT(", tier {0}"), FText::AsNumber(Module->Tier)) : FText::GetEmpty();
		AddChoice(FText::Format(INVTEXT("{0}   ({1} processor, {2} power{3}, {4})"), Module->DisplayName,
			FText::AsNumber(Module->ProcessorCost), FText::AsNumber(Module->PowerCost), Tier, FPSMenuStyle::DescribePrice(Module->Price)), Module);
	}
}

void SFPSFittingEditorScreen::LoadSaved(int32 Index)
{
	if (!Context.Menu.IsValid())
	{
		return;
	}
	const TArray<FFPSSavedFitting>& Fittings = Context.Menu->GetProfile()->Fittings;
	if (Fittings.IsValidIndex(Index))
	{
		// Anything no longer in the catalogue is simply left out, ready to be replaced.
		FFPSFitting Fitting;
		UFPSCatalog::Get().ResolveSpec(Fittings[Index].Spec, Fitting);
		Draft.Load(Fitting);
		ActiveSlot = 0;
		NameBox->SetText(FText::FromString(Fittings[Index].Name));
		RebuildSlots();
		RebuildModules();
	}
}

void SFPSFittingEditorScreen::NewFitting()
{
	Draft.Load(UFPSFittingLibrary::GetStarterFitting());
	ActiveSlot = 0;
	NameBox->SetText(FText::GetEmpty());
	RebuildSlots();
	RebuildModules();
}

FReply SFPSFittingEditorScreen::Save()
{
	if (Context.Menu.IsValid() && GetError() == EFPSFittingError::None
		&& Context.Menu->GetProfile()->SetFitting(GetName(), UFPSCatalog::Get().MakeSpec(Draft.ToFitting())))
	{
		Context.Menu->SaveProfile();
		RebuildSaved();
	}
	return FReply::Handled();
}

FReply SFPSFittingEditorScreen::Delete()
{
	if (Context.Menu.IsValid() && Context.Menu->GetProfile()->RemoveFitting(GetName()))
	{
		Context.Menu->SaveProfile();
		RebuildSaved();
	}
	return FReply::Handled();
}

int32 SFPSFittingEditorScreen::GetMaxTier() const
{
	// No match (the front end) means no cap to check against.
	const AFPSGameState* GameState = Context.GetGameState();
	return GameState ? GameState->GetMaxGearTier() : 0;
}

EFPSFittingError SFPSFittingEditorScreen::GetError() const
{
	return UFPSFittingLibrary::ValidateFitting(Draft.ToFitting(), GetMaxTier());
}

FString SFPSFittingEditorScreen::GetName() const
{
	return NameBox.IsValid() ? UFPSProfileSave::CleanFittingName(NameBox->GetText().ToString()) : FString();
}
