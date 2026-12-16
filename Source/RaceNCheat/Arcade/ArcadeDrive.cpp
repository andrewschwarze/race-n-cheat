#include "ArcadeDrive.h"
#include "HAL/IConsoleManager.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace Arcade
{
namespace Handling
{
	// Live tuning for PIE. Distances in cm, rates per second.
	static TAutoConsoleVariable<float> Acceleration(TEXT("rnc.Drive.Accel"), 2150.f, TEXT("Forward acceleration (cm/s^2)"));
	static TAutoConsoleVariable<float> SpeedLimit(TEXT("rnc.Drive.Speed"), 5600.f, TEXT("Cruise speed (cm/s)"));
	static TAutoConsoleVariable<float> Braking(TEXT("rnc.Drive.Brake"), 4300.f, TEXT("Braking strength (cm/s^2)"));
	static TAutoConsoleVariable<float> Reverse(TEXT("rnc.Drive.Reverse"), 1350.f, TEXT("Reverse speed (cm/s)"));
	static TAutoConsoleVariable<float> Grip(TEXT("rnc.Drive.Grip"), 5.6f, TEXT("Lateral velocity response (1/s)"));
	static TAutoConsoleVariable<float> Steering(TEXT("rnc.Drive.Steer"), 1880.f, TEXT("Maximum lateral pace (cm/s)"));

	static float Cruise(const FCar& Car)
	{
		return FMath::Clamp(SpeedLimit.GetValueOnGameThread(), 1000.f, 12000.f) * Car.Mods.Speed;
	}

	static float TrackDelta(float From, float To, float Length)
	{
		const float Delta = To - From;
		return Delta - Length * FMath::RoundToFloat(Delta / Length);
	}

	static void Recover(FCar& Car)
	{
		// Keep progress exactly where the vehicle left the road. No gate skip or free launch.
		Car.X = Car.Yaw = Car.Side = Car.Speed = Car.Vertical = Car.Height = 0;
		Car.Oil = Car.Stun = 0;
		Car.Grace = 1.25f;
		Car.bDrift = Car.bBoost = false;
	}

	static void Step(FCar& Car, const FInput& Input, float Dt, float Length, bool bAssist)
	{
		Car.Shield = FMath::Max(0.f, Car.Shield - Dt);
		Car.Oil = FMath::Max(0.f, Car.Oil - Dt);
		Car.Stun = FMath::Max(0.f, Car.Stun - Dt);
		Car.Grace = FMath::Max(0.f, Car.Grace - Dt);
		Car.Cooldown = FMath::Max(0.f, Car.Cooldown - Dt);

		const bool bAir = Car.Height > 0 || Car.Vertical > 0;
		const float Gas = FMath::Clamp(Input.Gas, 0.f, 1.f);
		const float Brake = FMath::Clamp(Input.Brake, 0.f, 1.f);
		const float Turn = FMath::Clamp(Input.Turn, -1.f, 1.f);
		const float Control = Car.Stun > 0 ? 0.35f : 1.f;
		const FMods& Mods = Car.Mods;
		Car.bDrift = !bAir && Input.bDrift && Car.Speed > 1700 && FMath::Abs(Turn) > 0.12f && Car.Stun <= 0;
		// Require a fresh reserve before re-lighting a depleted tank.
		Car.bBoost = Input.bBoost && Brake < .05f && Car.Speed >= 0 && Car.Stun <= 0
			&& Car.Boost > (Car.bBoost ? 0.f : 8.f);
		const float Flow = Car.bBoost ? -25.f / Mods.Efficiency : 5.f * Mods.Recharge;
		Car.Boost = FMath::Clamp(Car.Boost + Dt * (Flow + (Car.bDrift ? 21.f * Mods.Drift : 0.f)), 0.f, 100.f);

		const float Limit = Cruise(Car) * (Car.bBoost ? 1.36f : 1.f);
		const float Accel = FMath::Clamp(Acceleration.GetValueOnGameThread(), 100.f, 10000.f) * Mods.Accel;
		const float Stop = FMath::Clamp(Braking.GetValueOnGameThread(), 200.f, 20000.f);
		const float Back = FMath::Clamp(Reverse.GetValueOnGameThread(), 0.f, 4000.f);
		const float Traction = bAir ? 0.15f : 1.f;
		if (Brake > .05f)
		{
			Car.Speed = FMath::Max(-Back, Car.Speed - Dt * Brake * Traction * (Car.Speed > 0 ? Stop : Accel * .6f));
		}
		else if (Car.Speed > Limit)
		{
			Car.Speed = FMath::Max(Limit, Car.Speed - Dt * 1800.f);
		}
		else if (Car.bBoost || Gas > 0)
		{
			const float Push = Car.bBoost ? 1.75f : Gas * Traction * Control;
			Car.Speed = FMath::Min(Limit, Car.Speed + Dt * (Car.Speed < 0 ? Stop : Accel) * Push);
		}
		else
		{
			Car.Speed = FMath::FInterpConstantTo(Car.Speed, 0.f, Dt, 480.f * Traction);
		}
		if (Car.bDrift && !Car.bBoost)
		{
			Car.Speed -= Dt * 290.f / Mods.Drift;
		}

		// The road frame turns underneath the car. Only part of that turn is compensated
		// by steering assist, so carrying more speed into a bend pushes the car out wide.
		const float Curve = Sample(Car.S, Length).Curvature;
		const float Outside = Curve * Car.Speed * Car.Speed * (bAssist ? .70f : 1.f);
		const float Pace = FMath::Clamp(Steering.GetValueOnGameThread(), 500.f, 5000.f);
		const float Authority = FMath::Clamp(Car.Speed / 3400.f, -.55f, 1.f);
		const float Steer = Turn * Pace * Authority * Mods.Steer * Control;
		float Response = FMath::Clamp(Grip.GetValueOnGameThread(), 2.f, 12.f) * Mods.Grip;
		if (Car.Oil > 0)
		{
			Response *= .25f;
		}
		if (Car.bDrift)
		{
			Response *= .51f * Mods.Drift;
		}
		if (bAir)
		{
			Response *= .19f * Mods.Air;
		}
		Car.Side += Dt * ((Steer - Car.Side) * Response - Outside);
		Car.Side = FMath::Clamp(Car.Side, -3700.f, 3700.f);
		Car.X += Car.Side * Dt;
		const float Heading = Car.bDrift ? Turn * 28.f : Car.Side * .006f;
		Car.Yaw = FMath::FInterpTo(Car.Yaw, Heading, Dt, 9.f);

		constexpr float Rail = HalfWidth - 125.f;
		if (FMath::Abs(Car.X) > Rail)
		{
			const float Direction = FMath::Sign(Car.X);
			Car.X = Rail * Direction;
			if (Car.Side * Direction > 0)
			{
				Car.Speed *= 1.f - FMath::Clamp(FMath::Abs(Car.Side) / 7000.f, .05f, .30f) / Mods.Armor;
				Car.Side = -Direction * (600.f + .48f * FMath::Abs(Car.Side));
			}
		}

		const float Before = Car.S;
		Car.S += Dt * Car.Speed;
		if (!bAir && Car.Speed > 900.f && FMath::Abs(Car.X) <= 800.f)
		{
			const float LapS = Before - Length * FMath::FloorToFloat(Before / Length);
			for (const float Ramp : { .30f, .72f })
			{
				const float Ahead = Length * Ramp - LapS;
				if (Ahead > 0 && Ahead <= Car.S - Before)
				{
					Car.Vertical = FMath::Clamp(Car.Speed * .21f, 460.f, 1350.f);
				}
			}
		}
		if (bAir || Car.Vertical > 0)
		{
			Car.Height += Dt * (Car.Vertical - 950.f * Dt);
			Car.Vertical -= Dt * 1900.f;
			if (Car.Height <= 0)
			{
				Car.Height = Car.Vertical = 0;
			}
		}
	}
}

void Drive(FCar& Car, const FInput& Input, float Dt, float Length, bool bAssist)
{
	if (Car.Finish > 0 || Length <= 0.f)
	{
		return;
	}
	if (Input.bReset || FMath::Abs(Car.X) > HalfWidth + 250.f || Car.Height < -200.f)
	{
		Handling::Recover(Car);
		return;
	}
	// Keep the lateral spring and ramp crossing stable through short hitches.
	while (Dt > 0)
	{
		const float Step = FMath::Min(Dt, 1.f / 60.f);
		Handling::Step(Car, Input, Step, Length, bAssist);
		Dt -= Step;
	}
}

bool Bump(FCar& A, FCar& B, float Length)
{
	if (A.Grace > 0 || B.Grace > 0 || A.Finish > 0 || B.Finish > 0 || Length <= 0)
	{
		return false;
	}
	const float Longitudinal = Handling::TrackDelta(A.S, B.S, Length);
	const float Across = B.X - A.X;
	if (FMath::Abs(Longitudinal) >= 420 || FMath::Abs(Across) >= 230 || FMath::Abs(A.Height - B.Height) >= 150)
	{
		return false;
	}

	// Only transfer lateral impulses and speed. Moving either car directly along S
	// could push a stopped car over a gate outside the progress-validation step.
	const float Direction = Across == 0 ? 1.f : FMath::Sign(Across);
	const float Closing = FMath::Abs(A.Speed - B.Speed) + FMath::Abs(A.Side - B.Side);
	const float Impulse = 1050.f + FMath::Min(Closing * .32f, 1050.f);
	auto Hit = [Impulse](FCar& Target, const FCar& Other, float Sign)
	{
		Target.Grace = .45f;
		if (Target.Shield <= 0)
		{
			const float Ram = Other.Mods.Ram * (Other.bBoost && Other.Mods.bPowerRam ? 1.75f : 1.f);
			const float Force = Impulse * Ram / Target.Mods.Armor;
			Target.Side = Sign * FMath::Min(Force, 3500.f);
			Target.Speed *= 1.f - FMath::Min(.35f, Force / 12000.f);
			Target.Stun = FMath::Max(Target.Stun, FMath::Min(.30f, Force / 12500.f));
		}
	};
	Hit(A, B, -Direction);
	Hit(B, A, Direction);
	return true;
}

const FTrackZone* CrossZone(FCar& Car, float Before, float Clock, float Length)
{
	if (Car.Height > 120 || Car.S <= Before || Before < 0) return nullptr;
	const float LapStart = FMath::FloorToFloat(Before / Length) * Length;
	for (const FTrackZone& Zone : Zones)
	{
		const float S = LapStart + Zone.Fraction * Length;
		if (S <= Before || S > Car.S) continue;
		const float Across = Car.X - Zone.Center(Clock);
		if (Zone.bPad && FMath::Abs(Across) < 370)
		{
			Car.Speed = FMath::Min(10000.f, Car.Speed + 1650);
			Car.Boost = FMath::Min(100.f, Car.Boost + 25);
			return &Zone;
		}
		if (!Zone.bPad && Car.Shield <= 0 && Car.Grace <= 0 && FMath::Abs(Across) < 335)
		{
			Car.Side = FMath::Sign(Across + .01f) * 2200 / Car.Mods.Armor;
			Car.Speed *= 1.f - .28f / Car.Mods.Armor;
			Car.Grace = .55f;
			return &Zone;
		}
	}
	return nullptr;
}

FInput Pilot(const FView& View, int32 Index)
{
	const FCar& Car = View.Cars[Index];
	const float Ahead = Sample(Car.S + FMath::Max(600.f, Car.Speed * .55f), View.Length).Curvature;
	const float Bend = FMath::Clamp(Ahead * 13000.f, -1.f, 1.f);
	// Each driver favours a different pickup lane. Switch lanes for a pass, then
	// ease back toward the racing line rather than following the leader in lockstep.
	static constexpr float Lanes[Drivers] = { 0.f, -600.f, 0.f, 600.f };
	float Line = Lanes[Index] + Bend * 130.f;
	for (const FTrackZone& Zone : Zones)
	{
		const float Gap = Handling::TrackDelta(Car.S, Zone.Fraction * View.Length, View.Length);
		if (Gap > 0 && Gap < 7200)
		{
			if (Zone.bPad && FMath::Abs(Line-Zone.Lane) < 950)
			{
				Line = Zone.Lane;
			}
			else if (!Zone.bPad && Car.Shield <= 0)
			{
				const float Obstacle = Zone.Center(View.Clock + Gap / FMath::Max(Car.Speed, 2500.f));
				if (FMath::Abs(Obstacle - Line) < 535)
				{
					Line = Obstacle + (Line >= Obstacle ? 575 : -575);
				}
			}
		}
	}
	float Nearest = 2000.f;
	bool bTarget = false;
	bool bNearby = false;
	for (int32 I = 0; I < Drivers; ++I)
	{
		const FCar& Rival = View.Cars[I];
		if (I == Index || Rival.Finish > 0)
		{
			continue;
		}
		const float Gap = Handling::TrackDelta(Car.S, Rival.S, View.Length);
		bTarget |= Gap > 0 && Gap < 11000.f;
		bNearby |= FMath::Abs(Gap) < 1600.f;
		if (Gap > 0 && Gap < Nearest && FMath::Abs(Rival.X - Lanes[Index]) < 310 && Car.Speed > Rival.Speed)
		{
			Line = Rival.X + (Rival.X < 0 ? 500.f : -500.f);
			Nearest = Gap;
		}
	}

	static constexpr float Pace[Drivers] = { 1.f, .965f, .91f, .94f };
	const float CatchUp = FMath::Clamp((View.Cars[0].S - Car.S) / 350000.f, -.035f, .055f);
	const float Target = Handling::Cruise(Car) * (Pace[Index] + CatchUp - .11f * FMath::Abs(Bend));
	FInput Input;
	Input.Turn = FMath::Clamp((Line - Car.X) * .0019f - Car.Side * .00030f + .22f * Bend, -1.f, 1.f);
	Input.bBoost = Car.Speed > 2400 && FMath::Abs(Bend) < .54f && Car.Boost > (Car.bBoost ? 0.f : 56.f);
	Input.Gas = Car.Speed < Target || Input.bBoost ? 1.f : 0.f;
	Input.Brake = Car.Speed > Target + 950.f && !Input.bBoost ? .45f : 0.f;
	Input.bDrift = FMath::Abs(Bend) > .72f && Car.Boost < 75.f && FMath::Abs(Car.X) < 850;
	Input.bFire = Car.Item != EItem::None && Car.Cooldown <= 0 && Car.Charges > 0;
	if (Car.Item == EItem::Pulse || Car.Item == EItem::Shield)
	{
		Input.bFire &= bNearby;
	}
	else if (Car.Item == EItem::Rocket)
	{
		Input.bFire &= bTarget;
	}
	else if (Car.Item == EItem::Nitro)
	{
		Input.bFire &= Car.Boost < 55;
	}
	return Input;
}
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRaceNCheatDriveTest, "RaceNCheat.Arcade.Drive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext |
	EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FRaceNCheatDriveTest::RunTest(const FString& Parameters)
{
	using namespace Arcade;
	const float Length = TrackLength();
	if (!TestTrue(TEXT("Course is available"), Length > 0.f))
	{
		return false;
	}

	FInput Input;
	Input.Gas = 1;
	FCar Normal, Boosted;
	float MinCurve = 0, MaxCurve = 0;
	for (int32 I = 0; I < 1024; ++I)
	{
		const FRoadFrame F = Sample(Length*I / 1024, Length);
		MinCurve = FMath::Min(MinCurve, F.Curvature);
		MaxCurve = FMath::Max(MaxCurve, F.Curvature);
	}
	TestTrue(TEXT("Bends turn both ways and clear the barriers"),
		MinCurve < 0 && MaxCurve > 0 && FMath::Max(MaxCurve, -MinCurve)*HalfWidth < .25f);
	TestTrue(TEXT("The seam closes behind the starting grid"),
		Sample(-250, Length).Position.Equals(Sample(Length-250, Length).Position, .2));
	Drive(Normal, Input, .5f, Length, true);
	Input.bBoost = true;
	Drive(Boosted, Input, .5f, Length, true);
	TestTrue(TEXT("Throttle moves car"), Normal.S > 0);
	TestTrue(TEXT("Boost spends charge for acceleration"), Boosted.Speed > Normal.Speed && Boosted.Boost < 100);
	Input.bBoost = false;
	Input.bDrift = true;
	Input.Turn = .7f;
	Boosted.Speed = 4000;
	const float Charge = Boosted.Boost;
	Drive(Boosted, Input, .1f, Length, true);
	TestTrue(TEXT("Drift slides and outcharges passive regen"), Boosted.bDrift && Boosted.Side > 0 && Boosted.Boost > Charge + 1.f);

	FCar Jump;
	Jump.S = Length * 1.3f - 25.f;
	Jump.Speed = 5000;
	Drive(Jump, {}, .1f, Length, true);
	TestTrue(TEXT("Second lap ramp launches car"), Jump.Height > 0);
	Drive(Jump, {}, 2.f, Length, true);
	TestTrue(TEXT("Jump cleanly lands"), Jump.Height == 0 && Jump.Vertical == 0);
	Jump.Height = -500;
	const float Distance = Jump.S;
	Drive(Jump, {}, .1f, Length, true);
	TestTrue(TEXT("Recovery keeps progress and grants grace"), Jump.S == Distance && Jump.X == 0 && Jump.Grace > 0);

	FCar Runner;
	Runner.Speed = 4500;
	Runner.Boost = 30;
	Runner.S = Zones[0].Fraction * Length + 2;
	Runner.X = Zones[0].Lane;
	CrossZone(Runner, Runner.S-8, 0, Length);
	TestTrue(TEXT("Pad refills and launches"), Runner.Boost == 55 && Runner.Speed > 6000);
	Runner.S = Zones[1].Fraction * Length + 2;
	Runner.X = Zones[1].Center(4);
	Runner.Shield = 1;
	TestNull(TEXT("Shield bypasses buoy"), CrossZone(Runner, Runner.S-8, 4, Length));
	Runner.Shield = 0;
	CrossZone(Runner, Runner.S-8, 4, Length);
	TestTrue(TEXT("Buoy slows and shoves"), Runner.Side > 0 && Runner.Speed < 5000);

	FCar A, B;
	A.S = Length - 90;
	B.S = 100;
	B.Shield = 3;
	TestTrue(TEXT("Contact across lap seam"), Bump(A, B, Length));
	TestTrue(TEXT("Shield resists shove"), A.Side < 0 && B.Side == 0);
	TestFalse(TEXT("No repeat on next frame"), Bump(A, B, Length));

	FView View;
	View.Length = Length;
	for (int32 I = 0; I < Drivers; ++I)
	{
		View.Cars[I].S = -550.f * I;
	}
	for (int32 Frame = 0; Frame < 90 * 30; ++Frame)
	{
		for (int32 I = 0; I < Drivers; ++I)
		{
			Drive(View.Cars[I], Pilot(View, I), 1.f / 30.f, Length, true);
			for (int32 J = 0; J < I; ++J)
			{
				Bump(View.Cars[I], View.Cars[J], Length);
			}
		}
	}
	for (int32 I = 0; I < Drivers; ++I)
	{
		const FCar& Car = View.Cars[I];
		TestTrue(FString::Printf(TEXT("Pilot %d covers the circuit"), I), Car.S >= Length && FMath::Abs(Car.X) < HalfWidth);
	}
	return true;
}
#endif
