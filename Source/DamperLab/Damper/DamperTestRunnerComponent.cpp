// Mechanica: Damper Lab — cruise control, lane-keeping and the automated A/B test sweep.
#include "Damper/DamperTestRunnerComponent.h"
#include "Damper/ParticleDamperComponent.h"
#include "Damper/DamperTelemetryComponent.h"
#include "WheeledVehiclePawn.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

UDamperTestRunnerComponent::UDamperTestRunnerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// before physics, so throttle/steering are used this frame
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UDamperTestRunnerComponent::BeginPlay()
{
	Super::BeginPlay();
	Damper = GetOwner()->FindComponentByClass<UParticleDamperComponent>();
	Telemetry = GetOwner()->FindComponentByClass<UDamperTelemetryComponent>();
	if (AWheeledVehiclePawn* V = Cast<AWheeledVehiclePawn>(GetOwner()))
	{
		Movement = Cast<UChaosWheeledVehicleMovementComponent>(V->GetVehicleMovementComponent());
	}
}

void UDamperTestRunnerComponent::SetCruise(float SpeedKmh)
{
	CruiseKmh = FMath::Max(0.f, SpeedKmh);
	SpeedIntegral = 0.f;
	if (CruiseKmh <= 0.f && Movement)
	{
		Movement->SetThrottleInput(0.f);
		Movement->SetSteeringInput(0.f);
	}
}

void UDamperTestRunnerComponent::ReturnToStart()
{
	AWheeledVehiclePawn* V = Cast<AWheeledVehiclePawn>(GetOwner());
	if (!V) { return; }
	V->SetActorTransform(FTransform(FRotator::ZeroRotator, StartLocation + FVector(0.f, LaneY, 0.f)), false, nullptr, ETeleportType::TeleportPhysics);
	V->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
	V->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	if (Movement)
	{
		Movement->SetThrottleInput(0.f);
		Movement->SetBrakeInput(0.f);
		Movement->SetSteeringInput(0.f);
	}
	if (Damper) { Damper->ResetBeds(); }
	if (Telemetry) { Telemetry->NotifyTeleported(); }
}

void UDamperTestRunnerComponent::DriveCruise(float DeltaTime)
{
	if (!Movement || CruiseKmh <= 0.f) { return; }
	AActor* Car = GetOwner();

	// --- speed: PI controller on forward speed ---
	const float Speed = Movement->GetForwardSpeed() * 0.036f;     // cm/s -> km/h
	const float Err = CruiseKmh - Speed;
	SpeedIntegral = FMath::Clamp(SpeedIntegral + Err * DeltaTime, -40.f, 40.f);
	const float Throttle = FMath::Clamp(0.08f * Err + 0.02f * SpeedIntegral, 0.f, 1.f);
	const float Brake = Err < -4.f ? FMath::Clamp(-0.05f * (Err + 4.f), 0.f, 1.f) : 0.f;
	Movement->SetThrottleInput(Brake > 0.f ? 0.f : Throttle);
	Movement->SetBrakeInput(Brake);

	// --- lane keeping: hold y = 0 and heading +X ---
	const float Y = Car->GetActorLocation().Y - LaneY;            // cm, + = right of the lane centre
	const float Yaw = FRotator::NormalizeAxis(Car->GetActorRotation().Yaw);
	const float LateralVel = Car->GetVelocity().Y;                // cm/s
	const float Steer = -(0.0025f * Y + 0.0006f * LateralVel + 0.03f * Yaw);
	Movement->SetSteeringInput(FMath::Clamp(Steer, -1.f, 1.f));
}

void UDamperTestRunnerComponent::RunSweep()
{
	if (TestSpeedsKmh.Num() == 0) { return; }
	bSettleMode = false;
	LaneY = 0.f;
	SweepRows.Reset();
	SweepStamp = FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"));
	StartRun(0);
}

void UDamperTestRunnerComponent::RunSettleTest()
{
	if (SettleSpeedsKmh.Num() == 0) { return; }
	bSettleMode = true;
	LaneY = SettleLaneY;
	SweepRows.Reset();
	SweepStamp = FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"));
	StartRun(0);
}

void UDamperTestRunnerComponent::StartRun(int32 Index)
{
	RunIndex = Index;
	if (Damper) { Damper->bDamperEnabled = RunDamperOn(Index); }
	SetCruise(0.f);
	ReturnToStart();
	if (Telemetry) { Telemetry->ClearSectionStats(); }
	State = EDamperTestState::Settling;
	StateTimer = 0.f;
	bPastBump = false;
	SettleSumSq = 0.0;
	SettleSamples = 0;
	SettlePeak = 0.f;
	LastAboveThreshold = 0.f;
}

void UDamperTestRunnerComponent::FinishRun()
{
	if (bSettleMode && Damper)
	{
		const float Rms = SettleSamples > 0 ? (float)FMath::Sqrt(SettleSumSq / SettleSamples) : -1.f;
		SweepRows.Add(FString::Printf(TEXT("%s,%.2f,%.1f,%.2f,%.2f,%.0f,%d,%.3f,%.3f,%.3f,%.1f"),
			*SweepLabel, Damper->GapCm, Damper->ParticleMassKg, Damper->Restitution, Damper->FillRatio,
			RunSpeed(RunIndex), RunDamperOn(RunIndex) ? 1 : 0, Rms, SettlePeak,
			bPastBump ? LastAboveThreshold : -1.f, FirstBumpSpeed));
	}
	else if (Telemetry && Damper)
	{
		const bool bOn = RunDamperOn(RunIndex);
		for (int32 s = 0; s < UDamperTelemetryComponent::NumSections(); ++s)
		{
			// the jump is not part of the sweep: a pass ends before the ramp
			if (!UDamperTelemetryComponent::IsTestSection(s) || s == 5) { continue; }
			const float Rms = Telemetry->GetSectionRMS(s, bOn);
			if (Rms < 0.f) { continue; }
			SweepRows.Add(FString::Printf(TEXT("%s,%.2f,%.1f,%.2f,%.2f,%.0f,%d,%s,%.3f,%.3f,%.2f,%.1f"),
				*SweepLabel, Damper->GapCm, Damper->ParticleMassKg, Damper->Restitution, Damper->FillRatio,
				RunSpeed(RunIndex), bOn ? 1 : 0, UDamperTelemetryComponent::SectionName(s),
				Rms, Telemetry->GetSectionPeak(s, bOn), Telemetry->GetSectionSeconds(s, bOn),
				Telemetry->GetSectionMeanSpeed(s, bOn)));
		}
	}

	if (RunIndex + 1 < Speeds().Num() * 2)
	{
		StartRun(RunIndex + 1);
	}
	else
	{
		WriteSweep();
		SetCruise(0.f);
		if (Movement) { Movement->SetBrakeInput(1.f); }
		if (Damper) { Damper->bDamperEnabled = true; }
		State = EDamperTestState::Done;
		StateTimer = 0.f;
	}
}

void UDamperTestRunnerComponent::WriteSweep()
{
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Telemetry");
	IFileManager::Get().MakeDirectory(*Dir, true);
	LastSweepFile = Dir / FString::Printf(TEXT("%s_%s.csv"), bSettleMode ? TEXT("settle") : TEXT("sweep"), *SweepStamp);

	const FString Header = bSettleMode
		? FString(TEXT("label,gap_cm,particle_mass_kg,restitution,fill_ratio,speed_kmh,damper_on,rms_after_bump_ms2,peak_ms2,settle_time_s,speed_at_bump_kmh\n"))
		: FString(TEXT("label,gap_cm,particle_mass_kg,restitution,fill_ratio,speed_kmh,damper_on,section,rms_ms2,peak_ms2,seconds,mean_speed_kmh\n"));
	FString Out = Header;
	for (const FString& R : SweepRows) { Out += R; Out += TEXT("\n"); }
	FFileHelper::SaveStringToFile(Out, *LastSweepFile);
	UE_LOG(LogTemp, Log, TEXT("Damper sweep saved: %s"), *FPaths::ConvertRelativePathToFull(LastSweepFile));
	if (Telemetry)
	{
		Telemetry->StatusMessage = FString::Printf(TEXT("Sweep saved: %s"), *FPaths::GetCleanFilename(LastSweepFile));
		Telemetry->StatusTime = GetWorld()->GetTimeSeconds();
	}
}

FString UDamperTestRunnerComponent::GetStatusLine() const
{
	const int32 Total = Speeds().Num() * 2;
	switch (State)
	{
	case EDamperTestState::Settling:
	case EDamperTestState::Driving:
		return FString::Printf(TEXT("%s  %d / %d   %.0f km/h   damper %s"), bSettleMode ? TEXT("SETTLE TEST") : TEXT("AUTO TEST"), RunIndex + 1, Total, RunSpeed(RunIndex), RunDamperOn(RunIndex) ? TEXT("ON") : TEXT("OFF"));
	case EDamperTestState::Done:
		return StateTimer < 8.f ? FString(TEXT("AUTO TEST complete")) : FString();
	default:
		return CruiseKmh > 0.f ? FString::Printf(TEXT("CRUISE  %.0f km/h"), CruiseKmh) : FString();
	}
}

void UDamperTestRunnerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	StateTimer += DeltaTime;

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const bool bLocal = PC && PC->GetPawn() == GetOwner();

	// ---- keys ----
	if (bLocal)
	{
		if (PC->WasInputKeyJustPressed(EKeys::F9)) { RunSweep(); }
		if (PC->WasInputKeyJustPressed(EKeys::K))  { RunSettleTest(); }
		if (!IsSweepRunning())
		{
			if (PC->WasInputKeyJustPressed(EKeys::One))   { SetCruise(20.f); }
			if (PC->WasInputKeyJustPressed(EKeys::Two))   { SetCruise(40.f); }
			if (PC->WasInputKeyJustPressed(EKeys::Three)) { SetCruise(60.f); }
			if (PC->WasInputKeyJustPressed(EKeys::Four))  { SetCruise(80.f); }
			if (PC->WasInputKeyJustPressed(EKeys::B))     { SetCruise(0.f); LaneY = 0.f; ReturnToStart(); }
			if (CruiseKmh > 0.f && (PC->WasInputKeyJustPressed(EKeys::W) || PC->WasInputKeyJustPressed(EKeys::S)))
			{
				SetCruise(0.f);
			}
		}
		else if (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::S))
		{
			// abort the sweep
			State = EDamperTestState::Idle;
			SetCruise(0.f);
		}
	}

	// ---- sweep state machine ----
	switch (State)
	{
	case EDamperTestState::Settling:
		if (Movement) { Movement->SetBrakeInput(1.f); Movement->SetThrottleInput(0.f); }
		if (StateTimer > 1.5f)
		{
			if (Movement) { Movement->SetBrakeInput(0.f); }
			SetCruise(RunSpeed(RunIndex));
			State = EDamperTestState::Driving;
			StateTimer = 0.f;
		}
		break;

	case EDamperTestState::Driving:
		DriveCruise(DeltaTime);
		if (bSettleMode)
		{
			const float X = GetOwner()->GetActorLocation().X;
			if (!bPastBump && X > SettleBumpX)
			{
				// front axle has reached the bump: start the clock
				bPastBump = true;
				BumpTime = StateTimer;
				FirstBumpSpeed = Movement ? Movement->GetForwardSpeed() * 0.036f : 0.f;
			}
			if (bPastBump && Telemetry)
			{
				const float A = Telemetry->GetCurrentAccel();
				const float T = StateTimer - BumpTime;
				SettleSumSq += (double)A * A;
				++SettleSamples;
				SettlePeak = FMath::Max(SettlePeak, FMath::Abs(A));
				if (FMath::Abs(A) > SettleThreshold) { LastAboveThreshold = T; }
				if (T >= SettleWindowSeconds) { FinishRun(); }
			}
			else if (StateTimer > 60.f) { FinishRun(); }
		}
		else if (GetOwner()->GetActorLocation().X > EndX) { FinishRun(); }
		// safety: a pass that takes far too long (stuck, flipped) is skipped
		else if (StateTimer > 90.f) { FinishRun(); }
		break;

	case EDamperTestState::Done:
		if (StateTimer > 2.f && Movement) { Movement->SetBrakeInput(0.f); State = EDamperTestState::Idle; }
		break;

	default:
		DriveCruise(DeltaTime);
		break;
	}
}
