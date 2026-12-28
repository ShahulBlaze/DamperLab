// Copyright Epic Games, Inc. All Rights Reserved.

#include "DamperLabWheelFront.h"
#include "UObject/ConstructorHelpers.h"

UDamperLabWheelFront::UDamperLabWheelFront()
{
	AxleType = EAxleType::Front;
	bAffectedBySteering = true;
	MaxSteerAngle = 40.f;
}