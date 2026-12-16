#include "ArcadeAudio.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

void UArcadeAudio::Play(Arcade::ECue Cue)
{
	using Arcade::ECue;

	auto Tone = [this](float Hz, float EndHz, float Seconds, float Gain, float Noise = 0, float Delay = 0)
	{
		if (Voices.Num() < 24)
		{
			Voices.Add(FVoice{-Delay, Seconds, Hz, EndHz, Gain, Noise, 0});
		}
	};

	switch (Cue)
	{
	case ECue::Count:   Tone(523, 523, .17f, .24f); break;
	case ECue::Go:      Tone(1046, 1046, .42f, .26f); Tone(784, 784, .42f, .14f); break;
	case ECue::Boost:   Tone(105, 480, .62f, .29f, .35f); break;
	case ECue::Drift:   Tone(820, 620, .27f, .09f, .57f); break;
	case ECue::Rocket:  Tone(110, 930, .27f, .25f, .29f); break;
	case ECue::Impact:  Tone(142, 28, .39f, .53f, .47f); break;
	case ECue::Drop:    Tone(430, 84, .18f, .23f); break;
	case ECue::Shield:  Tone(330, 660, .33f, .21f); Tone(495, 990, .33f, .11f); break;
	case ECue::Pickup:  Tone(880, 880, .09f, .18f); Tone(1320, 1320, .18f, .16f, 0, .08f); break;
	case ECue::Click:   Tone(870, 620, .06f, .14f); break;
	case ECue::Jump:    Tone(248, 553, .33f, .15f, .14f); break;
	case ECue::Upgrade:
	case ECue::Finish:
	{
		const float Notes[] = {523, 659, 784, 1046, 988, 1175, 1568};
		const int32 Count = Cue == ECue::Finish ? 7 : 4;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Tone(Notes[Index], Notes[Index], Index == Count - 1 ? .51f : .2f, .19f, 0, .099f * Index);
		}
		break;
	}
	}
}

void UArcadeAudio::Update(const Arcade::FView& View)
{
	constexpr int32 Rate = 24000;
	constexpr float Step = 1.f / Rate;
	if (!View.bSound)
	{
		Voices.Reset();
		if (IsValid(Output))
		{
			Output->Stop();
			Output->DestroyComponent();
			Output = nullptr;
			Stream = nullptr;
			bAttempted = false;
		}
		return;
	}

	if (!bAttempted)
	{
		bAttempted = true;
		Stream = NewObject<USoundWaveProcedural>(this);
		Stream->SetSampleRate(Rate);
		Stream->NumChannels = 1;
		Stream->bLooping = true;
		Stream->Duration = Stream->GetDuration();
		Output = UGameplayStatics::CreateSound2D(this, Stream, 1.f, 1.f, 0, nullptr, false, false);
	}
	if (!IsValid(Output))
	{
		Voices.Reset();
		return;
	}

	// Queue only the frames consumed since the last update, with a bounded lead.
	constexpr int32 Lead = 3072;
	const int32 Frames = Lead - FMath::Max(0, Stream->GetAvailableAudioByteCount()) / static_cast<int32>(sizeof(int16));
	if (Frames <= 0)
	{
		return;
	}
	const Arcade::FCar& Driver = View.Cars[0];
	const bool bRunning = View.Phase == Arcade::EPhase::Racing;
	const float Speed = FMath::Clamp(FMath::Abs(Driver.Speed) / 7100.f, 0.f, 1.f);
	const float EngineLevel = bRunning ? .038f + .067f * Speed : 0.f;
	const float NoiseLevel = bRunning ? (Driver.bDrift ? .064f : Driver.bBoost ? .039f : 0.f) : 0.f;
	const float Frequency = 46.f + 120.f * Speed + (Driver.bBoost ? 24.f : 0.f);

	int16 Samples[Lead];
	for (int32 Frame = 0; Frame < Frames; ++Frame)
	{
		MotorHz += .001f * (Frequency - MotorHz);
		MotorGain += .003f * (EngineLevel - MotorGain);
		TireGain += .003f * (NoiseLevel - TireGain);
		MotorPhase += UE_TWO_PI * MotorHz * Step;
		if (MotorPhase >= UE_TWO_PI)
		{
			MotorPhase -= UE_TWO_PI;
		}
		const float Noise = Random.FRandRange(-1.f, 1.f);
		float Mix = TireGain * Noise + MotorGain * (FMath::Sin(MotorPhase)
			+ .52f * FMath::Sin(MotorPhase * 2) + .19f * FMath::Sin(MotorPhase * 4));
		for (int32 Index = Voices.Num() - 1; Index >= 0; --Index)
		{
			FVoice& V = Voices[Index];
			V.Elapsed += Step;
			if (V.Elapsed >= V.Duration)
			{
				Voices.RemoveAtSwap(Index, 1, EAllowShrinking::No);
			}
			else if (V.Elapsed >= 0)
			{
				const float T = V.Elapsed / V.Duration;
				const float Envelope = FMath::Min(V.Elapsed * 180.f, 1.f) * (1.f - T);
				V.Phase += UE_TWO_PI * FMath::Lerp(V.StartHz, V.EndHz, T) * Step;
				Mix += Envelope * V.Gain * FMath::Lerp(FMath::Sin(V.Phase), Noise, V.Noise);
			}
		}
		Samples[Frame] = static_cast<int16>(32767.f * FMath::Clamp(Mix, -1.f, 1.f));
	}
	Stream->QueueAudio(reinterpret_cast<const uint8*>(Samples), Frames * sizeof(int16));
	if (!Output->IsPlaying())
	{
		Output->Play();
	}
}

void UArcadeAudio::EndPlay(const EEndPlayReason::Type Reason)
{
	if (IsValid(Output))
	{
		Output->Stop();
		Output->DestroyComponent();
	}
	Super::EndPlay(Reason);
}
