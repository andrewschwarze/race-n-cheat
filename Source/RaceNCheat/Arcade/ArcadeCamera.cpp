#include "ArcadeMode.h"
#include "ArcadeDrive.h"
#include "ArcadeScene.h"
#include "RaceNCheatPawn.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

using namespace Arcade;

void AArcadeMode::Present(float Dt)
{
	Scene->Render(View, Items);
	const FCar& Car = View.Cars[0];
	const FRoadFrame Track = Sample(Car.S, View.Length);
	const FQuat Q = Track.Rotation.Quaternion();
	const FVector P = Track.Position + Q.RotateVector(FVector(0, Car.X, Car.Height + RampLift(Car, View.Length)));
	Vehicle->SetActorLocationAndRotation(P, Q, false, nullptr, ETeleportType::TeleportPhysics);
	UCameraComponent* Cam = Vehicle->GetBackCamera();
	const float Time = GetWorld()->GetTimeSeconds();
	const bool bMenu = View.Phase == EPhase::Menu || View.Phase == EPhase::Options;
	if (bMenu)
	{
		const FVector Eye = P + Q.RotateVector(FVector(610, 525 + 55 * sin(Time * .35), 246));
		const FVector Aim = P + Q.RotateVector(FVector(0, 0, 90));
		FRotator Angle = (Aim - Eye).Rotation();
		Angle.Yaw -= 12;
		Cam->SetWorldLocationAndRotation(Eye, Angle);
		Cam->SetFieldOfView(64);
		return;
	}

	Shake = FMath::Max(0.f, Shake - Dt);
	const float Speed = FMath::Clamp(Car.Speed / 7400.f, 0.f, 1.f);
	const float Fov = 76 + 10 * Speed + (Car.bBoost ? 8 : 0);
	const float Lag = FMath::Clamp(Dt * 7, 0.f, 1.f);
	Cam->SetFieldOfView(View.Phase == EPhase::Countdown ? Fov : FMath::Lerp(Cam->FieldOfView, Fov, Lag));
	const FVector Eye = P + Q.RotateVector(FVector(-995 - Speed*50, -Car.Yaw * 4.5, 405 - Car.Height * .22 + Shake*55*sin(Time*109)));
	const FRoadFrame Next = Sample(Car.S + 1550, View.Length);
	const FVector Aim = Next.Position + Next.Rotation.RotateVector(FVector(0, Car.X * .78, -90 + Car.Height * .40));
	FRotator Rotation = (Aim - Eye).Rotation();
	Rotation.Roll = Track.Rotation.Roll * .45;
	Cam->SetWorldLocationAndRotation(Eye, Rotation);
}

#if !UE_BUILD_SHIPPING
void AArcadeMode::Smoke()
{
	++Frame;
	if (bShots)
	{
		auto Capture = [](const TCHAR* Name)
		{
			FScreenshotRequest::RequestScreenshot(FString(Name), false, false);
		};
		if (Frame == 100) Capture(TEXT("BayMenu"));
		if (Frame == 105) Enter(EPhase::Options);
		if (Frame == 109) Capture(TEXT("BayOptions"));
		if (Frame == 112) Enter(EPhase::Menu);
		if (Frame == 115) Select();
		if (Frame == 150) Capture(TEXT("BayGrid"));
		if (Frame == 230) Capture(TEXT("BayDrive"));
		if (Frame == 310) Capture(TEXT("BayDraft"));
		if (Frame == 340) Select();
		if (Frame == 430) Capture(TEXT("BayResults"));
		if (Frame == 450) FPlatformMisc::RequestExit(false);
		const int32 Steps = Frame > 340 ? 270 : Frame > 235 ? 75 : 3;
		const float Before = View.Cars[0].S / View.Length;
		for (int32 I = 0; I < Steps; ++I)
		{
			if (View.Phase == EPhase::Draft && Frame > 340) Select();
			Advance(1.f / 60, Pilot(View, 0));
		}
		const float After = View.Cars[0].S / View.Length;
		if (Before < .138f && After >= .138f) Capture(TEXT("BayBuoy"));
		if (Before < .30f && After >= .30f) Capture(TEXT("BayJump"));
		return;
	}

	// Use the actual world, game mode, countdown, item ticks and selections.
	// Deliberately never inject a distance, gate, finish or rank.
	auto Check = [](bool Ok, const TCHAR* Label)
	{
		if (!Ok) UE_LOG(LogTemp, Error, TEXT("RNC FAILED %s"), Label);
	};
	// Feed key events through the local PlayerController on consecutive frames
	// before handing over to the long-running computer driver.
	auto Send = [this](FKey Key, EInputEvent Event)
	{
		PC->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, Event, FPlatformTime::Cycles64()));
	};
	if (Frame == 2) Send(EKeys::Enter, IE_Pressed);
	if (Frame >= 3 && Frame < 24) Advance(.25f, ReadKeys());
	if (Frame == 4)
	{
		Send(EKeys::Enter, IE_Released);
		Check(View.Phase == EPhase::Countdown, TEXT("Enter starts countdown"));
	}
	if (Frame == 16)
	{
		Send(EKeys::W, IE_Pressed);
	}
	if (Frame == 18)
	{
		Check(View.Cars[0].Speed > 0 && !View.Cars[0].bBoost, TEXT("keyboard throttle"));
		Send(EKeys::Gamepad_FaceButton_Bottom, IE_Pressed);
	}
	if (Frame == 20)
	{
		Check(View.Cars[0].bBoost, TEXT("controller boost"));
		Send(EKeys::W, IE_Released);
		Send(EKeys::Gamepad_FaceButton_Bottom, IE_Released);
		Send(EKeys::P, IE_Pressed);
	}
	if (Frame != 24) return;
	Check(View.Phase == EPhase::Paused, TEXT("pause"));
	Send(EKeys::P, IE_Released);
	Select();
	Check(View.Phase == EPhase::Racing, TEXT("resume"));
	ResetRace(false);
	Check(View.Phase == EPhase::Menu && PC->GetViewTarget() == Vehicle, TEXT("entry"));
	View.Choice = 1;
	Select();
	Select();
	Check(!View.bSound, TEXT("options"));
	View.Choice = 2;
	Select();
	for (int32 Run = 0; Run < 2; ++Run)
	{
		Select();
		Check(View.Phase == EPhase::Countdown && Draft.Ranks.IsEmpty() && !View.Clock &&
			!View.Cars[0].Gate && View.Cars[0].Item == EItem::None && Items.Bursts.IsEmpty(), TEXT("clean start"));
		int32 Deals = 0;
		bool bBoost = false, bAir = false, bItem = false;
		for (int32 I = 0; I < 60 * 600 && View.Phase != EPhase::Results; ++I)
		{
			if (View.Phase == EPhase::Draft)
			{
				const float Time = View.Clock;
				Advance(.1f, {});
				Check(View.Clock == Time, TEXT("draft freezes clock"));
				View.Choice = Deals++ % 3;
				Select();
				Check(!Draft.Ranks.IsEmpty(), TEXT("upgrade applied"));
			}
			Advance(1.f / 60, Pilot(View, 0));
			bBoost |= View.Cars[0].bBoost;
			bAir |= View.Cars[0].Height > 0;
			bItem |= View.Cars[0].Cooldown > 0;
		}
		Check(View.Phase == EPhase::Results && Deals == LapCount - 1 && View.Cars[0].Gate == Gates * LapCount, TEXT("race completion"));
		Check(bAir && bItem && bBoost, TEXT("jump, item and boost"));
		for (const FCar& Car : View.Cars) Check(Car.Finish > 0 && Car.Gate == Gates * LapCount, TEXT("AI completion"));
		UE_LOG(LogTemp, Display, TEXT("RNC run %d, %.2fs, place %d, %d deals, gates %d %d %d %d"),
			Run, View.Clock, View.Cars[0].Place, Deals, View.Cars[0].Gate, View.Cars[1].Gate, View.Cars[2].Gate, View.Cars[3].Gate);
	}
	View.Choice = 1;
	Select();
	Check(View.Phase == EPhase::Menu && Draft.Ranks.IsEmpty(), TEXT("return to menu"));
	UE_LOG(LogTemp, Display, TEXT("RNC smoke complete"));
	FPlatformMisc::RequestExit(false);
}
#endif
