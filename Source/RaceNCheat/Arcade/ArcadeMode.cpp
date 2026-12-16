#include "ArcadeMode.h"
#include "ArcadeAudio.h"
#include "ArcadeDrive.h"
#include "ArcadeHUD.h"
#include "ArcadeScene.h"
#include "RaceNCheatPawn.h"
#include "Camera/CameraComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UObject/ConstructorHelpers.h"

using namespace Arcade;

AArcadeMode::AArcadeMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PlayerControllerClass = APlayerController::StaticClass();
	HUDClass = AArcadeHUD::StaticClass();
	static ConstructorHelpers::FClassFinder<APawn> Sports(TEXT("/Game/VehicleTemplate/Blueprints/SportsCar/BP_SportsCar_Pawn"));
	DefaultPawnClass = Sports.Class;
	Audio = CreateDefaultSubobject<UArcadeAudio>(TEXT("Race audio"));
}

void AArcadeMode::BeginPlay()
{
	Super::BeginPlay();
	PC = GetWorld()->GetFirstPlayerController();
	Vehicle = PC ? Cast<ARaceNCheatPawn>(PC->GetPawn()) : nullptr;
	if (!ensure(Vehicle))
	{
		SetActorTickEnabled(false);
		return;
	}

	// Reuse the template vehicle and active chase camera. Only this mode replaces
	// ground physics with the track solver; the toy shell is drawn by the scene.
	Vehicle->DisableInput(PC);
	Vehicle->GetChaosVehicleMovement()->Deactivate();
	Vehicle->GetMesh()->SetSimulatePhysics(false);
	Vehicle->SetActorHiddenInGame(true);
	Vehicle->GetMesh()->SetHiddenInGame(true, true);
	Vehicle->SetActorEnableCollision(false);
	Vehicle->SetActorTickEnabled(false);
	Vehicle->GetBackCamera()->SetAbsolute(true, true, true);
	Vehicle->GetBackCamera()->SetActive(true);
	FPostProcessSettings& Settings = Vehicle->GetBackCamera()->PostProcessSettings;
	Settings.bOverride_DynamicGlobalIlluminationMethod = true;
	Settings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	Settings.bOverride_ReflectionMethod = true;
	Settings.ReflectionMethod = EReflectionMethod::None;
	PC->SetViewTarget(Vehicle);
	Scene = GetWorld()->SpawnActor<AArcadeScene>();
	Scene->Build(TrackLength());
	Random.GenerateNewSeed();
	ResetRace(false);
	Present(0);
#if !UE_BUILD_SHIPPING
	bSmoke = FParse::Param(FCommandLine::Get(), TEXT("BaySmoke"));
	bShots = FParse::Param(FCommandLine::Get(), TEXT("BayShots"));
#endif
	UE_LOG(LogTemp, Display, TEXT("RNC Bay ready: %.1fm, %s"), View.Length / 100.f, *Vehicle->GetName());
}

void AArcadeMode::Enter(EPhase Phase)
{
	View.Phase = Phase;
	View.Choice = 0;
	const bool bMenu = Phase != EPhase::Racing && Phase != EPhase::Countdown;
	PC->bShowMouseCursor = bMenu;
	if (bMenu)
	{
		PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
	}
	else
	{
		PC->SetInputMode(FInputModeGameOnly());
	}
}

void AArcadeMode::ResetRace(bool bStart)
{
	const bool bSound = View.bSound, bAssist = View.bAssist;
	View = FView();
	View.bSound = bSound;
	View.bAssist = bAssist;
	View.Length = TrackLength();
	View.Countdown = 3;
	Shake = 0;
	Draft = FDraft();
	Items.Reset(View.Length);
	for (int32 I = 0; I < Drivers; ++I)
	{
		FCar& Car = View.Cars[I];
		Car.X = I % 2 ? -360 : 360;
		Car.S = -1800 + I * 400;
		Car.Place = Drivers - I;
	}
	Enter(bStart ? EPhase::Countdown : EPhase::Menu);
	if (bStart)
	{
		Audio->Play(ECue::Count);
	}
}

void AArcadeMode::Select()
{
	Audio->Play(ECue::Click);
	const int32 Pick = View.Choice;
	switch (View.Phase)
	{
	case EPhase::Menu:
		if (Pick == 0) ResetRace(true);
		else if (Pick == 1) Enter(EPhase::Options);
		else UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
		break;
	case EPhase::Options:
		if (Pick == 0) View.bSound = !View.bSound;
		else if (Pick == 1) View.bAssist = !View.bAssist;
		else Enter(EPhase::Menu);
		break;
	case EPhase::Draft:
		Draft.Choose(View, Pick);
		Audio->Play(ECue::Upgrade);
		Enter(EPhase::Racing);
		break;
	case EPhase::Paused:
		if (Pick == 0) Enter(EPhase::Racing);
		else ResetRace(Pick == 1);
		break;
	case EPhase::Results:
		ResetRace(Pick == 0);
		break;
	default:
		break;
	}
}

FInput AArcadeMode::ReadKeys()
{
	auto Held = [this](FKey Key) { return PC->IsInputKeyDown(Key); };
	auto Press = [this](FKey Key) { return PC->WasInputKeyJustPressed(Key); };
	FInput Input;
	if (Press(EKeys::P) || Press(EKeys::Gamepad_Special_Right) || Press(EKeys::Escape))
	{
		if (View.Phase == EPhase::Racing) Enter(EPhase::Paused);
		else if (View.Phase == EPhase::Paused) Enter(EPhase::Racing);
		else if (View.Phase == EPhase::Options) Enter(EPhase::Menu);
		return Input;
	}
	if (View.Phase == EPhase::Racing)
	{
		const float Stick = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
		Input.Turn = float(Held(EKeys::D) || Held(EKeys::Right)) - float(Held(EKeys::A) || Held(EKeys::Left))
			+ (FMath::Abs(Stick) > .12f ? Stick : 0);
		Input.Gas = Held(EKeys::W) || Held(EKeys::Up) ? 1.f : PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis);
		Input.Brake = Held(EKeys::S) || Held(EKeys::Down) ? 1.f : PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
		Input.bDrift = Held(EKeys::SpaceBar) || Held(EKeys::Gamepad_FaceButton_Left);
		Input.bBoost = Held(EKeys::LeftShift) || Held(EKeys::Gamepad_FaceButton_Bottom);
		Input.bFire = Press(EKeys::E) || Press(EKeys::Gamepad_FaceButton_Right);
		Input.bReset = Press(EKeys::R) || Press(EKeys::Gamepad_FaceButton_Top);
		return Input;
	}
	if (View.Phase == EPhase::Countdown)
	{
		return Input;
	}

	int32 Hit = INDEX_NONE;
	float X, Y;
	if (const AArcadeHUD* HUD = Cast<AArcadeHUD>(PC->GetHUD()); HUD && PC->GetMousePosition(X, Y))
	{
		Hit = HUD->Hit(X, Y);
		if (Hit >= 0 && Cursor != FVector2D(X, Y))
		{
			View.Choice = Hit;
		}
		Cursor = FVector2D(X, Y);
	}
	const int32 Count = View.Phase == EPhase::Results ? 2 : 3;
	const bool Prev = Press(EKeys::Up) || Press(EKeys::Left) || Press(EKeys::Gamepad_DPad_Up) || Press(EKeys::Gamepad_DPad_Left);
	const bool Next = Press(EKeys::Down) || Press(EKeys::Right) || Press(EKeys::Gamepad_DPad_Down) || Press(EKeys::Gamepad_DPad_Right);
	if (Prev || Next)
	{
		View.Choice = (View.Choice + Count + (Prev ? -1 : 1)) % Count;
		Audio->Play(ECue::Click);
	}
	if (Hit >= 0 && Hit < Count && Press(EKeys::LeftMouseButton))
	{
		View.Choice = Hit;
		Select();
	}
	else if (Press(EKeys::Enter) || Press(EKeys::Gamepad_FaceButton_Bottom))
	{
		Select();
	}
	return Input;
}

void AArcadeMode::Advance(float Dt, FInput Input)
{
	if (View.Phase == EPhase::Countdown)
	{
		const int32 Beat = FMath::CeilToInt(View.Countdown);
		View.Countdown -= Dt;
		if (View.Countdown <= 0)
		{
			Enter(EPhase::Racing);
			Audio->Play(ECue::Go);
		}
		else if (FMath::CeilToInt(View.Countdown) != Beat)
		{
			Audio->Play(ECue::Count);
		}
		return;
	}
	while (Dt > 0 && View.Phase == EPhase::Racing)
	{
		const float Slice = FMath::Min(1.f / 60.f, Dt);
		Step(Slice, Input);
		Input.bReset = Input.bFire = false;
		Dt -= Slice;
	}
	if (View.Phase == EPhase::Racing && View.Cars[0].Finish)
	{
		Enter(EPhase::Results);
		// Complete the trailing AI laps before displaying times. No clock
		// extrapolation, and a safety limit for extreme live tuning settings.
		const float PlayerTime = View.Clock;
		for (int32 I = 0; I < 60 * 180; ++I)
		{
			bool bDone = true;
			for (const FCar& Car : View.Cars) bDone &= Car.Finish > 0;
			if (bDone) break;
			Step(1.f / 60, {});
		}
		View.Clock = PlayerTime;
		Audio->Play(ECue::Finish);
	}
}

void AArcadeMode::Step(float Dt, FInput Input)
{
	View.Clock += Dt;
	View.ToastTime = FMath::Max(0.f, View.ToastTime - Dt);
	FInput Controls[Drivers];
	Controls[0] = Input;
	for (int32 I = 1; I < Drivers; ++I)
	{
		Controls[I] = Pilot(View, I);
	}
	bool bDeal = false;
	for (int32 I = 0; I < Drivers; ++I)
	{
		FCar& Car = View.Cars[I];
		if (Car.Finish > 0) continue;
		const bool Boost = Car.bBoost, Drift = Car.bDrift;
		const float Height = Car.Height, Before = Car.S;
		Drive(Car, Controls[I], Dt, View.Length, I != 0 || View.bAssist);
		if (const FTrackZone* Zone = CrossZone(Car, Before, View.Clock, View.Length))
		{
			Items.Bursts.Add({Car.S, Car.X, .4f, Zone->bPad ? EItem::Pulse : EItem::None, 400});
			if (!I)
			{
				Audio->Play(Zone->bPad ? ECue::Boost : ECue::Impact);
				if (!Zone->bPad) Shake = .18f;
				View.Toast = Zone->bPad ? TEXT("Speed pad   +25 nitro") : TEXT("Buoy bump!");
				View.ToastTime = 1.1f;
			}
		}
		// Never reverse past the last validated segment or skip a gate.
		const float Limit = Car.Gate * View.Length / Gates - 3500.f;
		if (Car.S < Limit)
		{
			Car.S = Limit;
			Car.Speed = 0;
		}
		if (!I)
		{
			if (Car.bBoost && !Boost) Audio->Play(ECue::Boost);
			if (Car.bDrift && !Drift) Audio->Play(ECue::Drift);
			if (Car.Height > 0 && Height == 0) Audio->Play(ECue::Jump);
		}
		const float Next = (Car.Gate + 1) * View.Length / Gates;
		if (Before < Next && Car.S >= Next && FMath::Abs(Car.X) < HalfWidth)
		{
			++Car.Gate;
			if (Car.Gate == LapCount * Gates)
			{
				Car.Finish = View.Clock;
				UE_LOG(LogTemp, Display, TEXT("RNC finish car %d at %.2f"), I, Car.Finish);
			}
			else if (!I && Car.Gate % Gates == 0)
			{
				bDeal = true;
			}
		}
	}
	for (int32 I = 0; I < Drivers; ++I)
	{
		FCar& Car = View.Cars[I];
		Car.Place = 1;
		for (int32 J = 0; J < Drivers; ++J)
		{
			const FCar& Other = View.Cars[J];
			if (Other.Finish > 0 ? (!Car.Finish || Other.Finish < Car.Finish || (Other.Finish == Car.Finish && J < I))
				: (!Car.Finish && (Other.Gate > Car.Gate || (Other.Gate == Car.Gate && Other.S > Car.S))))
			{
				++Car.Place;
			}
			if (J > I && Bump(Car, View.Cars[J], View.Length) && !I)
			{
				Shake = .2f;
				Audio->Play(ECue::Impact);
				Items.Bursts.Add({Car.S, Car.X, .4f, EItem::None, 340});
			}
		}
	}
	Items.Tick(View, Controls, Dt, [this](ECue Cue)
	{
		if (Cue == ECue::Impact) Shake = .18f;
		Audio->Play(Cue);
	});
	if (bDeal)
	{
		Draft.Deal(View, Random);
		Enter(EPhase::Draft);
		Audio->Play(ECue::Pickup);
	}
}

void AArcadeMode::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!IsValid(Vehicle) || !IsValid(PC)) return;
#if !UE_BUILD_SHIPPING
	if (bSmoke || bShots)
	{
		Smoke();
	}
	else
#endif
	{
		Advance(FMath::Min(Dt, .15f), ReadKeys());
	}
	Present(Dt);
	Audio->Update(View);
}
