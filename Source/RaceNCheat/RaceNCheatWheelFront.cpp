// Copyright Epic Games, Inc. All Rights Reserved.

#include "RaceNCheatWheelFront.h"
#include "UObject/ConstructorHelpers.h"

URaceNCheatWheelFront::URaceNCheatWheelFront()
{
	AxleType = EAxleType::Front;
	bAffectedBySteering = true;
	MaxSteerAngle = 40.f;
}