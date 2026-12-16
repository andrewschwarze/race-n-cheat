#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ArcadeHUD.generated.h"

UCLASS()
class AArcadeHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	int32 Hit(float X, float Y) const;

private:
	TArray<FBox2D> Targets;
};
