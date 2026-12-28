// Mechanica: Damper Lab — chassis vibration telemetry.
#include "Damper/DamperTelemetryComponent.h"
#include "Damper/ParticleDamperComponent.h"
#include "Damper/DamperHUDWidget.h"
#include "WheeledVehiclePawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Blueprint/UserWidget.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Engine/World.h"

UDamperTelemetryComponent::UDamperTelemetryComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

const TCHAR* UDamperTelemetryComponent::SectionName(int32 Index)
{
	static const TCHAR* Names[] = { TEXT("Run-up"), TEXT("Calibration"), TEXT("Washboard"), TEXT("Speed bumps"), TEXT("Twist bumps"), TEXT("Jump"), TEXT("Run-off"), TEXT("Settle lane") };
	return (Index >= 0 && Index < NumSections()) ? Names[Index] : TEXT("?");
}

int32 UDamperTelemetryComponent::SectionFromLocation(const FVector& Loc) const
{
	// the settle-test lane runs parallel to the main lane, 20 m to the right
	if (Loc.Y > 1200.f) { return 7; }
	const float X = Loc.X;
	// boundaries match Scripts/build_proving_ground.py (cm along +X)
	if (X < 0.f)      { return 0; }
	if (X < 3000.f)   { return 1; }
	if (X < 7500.f)   { return 2; }
	if (X < 11500.f)  { return 3; }
	if (X < 16000.f)  { return 4; }
	if (X < 22000.f)  { return 5; }
	return 6;
}

bool UDamperTelemetryComponent::IsDamperOn() const
{
	return Damper && Damper->bDamperEnabled;
}

float UDamperTelemetryComponent::GetEnergyDissipated() const
{
	return Damper ? Damper->GetTotalEnergyDissipated() : 0.f;
}

int32 UDamperTelemetryComponent::TotalImpacts() const
{
	int32 N = 0;
	if (Damper) { for (const FDamperCorner& C : Damper->Corners) { N += C.Impacts; } }
	return N;
}

float UDamperTelemetryComponent::GetWindowRMS() const
{
	if (History.Num() < 2) { return 0.f; }
	double Sum = 0.0;
	for (const FTelemetrySample& S : History) { Sum += S.Accel * S.Accel; }
	return (float)FMath::Sqrt(Sum / History.Num());
}

float UDamperTelemetryComponent::GetSectionRMS(int32 Index, bool bDamperOn) const
{
	if (Index < 0 || Index >= NumSections()) { return -1.f; }
	const int32 M = bDamperOn ? 1 : 0;
	// need at least half a second of driving on the section to report a number
	if (Seconds[Index][M] < 0.5) { return -1.f; }
	return (float)FMath::Sqrt(SumSq[Index][M] / Seconds[Index][M]);
}

float UDamperTelemetryComponent::GetSectionPeak(int32 Index, bool bDamperOn) const
{
	return (Index >= 0 && Index < NumSections()) ? Peak[Index][bDamperOn ? 1 : 0] : 0.f;
}

float UDamperTelemetryComponent::GetSectionSeconds(int32 Index, bool bDamperOn) const
{
	return (Index >= 0 && Index < NumSections()) ? (float)Seconds[Index][bDamperOn ? 1 : 0] : 0.f;
}

float UDamperTelemetryComponent::GetSectionMeanSpeed(int32 Index, bool bDamperOn) const
{
	if (Index < 0 || Index >= NumSections()) { return 0.f; }
	const int32 M = bDamperOn ? 1 : 0;
	return Seconds[Index][M] > 0.0 ? (float)(SpeedTime[Index][M] / Seconds[Index][M]) : 0.f;
}

void UDamperTelemetryComponent::ClearSectionStats()
{
	FMemory::Memzero(SumSq, sizeof(SumSq));
	FMemory::Memzero(Seconds, sizeof(Seconds));
	FMemory::Memzero(SpeedTime, sizeof(SpeedTime));
	FMemory::Memzero(Peak, sizeof(Peak));
}

void UDamperTelemetryComponent::NotifyTeleported()
{
	bHasPrev = false;
	FilteredAccel = 0.f;
}

void UDamperTelemetryComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AWheeledVehiclePawn* Vehicle = Cast<AWheeledVehiclePawn>(GetOwner()))
	{
		Body = Vehicle->GetMesh();
	}
	Damper = GetOwner()->FindComponentByClass<UParticleDamperComponent>();
	RateImpactsStart = TotalImpacts();
	ResetRun();
}

void UDamperTelemetryComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	// keep the data from every session, even if the player forgot to press L
	if (CsvRows.Num() - SavedRowCount > 200) { SaveCSV(); }
	if (HUD) { HUD->RemoveFromParent(); HUD = nullptr; }
	Super::EndPlay(Reason);
}

void UDamperTelemetryComponent::ResetRun()
{
	History.Reset();
	CsvRows.Reset();
	SavedRowCount = 0;
	Elapsed = 0.f;
	ClearSectionStats();
	StatusMessage = TEXT("New run started");
	StatusTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
}

FString UDamperTelemetryComponent::SaveCSV()
{
	if (CsvRows.Num() == 0) { return FString(); }

	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Telemetry");
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString File = Dir / FString::Printf(TEXT("run_%s.csv"), *FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));

	FString Out = TEXT("time_s,x_m,speed_kmh,accel_vert_ms2,damper_on,section,impacts_total,energy_J\n");
	for (const FString& Row : CsvRows) { Out += Row; Out += TEXT("\n"); }

	if (FFileHelper::SaveStringToFile(Out, *File))
	{
		SavedRowCount = CsvRows.Num();
		StatusMessage = FString::Printf(TEXT("Saved %s (%d rows)"), *FPaths::GetCleanFilename(File), CsvRows.Num());
		StatusTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		UE_LOG(LogTemp, Log, TEXT("Telemetry saved: %s"), *FPaths::ConvertRelativePathToFull(File));
		return File;
	}
	StatusMessage = TEXT("Could not save telemetry");
	return FString();
}

void UDamperTelemetryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Body || DeltaTime <= 0.f) { return; }

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const bool bLocal = PC && PC->GetPawn() == GetOwner();

	// HUD: create once the car is possessed by the local player
	if (bShowHUD && bLocal && !HUD)
	{
		HUD = CreateWidget<UDamperHUDWidget>(PC, UDamperHUDWidget::StaticClass());
		if (HUD)
		{
			HUD->Telemetry = this;
			HUD->AddToViewport(5);
		}
	}

	// L = save run, N = new run
	if (bLocal)
	{
		if (PC->WasInputKeyJustPressed(EKeys::L)) { SaveCSV(); }
		if (PC->WasInputKeyJustPressed(EKeys::N)) { ResetRun(); }
	}

	// ---- signals ----
	const FVector Vel = Body->GetPhysicsLinearVelocity();
	SpeedKmh = Vel.Size2D() * 0.036f;                       // cm/s -> km/h
	const float VelZ = Vel.Z / 100.f;                        // m/s
	float RawAccel = 0.f;
	if (bHasPrev) { RawAccel = (VelZ - PrevVelZ) / DeltaTime; }
	PrevVelZ = VelZ;
	bHasPrev = true;

	// first-order low-pass filter
	const float RC = 1.f / (2.f * PI * FilterCutoffHz);
	const float Alpha = DeltaTime / (DeltaTime + RC);
	FilteredAccel += Alpha * (RawAccel - FilteredAccel);

	Elapsed += DeltaTime;
	const bool bOn = IsDamperOn();
	Section = SectionFromLocation(GetOwner()->GetActorLocation());

	// impacts per second
	RateTimer += DeltaTime;
	if (RateTimer >= 0.5f)
	{
		const int32 Now = TotalImpacts();
		ImpactRate = (Now - RateImpactsStart) / RateTimer;
		RateImpactsStart = Now;
		RateTimer = 0.f;
	}

	// ---- live graph ----
	History.Add({ Elapsed, FilteredAccel, bOn });
	const float Cutoff = Elapsed - WindowSeconds;
	int32 Drop = 0;
	while (Drop < History.Num() && History[Drop].Time < Cutoff) { ++Drop; }
	if (Drop > 0) { History.RemoveAt(0, Drop, EAllowShrinking::No); }

	// ---- comparison table and CSV (only while actually driving) ----
	if (SpeedKmh >= MinSpeedKmh)
	{
		const int32 M = bOn ? 1 : 0;
		SumSq[Section][M] += (double)FilteredAccel * FilteredAccel * DeltaTime;
		Seconds[Section][M] += DeltaTime;
		SpeedTime[Section][M] += (double)SpeedKmh * DeltaTime;
		Peak[Section][M] = FMath::Max(Peak[Section][M], FMath::Abs(FilteredAccel));

		CsvRows.Add(FString::Printf(TEXT("%.3f,%.2f,%.1f,%.3f,%d,%s,%d,%.2f"),
			Elapsed, GetOwner()->GetActorLocation().X / 100.f, SpeedKmh, FilteredAccel,
			bOn ? 1 : 0, SectionName(Section), TotalImpacts(), GetEnergyDissipated()));
	}
}
