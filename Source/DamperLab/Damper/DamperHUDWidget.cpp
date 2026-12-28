// Mechanica: Damper Lab \u2014 telemetry panel.
#include "Damper/DamperHUDWidget.h"
#include "Damper/DamperTelemetryComponent.h"
#include "Damper/DamperTestRunnerComponent.h"
#include "GameFramework/Actor.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Fonts/SlateFontInfo.h"
#include "Engine/World.h"

namespace DamperHUDStyle
{
	const FLinearColor Panel(0.01f, 0.012f, 0.016f, 0.78f);
	const FLinearColor Grid(1.f, 1.f, 1.f, 0.10f);
	const FLinearColor Text(0.92f, 0.93f, 0.95f, 1.f);
	const FLinearColor Dim(0.62f, 0.65f, 0.70f, 1.f);
	const FLinearColor On(0.35f, 0.90f, 0.45f, 1.f);     // damper on: green
	const FLinearColor Off(1.00f, 0.55f, 0.15f, 1.f);    // damper off: orange
	const FLinearColor Better(0.35f, 0.90f, 0.45f, 1.f);
	const FLinearColor Worse(1.0f, 0.35f, 0.30f, 1.f);

	void Box(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, FVector2f Pos, FVector2f Size, const FLinearColor& C)
	{
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)),
			FCoreStyle::Get().GetBrush("GenericWhiteBox"), ESlateDrawEffect::None, C);
	}

	void Label(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, FVector2f Pos, const FString& S, int32 Size, const FLinearColor& C, bool bBold = false)
	{
		const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
		FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(FVector2f(600.f, Size * 1.6f), FSlateLayoutTransform(Pos)),
			S, Font, ESlateDrawEffect::None, C);
	}
}

void UDamperHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

int32 UDamperHUDWidget::NativePaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, G, MyCullingRect, Out, LayerId, InWidgetStyle, bParentEnabled);
	const UDamperTelemetryComponent* T = Telemetry;
	if (!T) { return LayerId; }

	using namespace DamperHUDStyle;
	const int32 L0 = LayerId + 1, L1 = LayerId + 2;

	const FVector2f Origin(24.f, 24.f);
	const float W = 520.f;
	const float H = 384.f;
	Box(Out, L0, G, Origin, FVector2f(W, H), Panel);

	float Y = Origin.Y + 12.f;
	const float X = Origin.X + 16.f;
	const bool bOn = T->IsDamperOn();

	// header
	Label(Out, L1, G, FVector2f(X, Y), TEXT("PARTICLE DAMPER"), 15, Text, true);
	Box(Out, L1, G, FVector2f(X + 196.f, Y + 1.f), FVector2f(54.f, 24.f), bOn ? On : Off);
	Label(Out, L1, G, FVector2f(X + 206.f, Y + 3.f), bOn ? TEXT("ON") : TEXT("OFF"), 13, FLinearColor::Black, true);
	Label(Out, L1, G, FVector2f(X + 266.f, Y + 2.f),
		FString::Printf(TEXT("%3.0f km/h   \u00B7   %s"), T->GetSpeedKmh(), UDamperTelemetryComponent::SectionName(T->GetSectionIndex())), 13, Dim);
	Y += 34.f;

	// live numbers
	Label(Out, L1, G, FVector2f(X, Y),
		FString::Printf(TEXT("Vertical accel RMS (5 s):  %.2f m/s\u00B2      Impacts/s:  %.0f      Energy:  %.0f J"),
			T->GetWindowRMS(), T->GetImpactsPerSecond(), T->GetEnergyDissipated()), 11, Text);
	Y += 24.f;

	// ---- graph ----
	const FVector2f GPos(X, Y);
	const FVector2f GSize(W - 32.f, 120.f);
	Box(Out, L0, G, GPos, GSize, FLinearColor(0.f, 0.f, 0.f, 0.35f));
	const float Mid = GPos.Y + GSize.Y * 0.5f;
	for (int32 k = -1; k <= 1; ++k)
	{
		const float Gy = Mid - k * GSize.Y * 0.25f;   // gridlines at -half range, 0, +half range
		TArray<FVector2f> Line = { FVector2f(GPos.X, Gy), FVector2f(GPos.X + GSize.X, Gy) };
		FSlateDrawElement::MakeLines(Out, L1, G.ToPaintGeometry(), Line, ESlateDrawEffect::None, Grid, true, 1.f);
	}
	Label(Out, L1, G, FVector2f(GPos.X + 4.f, GPos.Y + 2.f), FString::Printf(TEXT("+%.0f m/s\u00B2"), GraphRange), 9, Dim);
	Label(Out, L1, G, FVector2f(GPos.X + 4.f, GPos.Y + GSize.Y - 16.f), FString::Printf(TEXT("-%.0f"), GraphRange), 9, Dim);

	const TArray<FTelemetrySample>& Hist = T->GetHistory();
	if (Hist.Num() > 1)
	{
		const float Window = T->WindowSeconds;
		const float TEnd = T->GetElapsed();
		TArray<FVector2f> Run;
		bool bRunOn = Hist[0].bDamperOn;
		auto Flush = [&](bool bMode)
		{
			if (Run.Num() > 1)
			{
				FSlateDrawElement::MakeLines(Out, L1, G.ToPaintGeometry(), Run, ESlateDrawEffect::None, bMode ? On : Off, true, 1.6f);
			}
		};
		for (const FTelemetrySample& S : Hist)
		{
			const float Px = GPos.X + GSize.X * (1.f - (TEnd - S.Time) / Window);
			const float Py = Mid - FMath::Clamp(S.Accel / GraphRange, -1.f, 1.f) * GSize.Y * 0.5f;
			const FVector2f P(Px, Py);
			if (S.bDamperOn != bRunOn)
			{
				Run.Add(P);              // join the colour change
				Flush(bRunOn);
				Run.Reset();
				bRunOn = S.bDamperOn;
			}
			Run.Add(P);
		}
		Flush(bRunOn);
	}
	Y += GSize.Y + 12.f;

	// ---- comparison table ----
	const float C1 = X, C2 = X + 170.f, C3 = X + 270.f, C4 = X + 370.f;
	Label(Out, L1, G, FVector2f(C1, Y), TEXT("Section  (RMS m/s\u00B2)"), 11, Dim, true);
	Label(Out, L1, G, FVector2f(C2, Y), TEXT("Damper OFF"), 11, Off, true);
	Label(Out, L1, G, FVector2f(C3, Y), TEXT("Damper ON"), 11, On, true);
	Label(Out, L1, G, FVector2f(C4, Y), TEXT("Change"), 11, Dim, true);
	Y += 22.f;
	for (int32 s = 0; s < UDamperTelemetryComponent::NumSections(); ++s)
	{
		if (!UDamperTelemetryComponent::IsTestSection(s)) { continue; }
		const bool bHere = (s == T->GetSectionIndex());
		const float RmsOff = T->GetSectionRMS(s, false);
		const float RmsOn = T->GetSectionRMS(s, true);
		if (bHere) { Box(Out, L0, G, FVector2f(X - 6.f, Y - 1.f), FVector2f(W - 20.f, 20.f), FLinearColor(1.f, 1.f, 1.f, 0.06f)); }
		Label(Out, L1, G, FVector2f(C1, Y), FString::Printf(TEXT("%d  %s"), s, UDamperTelemetryComponent::SectionName(s)), 11, Text, bHere);
		Label(Out, L1, G, FVector2f(C2, Y), RmsOff >= 0.f ? FString::Printf(TEXT("%.2f"), RmsOff) : FString(TEXT("\u2014")), 11, Text);
		Label(Out, L1, G, FVector2f(C3, Y), RmsOn >= 0.f ? FString::Printf(TEXT("%.2f"), RmsOn) : FString(TEXT("\u2014")), 11, Text);
		// a % change of two near-zero numbers is just noise, so only show it on real vibration
		if (RmsOff > 0.2f && RmsOn >= 0.f)
		{
			const float Pct = (RmsOn - RmsOff) / RmsOff * 100.f;
			Label(Out, L1, G, FVector2f(C4, Y), FString::Printf(TEXT("%+.0f %%"), Pct), 11, Pct <= 0.f ? Better : Worse, true);
		}
		Y += 20.f;
	}
	Y += 6.f;

	// footer
	Label(Out, L1, G, FVector2f(X, Y), TEXT("T damper  1-4 cruise  B start  F9 sweep  K settle test  L save CSV  N new run"), 10, Dim);
	if (const AActor* Owner = T->GetOwner())
	{
		if (const UDamperTestRunnerComponent* Runner = Owner->FindComponentByClass<UDamperTestRunnerComponent>())
		{
			const FString Line = Runner->GetStatusLine();
			if (!Line.IsEmpty())
			{
				Box(Out, L0, G, FVector2f(Origin.X, Origin.Y + H + 6.f), FVector2f(W, 28.f), Panel);
				Label(Out, L1, G, FVector2f(X, Origin.Y + H + 10.f), Line, 12, Runner->IsSweepRunning() ? Off : On, true);
			}
		}
	}
	const UWorld* World = GetWorld();
	if (World && World->GetTimeSeconds() - T->StatusTime < 4.f && !T->StatusMessage.IsEmpty())
	{
		Label(Out, L1, G, FVector2f(X, Y + 18.f), T->StatusMessage, 10, On);
	}
	return L1;
}
