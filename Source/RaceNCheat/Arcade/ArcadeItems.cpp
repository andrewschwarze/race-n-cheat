#include "ArcadeItems.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace Arcade
{
namespace Loot
{
	struct FEffect
	{
		const TCHAR* Label;
		ECue Cue;
		float Cooldown, Duration, Radius;
	};

	// Indexed by EItem. Durations in seconds, collision radii in cm.
	constexpr FEffect Effects[] = {
		{ TEXT("Empty"),     ECue::Pickup, 0, 0, 240 },
		{ TEXT("Rocket"),    ECue::Rocket, 1.4f, 2.5f, 340 },
		{ TEXT("Mine"),      ECue::Drop,   1.2f, 16.f, 295 },
		{ TEXT("Oil slick"), ECue::Drop,   1.6f, 10.f, 395 },
		{ TEXT("Shield"),    ECue::Shield, 4.5f, 4.f, 0 },
		{ TEXT("Shockwave"), ECue::Impact, 2.f, 0, 1850 },
		{ TEXT("Nitro"),     ECue::Boost,  1.5f, 0, 0 }
	};
	static_assert(UE_ARRAY_COUNT(Effects) == int32(EItem::Nitro) + 1);

	static const FEffect& Effect(EItem Type)
	{
		return Effects[int32(Type)];
	}

	static float Delta(float From, float To, float Length)
	{
		const float Gap = To - From;
		return Gap - FMath::RoundToFloat(Gap / Length) * Length;
	}

	static void Toast(FView& View, const FString& Message)
	{
		View.Toast = Message;
		View.ToastTime = 1.25f;
	}

	static void Collect(FCar& Car)
	{
		Car.Item = EItem(FMath::RandRange(1, int32(EItem::Nitro)));
		Car.Charges = 1 + Car.Mods.Extra;
	}

	static void Seek(FThing& Thing, const FView& View, float Dt)
	{
		float Ahead = 15000.f;
		float Line = Thing.X;
		for (int32 I = 0; I < Drivers; ++I)
		{
			const FCar& Rival = View.Cars[I];
			const float Gap = Delta(Thing.S, Rival.S, View.Length);
			if (I != Thing.Owner && Rival.Finish <= 0 && Gap > 0 && Gap < Ahead)
			{
				Ahead = Gap;
				Line = Rival.X;
			}
		}
		Thing.X = FMath::FInterpConstantTo(Thing.X, Line, Dt, 2850.f);
		Thing.S += Dt * 12000.f;
	}
}

const TCHAR* ItemName(EItem Item)
{
	return Loot::Effect(Item).Label;
}

void FItems::Reset(float Length)
{
	Things.Reset();
	Bursts.Reset();
	for (const float Fraction : { .018f, .117f, .202f, .277f, .383f, .480f, .563f, .66f, .797f, .91f })
	{
		for (const float X : { -600.f, 0.f, 600.f })
		{
			Things.Add(FThing{ EItem::None, Fraction * Length, X });
		}
	}
}

void FItems::Tick(FView& View, const FInput* Inputs, float Dt, TFunctionRef<void(ECue)> Sound)
{
	if (View.Length <= 0)
	{
		return;
	}
	for (FBurst& Burst : Bursts)
	{
		Burst.Life -= Dt;
	}
	Bursts.RemoveAllSwap([](const FBurst& Burst) { return Burst.Life <= 0; });

	auto Hit = [&](const FThing& Thing, int32 Victim)
	{
		FCar& Target = View.Cars[Victim];
		const FMods& Mods = View.Cars[Thing.Owner].Mods;
		const bool bBlocked = Target.Shield > 0;
		if (!bBlocked)
		{
			const float Force = Mods.Impact / Target.Mods.Armor;
			const float Sign = Target.X < Thing.X ? -1.f : 1.f;
			if (Thing.Type == EItem::Oil)
			{
				Target.Oil = 1.8f * Force;
				Target.Side = Sign * 1350.f;
			}
			else
			{
				const bool bPulse = Thing.Type == EItem::Pulse;
				Target.Side = Sign * (bPulse ? 3300.f : 1850.f) * Force;
				Target.Speed *= 1.f - FMath::Min(.55f, (bPulse ? .20f : .33f) * Force);
				Target.Stun = (bPulse ? (Mods.bElectric ? 1.25f : 0.f) : .45f) * Force;
				if (bPulse && Mods.bElectric)
				{
					Target.Boost = FMath::Max(0.f, Target.Boost - 35.f);
				}
			}
		}
		Target.Grace = .80f;
		Bursts.Add(FBurst{ Target.S, Target.X, .4f, bBlocked ? EItem::Shield : Thing.Type, 500 });
		if (Victim == 0 || Thing.Owner == 0)
		{
			Sound(bBlocked ? ECue::Shield : ECue::Impact);
			const TCHAR* Result = bBlocked ? TEXT("Blocked") : (Victim == 0 ? TEXT("Hit by") : TEXT("Direct hit"));
			Loot::Toast(View, FString::Printf(TEXT("%s  /  %s"), Result, ItemName(Thing.Type)));
		}
	};

	// Activate first so new shields can intercept incoming projectiles on this frame.
	for (int32 I = 0; I < Drivers; ++I)
	{
		FCar& Car = View.Cars[I];
		if (Car.Finish > 0 || !Inputs[I].bFire || Car.Cooldown > 0 || Car.Item == EItem::None || Car.Charges <= 0)
		{
			continue;
		}
		const Loot::FEffect& Def = Loot::Effect(Car.Item);
		const FThing Thing{ Car.Item, Car.S, Car.X, I, Def.Duration };
		Car.Cooldown = Def.Cooldown / Car.Mods.Cooldown;
		if (I == 0)
		{
			Sound(Def.Cue);
			Loot::Toast(View, Def.Label);
		}
		switch (Car.Item)
		{
		case EItem::Rocket:
			Things.Add(Thing);
			break;
		case EItem::Mine:
		case EItem::Oil:
			{
				FThing Trap = Thing;
				Trap.S -= 350.f;
				Things.Add(Trap);
				if (Thing.Type == EItem::Mine && Car.Mods.bDoubleMine)
				{
					Trap.X += Trap.X > 0 ? -600.f : 600.f;
					Things.Add(Trap);
				}
				break;
			}
		case EItem::Shield:
			Car.Shield = Def.Duration * Car.Mods.Shield;
			Car.Oil = Car.Stun = 0;
			Bursts.Add(FBurst{ Car.S, Car.X, .4f, Car.Item });
			break;
		case EItem::Pulse:
			{
				const float Radius = Def.Radius * Car.Mods.Pulse;
				Bursts.Add(FBurst{ Car.S, Car.X, .4f, Car.Item, Radius });
				for (int32 J = 0; J < Drivers; ++J)
				{
					const FCar& Rival = View.Cars[J];
					const float Gap = Loot::Delta(Car.S, Rival.S, View.Length);
					if (J != I && Rival.Finish <= 0 && Rival.Grace <= 0 &&
						FMath::Square(Gap) + FMath::Square(Car.X - Rival.X) < FMath::Square(Radius))
					{
						Hit(Thing, J);
					}
				}
				break;
			}
		case EItem::Nitro:
			Car.Boost = FMath::Min(100.f, Car.Boost + 65.f);
			Car.Speed = FMath::Min(9000.f, Car.Speed + 1400.f);
			Bursts.Add(FBurst{ Car.S, Car.X, .4f, Car.Item });
			break;
		default:
			break;
		}
		if (--Car.Charges <= 0)
		{
			Car.Item = EItem::None;
		}
	}

	for (FThing& Thing : Things)
	{
		const bool bBox = Thing.Owner < 0;
		if (bBox)
		{
			if (!Thing.IsVisible())
			{
				Thing.Life += Dt;
				continue;
			}
		}
		else
		{
			Thing.Life -= Dt;
			if (Thing.Life <= 0)
			{
				continue;
			}
			if (Thing.Type == EItem::Rocket)
			{
				Loot::Seek(Thing, View, Dt);
			}
		}
		for (int32 I = 0; I < Drivers; ++I)
		{
			FCar& Car = View.Cars[I];
			if (I == Thing.Owner || Car.Finish > 0 || (bBox ? Car.Charges > 0 : Car.Grace > 0))
			{
				continue;
			}
			const float Radius = Loot::Effect(Thing.Type).Radius * (bBox ? Car.Mods.Radius : 1.f);
			const float Gap = Loot::Delta(Thing.S, Car.S, View.Length);
			if (Car.Height > (bBox ? 210.f : 130.f) || FMath::Square(Gap) + FMath::Square(Car.X - Thing.X) > FMath::Square(Radius))
			{
				continue;
			}
			if (bBox)
			{
				Loot::Collect(Car);
				Thing.Life = -2.5f;
				if (I == 0)
				{
					Sound(ECue::Pickup);
					Loot::Toast(View, FString::Printf(TEXT("+ %s"), ItemName(Car.Item)));
				}
			}
			else
			{
				Hit(Thing, I);
				if (Thing.Type == EItem::Oil)
				{
					continue;
				}
				Thing.Life = 0;
			}
			break;
		}
	}
	Things.RemoveAllSwap([](const FThing& Thing) { return Thing.Owner >= 0 && Thing.Life <= 0; });
}
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRaceNCheatItemsTest, "RaceNCheat.Arcade.Items",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext |
	EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FRaceNCheatItemsTest::RunTest(const FString& Parameters)
{
	using namespace Arcade;
	FView View;
	View.Length = 200000;
	FItems Items;
	Items.Reset(View.Length);
	FInput Inputs[Drivers];
	FCar& Player = View.Cars[0];
	FCar& Rival = View.Cars[1];
	View.Cars[2].Finish = View.Cars[3].Finish = 1;
	auto Tick = [&]() { Items.Tick(View, Inputs, 1.f / 60.f, [](ECue) {}); };
	Player.S = Items.Things[0].S;
	Player.X = Items.Things[0].X;
	Player.Mods.Extra = 1;
	Tick();
	TestTrue(TEXT("Collect bonus charge and hide box"), Player.Item != EItem::None && Player.Charges == 2 && !Items.Things[0].IsVisible());

	auto Use = [&](EItem Type)
	{
		Player.Cooldown = 0;
		Player.Item = Type;
		Player.Charges = 1;
		Inputs[0].bFire = true;
		Tick();
		Inputs[0].bFire = false;
	};
	Items.Things.Reset();
	Player = FCar{};
	Player.Mods.bDoubleMine = true;
	Rival.S = 2000;
	Use(EItem::Mine);
	TestTrue(TEXT("Double mine spends one charge"), Items.Things.Num() == 2 && Player.Charges == 0 && Player.Cooldown > 0);
	Player.S = Rival.S = -350;
	Tick();
	TestTrue(TEXT("Owner immune, rival disrupted"), Player.Stun == 0 && Rival.Stun > 0);

	Rival = FCar{};
	Player.S = 350;
	Use(EItem::Oil);
	TestTrue(TEXT("Oil changes handling"), Rival.Oil > 0 && Rival.Side != 0);
	Items.Things.Reset();
	Rival = FCar{};
	Rival.S = Player.S + 2000;
	Use(EItem::Rocket);
	for (int32 Frame = 0; Frame < 10; ++Frame)
	{
		Tick();
	}
	TestTrue(TEXT("Rocket reaches target and expires"), Rival.Stun > 0 && Items.Things.IsEmpty());
	Rival = FCar{};
	Player.Mods.bElectric = true;
	Use(EItem::Pulse);
	TestTrue(TEXT("Electric pulse drains nitro and shoves"), Rival.Boost < 100 && Rival.Side != 0 && Rival.Stun > 0);

	Use(EItem::Shield);
	Rival.Item = EItem::Pulse;
	Rival.Charges = 1;
	Inputs[1].bFire = true;
	Tick();
	TestTrue(TEXT("Shield blocks rival pulse"), Player.Shield > 0 && Player.Side == 0 && Rival.Charges == 0);
	Player.Boost = 0;
	Use(EItem::Nitro);
	TestTrue(TEXT("Nitro refills and accelerates"), Player.Boost > 0 && Player.Speed > 0);
	Items.Reset(View.Length);
	TestTrue(TEXT("Reset clears all temporary effects"), Items.Bursts.IsEmpty() && Items.Things.Num() == 30);
	return true;
}
#endif
