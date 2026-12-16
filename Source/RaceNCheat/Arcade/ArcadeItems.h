#pragma once

#include "ArcadeTypes.h"

namespace Arcade
{
	struct FThing
	{
		EItem Type = EItem::None;
		float S = 0, X = 0;
		int32 Owner = -1;
		// Boxes count up from a negative respawn delay. Active items count down.
		float Life = 1;
		bool IsVisible() const { return Life > 0; }
	};

	struct FBurst
	{
		float S, X, Life;
		EItem Type;
		float Radius = 500;
	};

	struct FItems
	{
		TArray<FThing> Things;
		TArray<FBurst> Bursts;
		void Reset(float Length);
		void Tick(FView& View, const FInput* Inputs, float Dt, TFunctionRef<void(ECue)> Sound);
	};
}
