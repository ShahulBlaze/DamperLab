// Mechanica: Damper Lab — particle (impact) damper model.
#include "Damper/ParticleDamperComponent.h"
#include "WheeledVehiclePawn.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"

UParticleDamperComponent::UParticleDamperComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// run after physics so we read this frame's chassis motion
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sph(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cub(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CylinderMesh = Cyl.Object;
	SphereMesh = Sph.Object;
	CubeMesh = Cub.Object;
	BaseShapeMaterial = Mat.Object;
}

float UParticleDamperComponent::GetEffectiveRestitution() const
{
	// A fuller bed loses more energy internally (particle-particle friction and impacts),
	// so it behaves like a less elastic single mass. Linear blend, typical of lumped models.
	return Restitution * (1.f - 0.6f * FillRatio);
}

FVector UParticleDamperComponent::GetCornerLocation(int32 Index) const
{
	if (!Body || !Corners.IsValidIndex(Index)) { return FVector::ZeroVector; }
	// the container is bolted to the chassis, so it follows the sprung mass, not the wheel
	return Body->GetComponentTransform().TransformPosition(Corners[Index].LocalMount);
}

float UParticleDamperComponent::GetTotalEnergyDissipated() const
{
	float Sum = 0.f;
	for (const FDamperCorner& C : Corners) { Sum += C.EnergyDissipatedJ; }
	return Sum;
}

void UParticleDamperComponent::BeginPlay()
{
	Super::BeginPlay();

	AWheeledVehiclePawn* Vehicle = Cast<AWheeledVehiclePawn>(GetOwner());
	if (!Vehicle) { return; }
	Body = Vehicle->GetMesh();

	// one container above every wheel
	Corners.Reset();
	if (UChaosWheeledVehicleMovementComponent* Move = Cast<UChaosWheeledVehicleMovementComponent>(Vehicle->GetVehicleMovementComponent()))
	{
		for (const FChaosWheelSetup& Setup : Move->WheelSetups)
		{
			FDamperCorner& C = Corners.AddDefaulted_GetRef();
			C.BoneName = Setup.BoneName;
			const USkeletalMeshComponent* Mesh = Cast<USkeletalMeshComponent>(Body);
			const FVector BoneLocal = Mesh ? Mesh->GetSocketTransform(Setup.BoneName, RTS_Component).GetLocation() : FVector::ZeroVector;
			// pull the container in from the wheel towards the chassis centreline (Y) and
			// slightly towards the middle of the car (X), so it sits on the roll-cage frame
			C.LocalMount = FVector(BoneLocal.X * (1.f - LengthwiseInset), BoneLocal.Y * InboardFraction, BoneLocal.Z + MountHeightCm);
		}
	}

	BuildVisuals();
}

float UParticleDamperComponent::BedHeightCm() const
{
	// enough layers of balls to hold VisibleBalls, scaled by the fill ratio for the look
	const float BallD = ContainerRadiusCm * 0.55f;
	const int32 PerLayer = 7;
	const int32 Layers = FMath::Max(1, FMath::CeilToInt(VisibleBalls / (float)PerLayer));
	return Layers * BallD;
}

UMaterialInterface* UParticleDamperComponent::MakeTint(UMaterialInterface* Assigned, const FLinearColor& Colour)
{
	if (Assigned) { return Assigned; }
	if (!BaseShapeMaterial) { return nullptr; }
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseShapeMaterial, this);
	MID->SetVectorParameterValue(TEXT("Color"), Colour);
	return MID;
}

UStaticMeshComponent* UParticleDamperComponent::AddPart(const FVector& LocalPos, const FVector& Scale, UStaticMesh* Mesh, UMaterialInterface* Mat)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner());
	Part->SetStaticMesh(Mesh);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(false);
	Part->SetupAttachment(Body);
	Part->SetRelativeLocation(LocalPos);
	Part->SetRelativeScale3D(Scale);
	if (Mat) { Part->SetMaterial(0, Mat); }
	Part->RegisterComponent();
	return Part;
}

void UParticleDamperComponent::BuildVisuals()
{
	if (!bShowContainers || !Body || !CylinderMesh || !SphereMesh) { return; }

	// scatter pattern: 7 balls per layer (1 centre + hexagon), stacked in layers
	BallPattern.Reset();
	const float BallR = ContainerRadiusCm * 0.275f;
	for (int32 b = 0; b < VisibleBalls; ++b)
	{
		const int32 Layer = b / 7;
		const int32 Slot = b % 7;
		const float Twist = Layer * 0.5f;
		const FVector2D XY = (Slot == 0) ? FVector2D::ZeroVector
			: FVector2D(FMath::Cos((Slot + Twist) * UE_TWO_PI / 6.f), FMath::Sin((Slot + Twist) * UE_TWO_PI / 6.f)) * (ContainerRadiusCm - BallR * 1.15f);
		BallPattern.Add(FVector(XY.X, XY.Y, BallR + Layer * BallR * 1.8f));
	}

	UMaterialInterface* CageMat = MakeTint(CageMaterial, CageColour);
	UMaterialInterface* BallMat = MakeTint(BallMaterial, BallColour);
	UMaterialInterface* BracketMat = MakeTint(nullptr, BracketColour);
	const USkeletalMeshComponent* SkelMesh = Cast<USkeletalMeshComponent>(Body);

	const float InnerH = BedHeightCm() + GapCm * VisualTravelScale;   // container inner height
	const float Plate = 1.2f;                                          // plate thickness (cm)
	const float Dia = ContainerRadiusCm * 2.f;
	// engine Cylinder/Sphere are 100 cm across, 100 cm tall
	for (const FDamperCorner& C : Corners)
	{
		const FVector Base = C.LocalMount - FVector(0, 0, InnerH * 0.5f);
		// floor and lid plates
		AddPart(Base - FVector(0, 0, Plate * 0.5f), FVector(Dia * 1.1f, Dia * 1.1f, Plate) / 100.f, CylinderMesh, CageMat);
		AddPart(Base + FVector(0, 0, InnerH + Plate * 0.5f), FVector(Dia * 1.1f, Dia * 1.1f, Plate) / 100.f, CylinderMesh, CageMat);
		// three cage rods
		for (int32 r = 0; r < 3; ++r)
		{
			const float A = r * UE_TWO_PI / 3.f + 0.5f;
			const FVector P = Base + FVector(FMath::Cos(A) * ContainerRadiusCm * 1.05f, FMath::Sin(A) * ContainerRadiusCm * 1.05f, InnerH * 0.5f);
			AddPart(P, FVector(1.4f, 1.4f, InnerH) / 100.f, CylinderMesh, CageMat);
		}

		// mounting bracket: a post from under the floor plate down towards the wheel bone height,
		// plus a small base plate, so the container reads as bolted to the frame
		{
			const FVector BoneLocal = SkelMesh ? SkelMesh->GetSocketTransform(C.BoneName, RTS_Component).GetLocation() : C.LocalMount;
			const float PostTop = Base.Z - Plate;
			const float PostBottom = FMath::Min(PostTop - 8.f, BoneLocal.Z + MountHeightCm * 0.45f);
			const float PostLen = PostTop - PostBottom;
			AddPart(FVector(Base.X, Base.Y, PostBottom + PostLen * 0.5f), FVector(3.f, 3.f, PostLen) / 100.f, CubeMesh, BracketMat);
			AddPart(FVector(Base.X, Base.Y, PostBottom), FVector(Dia * 0.7f, 5.f, 1.5f) / 100.f, CubeMesh, BracketMat);
		}

		UInstancedStaticMeshComponent* Balls = NewObject<UInstancedStaticMeshComponent>(GetOwner());
		Balls->SetStaticMesh(SphereMesh);
		Balls->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Balls->SetCastShadow(false);
		Balls->SetupAttachment(Body);
		Balls->SetRelativeLocation(Base);
		if (BallMat) { Balls->SetMaterial(0, BallMat); }
		Balls->RegisterComponent();
		const FVector BallScale(BallR * 2.f / 100.f);
		for (const FVector& P : BallPattern)
		{
			Balls->AddInstance(FTransform(FRotator::ZeroRotator, P, BallScale));
		}
		BallSets.Add(Balls);
	}
}

void UParticleDamperComponent::UpdateVisuals()
{
	if (BallSets.Num() != Corners.Num()) { return; }
	const float BallR = ContainerRadiusCm * 0.275f;
	const FVector BallScale(BallR * 2.f / 100.f);
	const float Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;

	for (int32 i = 0; i < Corners.Num(); ++i)
	{
		const FDamperCorner& C = Corners[i];
		// lift of the bed above the floor (0 = resting), drawn at VisualTravelScale
		const float Lift = (C.ParticleOffset + 0.5f * GapCm) * VisualTravelScale;
		// while airborne the bed loosens: balls spread a little, more for a fuller rattle
		const float Loose = FMath::Clamp(Lift / FMath::Max(GapCm * VisualTravelScale, 0.01f), 0.f, 1.f);
		for (int32 b = 0; b < BallPattern.Num(); ++b)
		{
			const FVector& P = BallPattern[b];
			const float Jitter = Loose * BallR * 0.6f * FMath::Sin(Time * 37.f + b * 1.7f);
			const FVector Pos(P.X, P.Y, P.Z + Lift + Jitter + Loose * P.Z * 0.25f);
			BallSets[i]->UpdateInstanceTransform(b, FTransform(FRotator::ZeroRotator, Pos, BallScale), false, b == BallPattern.Num() - 1, false);
		}
	}
}

void UParticleDamperComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Body || DeltaTime <= 0.f) { return; }

	const FVector Up = Body->GetUpVector();
	const float Gravity = -980.f;            // cm/s², along world Z; projected below
	const float GUp = Gravity * Up.Z;        // gravity component along chassis up
	const float HalfGap = 0.5f * GapCm;
	const float E = GetEffectiveRestitution();
	const float Mp = ParticleMassKg;

	for (int32 i = 0; i < Corners.Num(); ++i)
	{
		FDamperCorner& C = Corners[i];
		const FVector Loc = GetCornerLocation(i);
		const float Height = FVector::DotProduct(Loc, Up);
		const float VelNow = FVector::DotProduct(Body->GetPhysicsLinearVelocityAtPoint(Loc), Up);

		if (!C.bInitialised)
		{
			C.ContainerHeight = Height;
			C.ContainerVelocity = VelNow;
			C.ParticleOffset = -HalfGap;    // bed resting on the floor
			C.ParticleVelocity = VelNow;
			C.bInitialised = true;
			continue;
		}

		if (!bDamperEnabled)
		{
			// particles locked to the container (e.g. a clamp) — no damping effect
			C.ParticleOffset = -HalfGap;
			C.ParticleVelocity = VelNow;
			C.ContainerHeight = Height;
			C.ContainerVelocity = VelNow;
			continue;
		}

		// container motion over this frame, interpolated linearly inside the sub-steps
		const float V0 = C.ContainerVelocity;
		const float V1 = VelNow;
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaTime / SubStep), 1, 200);
		const float H = DeltaTime / Steps;

		float ImpulseUp = 0.f;   // kg·cm/s, impulse delivered to the chassis this frame

		for (int32 s = 0; s < Steps; ++s)
		{
			const float Alpha = (s + 1.f) / Steps;
			const float Vc = FMath::Lerp(V0, V1, Alpha);   // container velocity
			// particle in free flight (gravity only); container moves with chassis
			C.ParticleVelocity += GUp * H;
			C.ParticleOffset += (C.ParticleVelocity - Vc) * H;

			const float VRel = C.ParticleVelocity - Vc;
			// below ~5 cm/s an "impact" is really the bed settling, so treat it as resting contact
			const float RestSpeed = 5.f;
			const bool bHitFloor   = C.ParticleOffset <= -HalfGap && VRel < -RestSpeed;
			const bool bHitCeiling = C.ParticleOffset >=  HalfGap && VRel > 0.f;

			if (bHitFloor || bHitCeiling)
			{
				// Impact law: relative velocity reverses and shrinks by e.
				// The container (chassis corner) is far heavier than the bed, so the
				// particle takes almost all of the velocity change: J = m_p (1 + e) v_rel.
				const float J = Mp * (1.f + E) * VRel;               // impulse on the chassis (+up if the bed hits the ceiling)
				C.ParticleVelocity = Vc - E * VRel;
				C.ParticleOffset = bHitFloor ? -HalfGap : HalfGap;
				ImpulseUp += J;

				// energy lost in the impact: ½ m_p (1 - e²) v_rel²   (cm→m: /100)
				const float VRelMs = VRel / 100.f;
				C.EnergyDissipatedJ += 0.5f * Mp * (1.f - E * E) * VRelMs * VRelMs;
				++C.Impacts;
			}
			else if (C.ParticleOffset < -HalfGap)
			{
				// resting on the floor and carried with the container: the chassis supports
				// the bed's weight, so the momentum change goes into the chassis too
				ImpulseUp += Mp * (C.ParticleVelocity - Vc);
				C.ParticleOffset = -HalfGap;
				C.ParticleVelocity = Vc;
			}
		}

		if (!FMath::IsNearlyZero(ImpulseUp))
		{
			// kg·cm/s is exactly what AddImpulseAtLocation expects (UE uses cm)
			Body->AddImpulseAtLocation(Up * ImpulseUp, Loc);
		}

		C.ContainerHeight = Height;
		C.ContainerVelocity = VelNow;
	}

	UpdateVisuals();
}
