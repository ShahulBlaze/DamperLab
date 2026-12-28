// Mechanica: Damper Lab — particle (impact) damper model for a Chaos wheeled vehicle.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ParticleDamperComponent.generated.h"

class UPrimitiveComponent;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/** One damper container mounted on the chassis above a wheel. */
USTRUCT(BlueprintType)
struct FDamperCorner
{
	GENERATED_BODY()

	/** Bone the container sits above (e.g. PhysWheel_FL). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Damper")
	FName BoneName;

	/** Particle-bed position relative to the container centre, along chassis up (cm). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Damper")
	float ParticleOffset = 0.f;

	/** Container centre in the chassis mesh's component space (fixed to the sprung mass). */
	FVector LocalMount = FVector::ZeroVector;

	/** Particle-bed vertical velocity in world space (cm/s). */
	float ParticleVelocity = 0.f;
	/** Container height last step (world cm along up), for velocity. */
	float ContainerHeight = 0.f;
	float ContainerVelocity = 0.f;
	bool bInitialised = false;

	/** Impacts and energy since BeginPlay (for telemetry). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Damper")
	int32 Impacts = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Damper")
	float EnergyDissipatedJ = 0.f;
};

/**
 * Particle damper: a sealed container partly filled with steel balls, bolted to the chassis.
 * When the chassis vibrates, the particle bed lifts off, flies across the gap and hits the
 * container wall. Each impact is inelastic (coefficient of restitution e), so kinetic energy
 * leaves the system and the vibration dies out faster.
 *
 * The bed is modelled as one lumped mass per container (the classic impact-damper model),
 * with an effective restitution that drops as the fill ratio rises (more particle-particle
 * friction and collisions inside the bed). Integration runs in fixed sub-steps inside Tick.
 */
UCLASS(ClassGroup=(Mechanica), meta=(BlueprintSpawnableComponent))
class UParticleDamperComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UParticleDamperComponent();

	/** Master switch: false = standard suspension only, true = suspension + particle dampers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damper")
	bool bDamperEnabled = true;

	/** Total particle mass in each container (kg). ~5-10 % of the corner's sprung mass is typical. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damper", meta=(ClampMin="0.1", Units="kg"))
	float ParticleMassKg = 25.f;

	/** Free travel of the particle bed inside the container (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damper", meta=(ClampMin="0.1", Units="cm"))
	float GapCm = 3.f;

	/** Ball-to-wall coefficient of restitution (steel on steel ≈ 0.6-0.8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damper", meta=(ClampMin="0", ClampMax="1"))
	float Restitution = 0.6f;

	/** How full the container is (0-1). Higher fill = more inter-particle losses, less free flight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damper", meta=(ClampMin="0.05", ClampMax="0.95"))
	float FillRatio = 0.6f;

	/** Container height above the wheel bone (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damper", meta=(Units="cm"))
	float MountHeightCm = 62.f;

	/** How far the container sits from the centreline, as a fraction of the wheel's track (0 = centre, 1 = over the tyre). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damper", meta=(ClampMin="0", ClampMax="1"))
	float InboardFraction = 0.55f;

	/** Moves the containers towards the middle of the car along its length (fraction of the wheelbase). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damper", meta=(ClampMin="0", ClampMax="0.5"))
	float LengthwiseInset = 0.08f;

	/** Integration sub-step (s). */
	UPROPERTY(EditAnywhere, Category="Damper|Advanced", meta=(ClampMin="0.0002", ClampMax="0.01"))
	float SubStep = 0.001f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Damper")
	TArray<FDamperCorner> Corners;

	// ---- visuals: an open cage with steel balls above each wheel ----

	/** Draw the containers and balls. */
	UPROPERTY(EditAnywhere, Category="Damper|Visuals")
	bool bShowContainers = true;

	/** Balls drawn per container (cosmetic; the physics uses the lumped bed mass). */
	UPROPERTY(EditAnywhere, Category="Damper|Visuals", meta=(ClampMin="1", ClampMax="40"))
	int32 VisibleBalls = 14;

	/** Container inner radius (cm). */
	UPROPERTY(EditAnywhere, Category="Damper|Visuals", meta=(Units="cm"))
	float ContainerRadiusCm = 11.f;

	/** Multiplies the drawn particle travel so it reads on camera (1 = true scale). */
	UPROPERTY(EditAnywhere, Category="Damper|Visuals", meta=(ClampMin="1", ClampMax="5"))
	float VisualTravelScale = 2.f;

	UPROPERTY(EditAnywhere, Category="Damper|Visuals")
	TObjectPtr<UMaterialInterface> CageMaterial;

	UPROPERTY(EditAnywhere, Category="Damper|Visuals")
	TObjectPtr<UMaterialInterface> BallMaterial;

	/** Colours used when no material is assigned (tints the engine's basic shape material). */
	UPROPERTY(EditAnywhere, Category="Damper|Visuals")
	FLinearColor CageColour = FLinearColor(0.035f, 0.037f, 0.042f);

	UPROPERTY(EditAnywhere, Category="Damper|Visuals")
	FLinearColor BallColour = FLinearColor(0.42f, 0.27f, 0.06f);

	UPROPERTY(EditAnywhere, Category="Damper|Visuals")
	FLinearColor BracketColour = FLinearColor(0.85f, 0.32f, 0.05f);

	/** Restitution actually used, after the fill-ratio correction. */
	UFUNCTION(BlueprintPure, Category="Damper")
	float GetEffectiveRestitution() const;

	/** World location of a corner's container centre. */
	UFUNCTION(BlueprintPure, Category="Damper")
	FVector GetCornerLocation(int32 Index) const;

	UFUNCTION(BlueprintCallable, Category="Damper")
	void ToggleDamper() { bDamperEnabled = !bDamperEnabled; }

	/** Put every particle bed back at rest on its container floor (after a teleport). */
	UFUNCTION(BlueprintCallable, Category="Damper")
	void ResetBeds() { for (FDamperCorner& C : Corners) { C.bInitialised = false; } }

	UFUNCTION(BlueprintPure, Category="Damper")
	float GetTotalEnergyDissipated() const;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY()
	TObjectPtr<UPrimitiveComponent> Body;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseShapeMaterial;

	/** One ball set per corner. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> BallSets;

	/** Fixed scatter pattern for the balls inside a bed (x, y in the container plane, z = layer). */
	TArray<FVector> BallPattern;

	void BuildVisuals();
	void UpdateVisuals();
	UStaticMeshComponent* AddPart(const FVector& LocalPos, const FVector& Scale, UStaticMesh* Mesh, UMaterialInterface* Mat);
	UMaterialInterface* MakeTint(UMaterialInterface* Assigned, const FLinearColor& Colour);
	float BedHeightCm() const;
};
