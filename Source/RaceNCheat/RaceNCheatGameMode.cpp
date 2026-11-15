// Copyright Epic Games, Inc. All Rights Reserved.

#include "RaceNCheatGameMode.h"
#include "RaceNCheatPlayerController.h"

ARaceNCheatGameMode::ARaceNCheatGameMode()
{
	PlayerControllerClass = ARaceNCheatPlayerController::StaticClass();
}
