#pragma once

#include "ArcadeTypes.h"

namespace Arcade
{
	// Provided by the course. S can be before the grid or beyond the first lap.
	float TrackLength();
	float RampLift(const FCar& Car, float Length);
	struct FTrackZone
	{
		float Fraction, Lane;
		bool bPad;
		float Center(float Clock) const
		{
			return bPad ? Lane : Lane + 570.f * FMath::Sin(Clock * 1.75f + Fraction * 20);
		}
	};
	inline constexpr FTrackZone Zones[] = {
		{.053f, -660, true}, {.146f, 0, false}, {.237f, 725, true}, {.342f, -300, false},
		{.448f, -700, true}, {.523f, 350, false}, {.613f, 710, true}, {.758f, 0, false},
		{.854f, -660, true}, {.954f, -250, false}
	};
	const FTrackZone* CrossZone(FCar& Car, float Before, float Clock, float Length);
	FRoadFrame Sample(float S, float Length);

	// The driver and computer cars go through the same handling and collision rules.
	FInput Pilot(const FView& View, int32 Index);
	void Drive(FCar& Car, const FInput& Input, float Dt, float Length, bool bAssist);
	bool Bump(FCar& A, FCar& B, float Length);
}
