// Mechanica: Damper Lab — cruise control, lane-keeping and the automated A/B test sweep.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DamperTestRunnerComponent.generated.h"

class UParticleDamperComponent;
class UDamperTelemetryComponent;
class UChaosWheeledVehicleMovementComponent;

UENUM()
enum class EDamperTestState : uint8
{
	Idle,
	Settling,   // just teleported to the start line, waiting for the car to come to rest
	Driving,    // cruise control + lane keeping to the end of the test sections
	Done
};

/**
 * Makes test passes repeatable, like a proving-ground driver robot:
 *  - keys 1-4 hold 20/40/60/80 km/h and keep the car on the lane centre; W or S cancels
 *  - B returns the car to the start line
 *  - F9 runs the full sweep: every speed in TestSpeedsKmh, damper OFF then ON, and writes
 *    one RMS / peak row per section to Saved/Telemetry/sweep_*.csv
 */
UCLASS(ClassGroup=(Mechanica), meta=(BlueprintSpawnableComponent))
class UDamperTestRunnerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDamperTestRunnerComponent();

	/** Speeds used by the sweep (km/h). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Test")
	TArray<float> TestSpeedsKmh = { 20.f, 40.f, 60.f, 80.f };

	/** Start line (world cm) — 72 m before the washboard so the car is at speed when it arrives. */
	UPROPERTY(EditAnywhere, Category="Test")
	FVector StartLocation = FVector(-4000.f, 0.f, 80.f);

	/** A pass ends here (world X, cm) — after the twist bumps, before the jump. */
	UPROPERTY(EditAnywhere, Category="Test")
	float EndX = 15800.f;

	/** Label written into the sweep file (e.g. "baseline", "gap 5 cm"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Test")
	FString SweepLabel = TEXT("baseline");

	// ---- single-bump settle test (lane B, y = SettleLaneY) ----

	/** Speeds for the settle test (km/h). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Test|Settle")
	TArray<float> SettleSpeedsKmh = { 20.f, 40.f, 60.f };

	/** Lateral position of the settle lane (cm). */
	UPROPERTY(EditAnywhere, Category="Test|Settle")
	float SettleLaneY = 2000.f;

	/** World X of the single bump on the settle lane (cm). */
	UPROPERTY(EditAnywhere, Category="Test|Settle")
	float SettleBumpX = 2000.f;

	/** How long after the bump to measure (s). */
	UPROPERTY(EditAnywhere, Category="Test|Settle", meta=(Units="s"))
	float SettleWindowSeconds = 4.f;

	/** The chassis counts as settled once |accel| stays below this (m/s²). */
	UPROPERTY(EditAnywhere, Category="Test|Settle")
	float SettleThreshold = 0.5f;

	/** Run the single-bump settle test: each speed, damper OFF then ON (also bound to K). */
	UFUNCTION(BlueprintCallable, Category="Test")
	void RunSettleTest();

	/** Start the automated sweep (also bound to F9). */
	UFUNCTION(BlueprintCallable, Category="Test")
	void RunSweep();

	/** Hold a speed with lane keeping (0 = off). */
	UFUNCTION(BlueprintCallable, Category="Test")
	void SetCruise(float SpeedKmh);

	UFUNCTION(BlueprintCallable, Category="Test")
	void ReturnToStart();

	UFUNCTION(BlueprintPure, Category="Test")
	bool IsSweepRunning() const { return State == EDamperTestState::Settling || State == EDamperTestState::Driving; }

	float GetCruiseTarget() const { return CruiseKmh; }
	/** One-line status for the HUD ("" when idle). */
	FString GetStatusLine() const;

	/** Path of the last sweep file written. */
	UPROPERTY(BlueprintReadOnly, Category="Test")
	FString LastSweepFile;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY()
	TObjectPtr<UParticleDamperComponent> Damper;
	UPROPERTY()
	TObjectPtr<UDamperTelemetryComponent> Telemetry;
	UPROPERTY()
	TObjectPtr<UChaosWheeledVehicleMovementComponent> Movement;

	float CruiseKmh = 0.f;
	float LaneY = 0.f;           // lane centre the lane-keeper holds

	bool bSettleMode = false;
	bool bPastBump = false;
	float BumpTime = 0.f;
	float SettleTime = 0.f;
	double SettleSumSq = 0.0;
	int32 SettleSamples = 0;
	float SettlePeak = 0.f;
	float LastAboveThreshold = 0.f;
	float FirstBumpSpeed = 0.f;
	float SpeedIntegral = 0.f;

	EDamperTestState State = EDamperTestState::Idle;
	int32 RunIndex = 0;        // 0 .. 2*speeds-1 ; even = damper OFF, odd = ON
	float StateTimer = 0.f;
	TArray<FString> SweepRows;
	FString SweepStamp;

	void StartRun(int32 Index);
	void FinishRun();
	void WriteSweep();
	void DriveCruise(float DeltaTime);
	const TArray<float>& Speeds() const { return bSettleMode ? SettleSpeedsKmh : TestSpeedsKmh; }
	float RunSpeed(int32 Index) const { return Speeds().IsValidIndex(Index / 2) ? Speeds()[Index / 2] : 0.f; }
	bool RunDamperOn(int32 Index) const { return (Index % 2) == 1; }
};
