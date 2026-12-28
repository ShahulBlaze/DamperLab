// Copyright Epic Games, Inc. All Rights Reserved.

#include "DamperLabGameMode.h"
#include "DamperLabPlayerController.h"

ADamperLabGameMode::ADamperLabGameMode()
{
	PlayerControllerClass = ADamperLabPlayerController::StaticClass();
}
