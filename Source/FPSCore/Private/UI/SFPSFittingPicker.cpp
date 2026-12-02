#include "SFPSFittingPicker.h"
#include "FPSMenuStyle.h"
#include "Economy/FPSEconomy.h"
#include "Fitting/FPSCatalog.h"
#include "Fitting/FPSFittingTypes.h"
#include "Fitting/FPSProfileSave.h"
#include "Game/FPSGameState.h"
#include "Game/FPSPlayerState.h"
#include "Player/FPSPlayerController.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void SFPSFittingPicker::Construct(const FArguments& InArgs)
{
	Context = InArgs._Context;
	const FFPSMenuContext Ctx = Context;

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			FPSMenuStyle::Heading(INVTEXT("FITTING"))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
		[
			FPSMenuStyle::Text(TAttribute<FText>::CreateLambda([Ctx]()
			{
				const AFPSPlayerState* Player = Ctx.GetPlayerState();
				return Player ? FFPSEconomy::FormatAmount(Player->GetMarks()) : FText::GetEmpty();
			}), FPSMenuStyle::MutedColour, 11)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
		[
			SAssignNew(List, SVerticalBox)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 4.f, 0.f, 0.f)
		[
			FPSMenuStyle::Button(INVTEXT("Edit fittings..."), FOnClicked::CreateLambda([Ctx]()
			{
				if (Ctx.Menu.IsValid())
				{
					Ctx.Menu->PushOverlay(EFPSMenuScreen::FittingEditor);
				}
				return FReply::Handled();
			}))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
		[
			FPSMenuStyle::Text(TAttribute<FText>::CreateSP(this, &SFPSFittingPicker::GetDetails), FPSMenuStyle::MutedColour, 11)
		]
	];

	ListKey = GetListKey();
	Rebuild();
}

void SFPSFittingPicker::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	const uint32 Key = GetListKey();
	if (Key != ListKey)
	{
		ListKey = Key;
		Rebuild();
	}
}

uint32 SFPSFittingPicker::GetListKey() const
{
	// The balance too: it decides which fittings are greyed out.
	const AFPSGameState* GameState = Context.GetGameState();
	const AFPSPlayerState* Player = Context.GetPlayerState();
	return HashCombine(HashCombine(GetTypeHash(Context.Menu.IsValid() ? Context.Menu->GetProfileRevision() : 0),
		GetTypeHash(GameState ? GameState->GetMaxGearTier() : 0)), GetTypeHash(Player ? Player->GetMarks() : 0));
}

void SFPSFittingPicker::Rebuild()
{
	const FFPSMenuContext Ctx = Context;
	List->ClearChildren();

	const TArray<FFPSNamedFitting> Starters = UFPSFittingLibrary::GetStarterFittings();
	for (int32 Index = 0; Index < Starters.Num(); ++Index)
	{
		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			FPSMenuStyle::Button(Starters[Index].Name,
				FOnClicked::CreateLambda([Ctx, Index]()
				{
					if (AFPSPlayerController* Controller = Ctx.GetController())
					{
						Controller->ServerSelectStarter(Index);
					}
					return FReply::Handled();
				}),
				true,
				TAttribute<bool>::CreateLambda([Ctx, Index]()
				{
					const AFPSPlayerState* Player = Ctx.GetPlayerState();
					return Player && !Player->GetLoadout().IsSet() && Player->GetStarterIndex() == Index;
				}))
		];
	}

	// The player's own fittings. One the match will not accept is listed, greyed, with the reason.
	if (!Context.Menu.IsValid())
	{
		return;
	}
	const AFPSGameState* GameState = Context.GetGameState();
	const int32 MaxTier = GameState ? GameState->GetMaxGearTier() : 0;
	const AFPSPlayerState* LocalPlayer = Context.GetPlayerState();
	const int32 Marks = LocalPlayer ? LocalPlayer->GetMarks() : 0;
	for (const FFPSSavedFitting& Saved : Context.Menu->GetProfile()->Fittings)
	{
		// The same checks, in the same order, as AFPSGameMode::EquipLoadout.
		FFPSFitting Fitting;
		const bool bResolved = UFPSCatalog::Get().ResolveSpec(Saved.Spec, Fitting);
		const int32 Price = UFPSFittingLibrary::GetFittingPrice(Fitting);
		EFPSFittingError Error = bResolved ? UFPSFittingLibrary::ValidateFitting(Fitting, MaxTier) : EFPSFittingError::EmptyModule;
		if (Error == EFPSFittingError::None && !FFPSEconomy::CanAfford(Marks, Price))
		{
			Error = EFPSFittingError::CannotAfford;
		}
		const FFPSFittingSpec Spec = Saved.Spec;

		List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			FPSMenuStyle::Button(FText::Format(INVTEXT("{0}   ({1})"), FText::FromString(Saved.Name), FPSMenuStyle::DescribePrice(Price)),
				FOnClicked::CreateLambda([Ctx, Spec]()
				{
					if (AFPSPlayerController* Controller = Ctx.GetController())
					{
						Controller->ServerSelectFitting(Spec);
					}
					return FReply::Handled();
				}),
				Error == EFPSFittingError::None,
				TAttribute<bool>::CreateLambda([Ctx, Spec]()
				{
					const AFPSPlayerState* Player = Ctx.GetPlayerState();
					return Player && Player->GetLoadout().IsSet() && UFPSCatalog::Get().MakeSpec(Player->GetLoadout().Fitting) == Spec;
				}))
		];
		if (Error != EFPSFittingError::None)
		{
			List->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
			[
				FPSMenuStyle::Text(FPSMenuStyle::DescribeFittingError(Error), FPSMenuStyle::BadColour, 10)
			];
		}
	}
}

FText SFPSFittingPicker::GetDetails() const
{
	const AFPSPlayerState* Player = Context.GetPlayerState();
	return Player ? FPSMenuStyle::DescribeFitting(Player->GetActiveFitting()) : FText::GetEmpty();
}
