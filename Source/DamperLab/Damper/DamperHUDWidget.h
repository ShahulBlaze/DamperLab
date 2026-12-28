// Mechanica: Damper Lab — telemetry panel, drawn directly with Slate (no Blueprint needed).
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DamperHUDWidget.generated.h"

class UDamperTelemetryComponent;

UCLASS()
class UDamperHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TObjectPtr<UDamperTelemetryComponent> Telemetry;

	/** Graph vertical range (± m/s²). */
	UPROPERTY(EditAnywhere, Category="HUD")
	float GraphRange = 12.f;

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};
