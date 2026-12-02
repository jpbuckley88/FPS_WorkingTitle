#pragma once

#include "CoreMinimal.h"

/**
 * The geometry of a wheel held open by a key: the options sit in a ring, the first at the top
 * and the rest clockwise; the mouse moves a cursor out from the centre, and letting go chooses
 * the option the cursor is over. Leaving the cursor in the middle chooses nothing. Used by the
 * callout wheel and the command ability wheel. Pure.
 */
struct FPSCORE_API FFPSWheel
{
	/** How far the cursor can travel from the centre, in pixels. */
	static constexpr double CursorRadius = 120.0;

	/** Inside this the cursor selects nothing. */
	static constexpr double DeadZone = 35.0;

	/** The cursor after a mouse movement, kept inside the wheel. Y is down the screen. */
	static FVector2D MoveCursor(const FVector2D& Cursor, const FVector2D& Delta);

	/** Index of the option the cursor is over, of NumOptions, or INDEX_NONE in the middle or with no options. */
	static int32 GetSelection(const FVector2D& Cursor, int32 NumOptions);

	/** Unit direction from the centre of the wheel to an option, Y down the screen. */
	static FVector2D GetDirection(int32 Index, int32 NumOptions);
};
