#include "Game/FPSWheel.h"

FVector2D FFPSWheel::MoveCursor(const FVector2D& Cursor, const FVector2D& Delta)
{
	return (Cursor + Delta).GetClampedToMaxSize(CursorRadius);
}

int32 FFPSWheel::GetSelection(const FVector2D& Cursor, int32 NumOptions)
{
	if (NumOptions <= 0 || Cursor.SizeSquared() < FMath::Square(DeadZone))
	{
		return INDEX_NONE;
	}
	// Degrees clockwise from straight up; each option owns the slice centred on it.
	const double Slice = 360.0 / NumOptions;
	const double Degrees = FMath::RadiansToDegrees(FMath::Atan2(Cursor.X, -Cursor.Y));
	return FMath::FloorToInt32(FMath::Fmod(Degrees + 360.0 + Slice * 0.5, 360.0) / Slice) % NumOptions;
}

FVector2D FFPSWheel::GetDirection(int32 Index, int32 NumOptions)
{
	const double Radians = FMath::DegreesToRadians(Index * 360.0 / FMath::Max(NumOptions, 1));
	return FVector2D(FMath::Sin(Radians), -FMath::Cos(Radians));
}
