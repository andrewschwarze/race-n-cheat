#pragma once

#include "CoreMinimal.h"
#include "RaceNCheatGameMode.h"
#include "ArcadeDraft.h"
#include "ArcadeItems.h"
#include "ArcadeMode.generated.h"

class UArcadeAudio;
class AArcadeScene;
class ARaceNCheatPawn;

UCLASS()
class AArcadeMode : public ARaceNCheatGameMode
{
	GENERATED_BODY()

public:
	AArcadeMode();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	Arcade::FView View;

private:
	UPROPERTY()
	TObjectPtr<UArcadeAudio> Audio;
	UPROPERTY()
	TObjectPtr<AArcadeScene> Scene;
	UPROPERTY()
	TObjectPtr<ARaceNCheatPawn> Vehicle;
	UPROPERTY()
	TObjectPtr<APlayerController> PC;

	Arcade::FDraft Draft;
	Arcade::FItems Items;
	FRandomStream Random;
	FVector2D Cursor = FVector2D(-1, -1);
	float Shake = 0;
	void ResetRace(bool bStart);
	void Enter(Arcade::EPhase Phase);
	void Select();
	Arcade::FInput ReadKeys();
	void Advance(float Dt, Arcade::FInput Input);
	void Step(float Dt, Arcade::FInput Input);
	void Present(float Dt);
#if !UE_BUILD_SHIPPING
	bool bSmoke = false;
	bool bShots = false;
	int32 Frame = 0;
	void Smoke();
#endif
};
