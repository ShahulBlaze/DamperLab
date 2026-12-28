// Mechanica: Damper Lab — chassis vibration telemetry, per-section comparison and CSV export.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DamperTelemetryComponent.generated.h"

class UParticleDamperComponent;
class UPrimitiveComponent;
class UDamperHUDWidget;

/** One point of the live graph. */
struct FTelemetrySample
{
	float Time = 0.f;
	float Accel = 0.f;      // chassis vertical acceleration (m/s²), low-pass filtered
	bool bDamperOn = false;
};

/**
 * Measures how hard the chassis is being shaken and keeps the numbers needed to compare
 * "standard suspension" against "suspension + particle dampers" on every test section.
 *
 * Ride harshness = RMS of the chassis vertical acceleration (the usual comfort metric in
 * vehicle testing). Stats are only gathered while the car is moving, so idling does not
 * dilute them.
 */
UCLASS(ClassGroup=(Mechanica), meta=(BlueprintSpawnableComponent))
class UDamperTelemetryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDamperTelemetryComponent();

	/** Length of the live graph and the rolling RMS (s). */
	UPROPERTY(EditAnywhere, Category="Telemetry", meta=(ClampMin="1", ClampMax="30", Units="s"))
	float WindowSeconds = 5.f;

	/** Low-pass cutoff for the acceleration signal (Hz); removes frame-to-frame noise. */
	UPROPERTY(EditAnywhere, Category="Telemetry", meta=(ClampMin="2", ClampMax="120", Units="Hz"))
	float FilterCutoffHz = 25.f;

	/** Ignore samples below this speed (km/h). */
	UPROPERTY(EditAnywhere, Category="Telemetry", meta=(Units="km/h"))
	float MinSpeedKmh = 8.f;

	/** Show the on-screen telemetry panel. */
	UPROPERTY(EditAnywhere, Category="Telemetry")
	bool bShowHUD = true;

	// ---- read by the HUD ----
	const TArray<FTelemetrySample>& GetHistory() const { return History; }
	float GetElapsed() const { return Elapsed; }
	float GetCurrentAccel() const { return FilteredAccel; }
	float GetWindowRMS() const;
	float GetImpactsPerSecond() const { return ImpactRate; }
	float GetSpeedKmh() const { return SpeedKmh; }
	int32 GetSectionIndex() const { return Section; }
	bool IsDamperOn() const;
	float GetEnergyDissipated() const;

	/** Track sections, in driving order (index 0 = run-up before the start line). */
	static int32 NumSections() { return 8; }
	static const TCHAR* SectionName(int32 Index);
	/** Sections that appear in the comparison table. */
	static bool IsTestSection(int32 Index) { return Index >= 1 && Index <= 5; }

	/** RMS vertical acceleration on a section with the damper off/on; < 0 if not driven yet. */
	float GetSectionRMS(int32 Index, bool bDamperOn) const;

	float GetSectionPeak(int32 Index, bool bDamperOn) const;
	float GetSectionSeconds(int32 Index, bool bDamperOn) const;
	float GetSectionMeanSpeed(int32 Index, bool bDamperOn) const;

	/** Clear only the comparison table (keeps the CSV recording). Used by the test runner per pass. */
	void ClearSectionStats();

	/** Call after teleporting the car, so the jump in velocity is not read as a huge acceleration. */
	void NotifyTeleported();

	/** Write the recorded run to Saved/Telemetry/*.csv. Returns the file path ("" on failure). */
	UFUNCTION(BlueprintCallable, Category="Telemetry")
	FString SaveCSV();

	/** Clear the recording and the comparison table. */
	UFUNCTION(BlueprintCallable, Category="Telemetry")
	void ResetRun();

	/** Status line for the HUD (e.g. "Saved run_...csv"), and when it was set. */
	FString StatusMessage;
	float StatusTime = -100.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY()
	TObjectPtr<UPrimitiveComponent> Body;

	UPROPERTY()
	TObjectPtr<UParticleDamperComponent> Damper;

	UPROPERTY()
	TObjectPtr<UDamperHUDWidget> HUD;

	TArray<FTelemetrySample> History;
	float Elapsed = 0.f;
	float PrevVelZ = 0.f;
	bool bHasPrev = false;
	float FilteredAccel = 0.f;
	float SpeedKmh = 0.f;
	int32 Section = 0;

	// impacts per second, measured over 0.5 s windows
	int32 RateImpactsStart = 0;
	float RateTimer = 0.f;
	float ImpactRate = 0.f;

	// per section, per mode: sum of a² · dt and time (for time-weighted RMS)
	double SumSq[8][2] = {};
	double Seconds[8][2] = {};
	double SpeedTime[8][2] = {};
	float Peak[8][2] = {};
	int32 SavedRowCount = 0;   // CSV rows already written, so EndPlay does not save a duplicate

	TArray<FString> CsvRows;

	int32 TotalImpacts() const;
	int32 SectionFromLocation(const FVector& Loc) const;
};
