// Copyright Epic Games, Inc. All Rights Reserved.

#include "DamperLabWheelRear.h"
#include "UObject/ConstructorHelpers.h"

UDamperLabWheelRear::UDamperLabWheelRear()
{
	AxleType = EAxleType::Rear;
	bAffectedByHandbrake = true;
	bAffectedByEngine = true;
}