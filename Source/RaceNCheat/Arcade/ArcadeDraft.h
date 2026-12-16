#pragma once

#include "ArcadeTypes.h"

namespace Arcade
{
	struct FDraft
	{
		TMap<FName, int32> Ranks;
		void Deal(FView& View, FRandomStream& Random);
		void Choose(FView& View, int32 Index);
		void Remove(FCar& Car, FName Id);

	private:
		FName Offer[3];
		void Rebuild(FCar& Car) const;
	};
}
