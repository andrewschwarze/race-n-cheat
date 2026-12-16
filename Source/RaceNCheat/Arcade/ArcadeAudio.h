#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ArcadeTypes.h"
#include "ArcadeAudio.generated.h"

class UAudioComponent;
class USoundWaveProcedural;

/** Mixes short synthetic cues and a continuous, speed-dependent motor into a single stream. */
UCLASS()
class UArcadeAudio : public UActorComponent
{
	GENERATED_BODY()

public:
	void Play(Arcade::ECue Cue);
	void Update(const Arcade::FView& View);

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USoundWaveProcedural> Stream;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Output;

	struct FVoice
	{
		float Elapsed;
		float Duration;
		float StartHz;
		float EndHz;
		float Gain;
		float Noise;
		float Phase;
	};

	TArray<FVoice> Voices;
	FRandomStream Random{981};
	float MotorPhase = 0;
	float MotorHz = 0;
	float MotorGain = 0;
	float TireGain = 0;
	bool bAttempted = false;
};
