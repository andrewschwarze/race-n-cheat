// Copyright Epic Games, Inc. All Rights Reserved.

#include "RaceNCheatWheelRear.h"
#include "UObject/ConstructorHelpers.h"

URaceNCheatWheelRear::URaceNCheatWheelRear()
{
	AxleType = EAxleType::Rear;
	bAffectedByHandbrake = true;
	bAffectedByEngine = true;
}