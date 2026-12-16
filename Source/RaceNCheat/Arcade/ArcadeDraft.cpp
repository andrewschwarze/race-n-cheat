#include "ArcadeDraft.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace Arcade
{
namespace Cards
{
	struct FUpgrade
	{
		FName Id;
		const TCHAR* Title;
		const TCHAR* Detail;
		const TCHAR* Family;
		float FMods::*Stat;
		float Gain;
		int32 Cap = 3;
		int32 Weight = 10;
	};

	const FUpgrade Pool[] = {
		{"Velocity", TEXT("Overdrive"), TEXT("+8% top speed"), TEXT("Speed"), &FMods::Speed, .08f, 3, 6},
		{"Launch", TEXT("Snap start"), TEXT("+25% acceleration"), TEXT("Speed"), &FMods::Accel, .25f},
		{"Tank", TEXT("Big tank"), TEXT("+35% nitro duration"), TEXT("Speed"), &FMods::Efficiency, .35f},
		{"Charge", TEXT("Solar cells"), TEXT("+60% nitro recharge"), TEXT("Speed"), &FMods::Recharge, .60f},
		{"Tread", TEXT("Sticky tires"), TEXT("+25% grip on turns"), TEXT("Handling"), &FMods::Grip, .25f},
		{"Turn", TEXT("Quick rack"), TEXT("+15% steering speed"), TEXT("Handling"), &FMods::Steer, .15f, 2},
		{"Glide", TEXT("Wing tips"), TEXT("+80% air control"), TEXT("Handling"), &FMods::Air, .80f, 2, 6},
		{"Slide", TEXT("Side hustle"), TEXT("+40% drift grip and charge"), TEXT("Handling"), &FMods::Drift, .40f, 2},
		{"Shell", TEXT("Roll cage"), TEXT("+35% impact resistance"), TEXT("Defense"), &FMods::Armor, .35f},
		{"Bumper", TEXT("Bull bar"), TEXT("+50% ram strength"), TEXT("Attack"), &FMods::Ram, .50f},
		{"Magnet", TEXT("Box magnet"), TEXT("+65% pickup reach"), TEXT("Utility"), &FMods::Radius, .65f},
		{"Reload", TEXT("Fast hands"), TEXT("+60% item cooldown rate"), TEXT("Utility"), &FMods::Cooldown, .60f, 2},
		{"Bubble", TEXT("Safe space"), TEXT("+80% shield duration"), TEXT("Defense"), &FMods::Shield, .80f, 2},
		{"Boom", TEXT("Big splash"), TEXT("+45% hit strength"), TEXT("Attack"), &FMods::Impact, .45f, 2, 6},
		{"Wave", TEXT("Bass drop"), TEXT("+50% shockwave radius"), TEXT("Attack"), &FMods::Pulse, .50f, 2, 6},
		{"Twin", TEXT("Double dip"), TEXT("+1 charge per pickup"), TEXT("Utility"), nullptr, 0, 1, 3}
	};

	struct FCombo
	{
		FName First;
		FName Second;
		bool FMods::*Flag;
		const TCHAR* Effect;
	};

	const FCombo Combos[] = {
		{"Boom", "Magnet", &FMods::bDoubleMine, TEXT("Double mines")},
		{"Bumper", "Tank", &FMods::bPowerRam, TEXT("Nitro-powered rams")},
		{"Wave", "Charge", &FMods::bElectric, TEXT("Stunning shockwaves")}
	};

	static FString Hint(FName Id, const TMap<FName, int32>& Ranks)
	{
		for (const auto& Combo : Combos)
		{
			if (Id != Combo.First && Id != Combo.Second)
			{
				continue;
			}
			const FName Partner = Id == Combo.First ? Combo.Second : Combo.First;
			if (Ranks.FindRef(Partner) > 0)
			{
				return FString(Ranks.FindRef(Id) ? TEXT("Active  /  ") : TEXT("Unlocks  /  ")) + Combo.Effect;
			}
			for (const auto& Upgrade : Pool)
			{
				if (Upgrade.Id == Partner)
				{
					return FString(TEXT("Pair with ")) + Upgrade.Title;
				}
			}
		}
		return {};
	}
}

void FDraft::Deal(FView& View, FRandomStream& Random)
{
	TArray<const Cards::FUpgrade*> Remaining;
	int32 Total = 0;
	for (const auto& Def : Cards::Pool)
	{
		if (Def.Weight > 0 && Ranks.FindRef(Def.Id) < Def.Cap)
		{
			Remaining.Add(&Def);
			Total += Def.Weight;
		}
	}
	for (int32 Slot = 0; Slot < 3; ++Slot)
	{
		if (Total == 0)
		{
			Offer[Slot] = NAME_None;
			View.Cards[Slot] = {};
			continue;
		}
		int32 Roll = Random.RandHelper(Total);
		for (int32 I = 0; I < Remaining.Num(); ++I)
		{
			const auto& Def = *Remaining[I];
			Roll -= Def.Weight;
			if (Roll < 0)
			{
				Offer[Slot] = Def.Id;
				View.Cards[Slot] = {Def.Title, Def.Detail, Def.Family,
					Def.Weight <= 3 ? TEXT("Epic") : Def.Weight <= 6 ? TEXT("Rare") : TEXT("Common"),
					Ranks.FindRef(Def.Id), Def.Cap, Cards::Hint(Def.Id, Ranks)};
				Total -= Def.Weight;
				Remaining.RemoveAtSwap(I);
				break;
			}
		}
	}
}

void FDraft::Rebuild(FCar& Car) const
{
	FMods& Mods = Car.Mods;
	Mods = {};
	for (const auto& Def : Cards::Pool)
	{
		if (Def.Stat)
		{
			Mods.*Def.Stat += Ranks.FindRef(Def.Id) * Def.Gain;
		}
	}
	Mods.Extra = Ranks.FindRef("Twin");
	for (const auto& Combo : Cards::Combos)
	{
		Mods.*Combo.Flag = Ranks.FindRef(Combo.First) > 0 && Ranks.FindRef(Combo.Second) > 0;
	}
}

void FDraft::Choose(FView& View, int32 Index)
{
	if (Index < 0 || Index >= 3 || Offer[Index].IsNone())
	{
		return;
	}
	FCar& Car = View.Cars[0];
	const FMods Before = Car.Mods;
	++Ranks.FindOrAdd(Offer[Index]);
	for (FName& Id : Offer)
	{
		Id = NAME_None;
	}
	Rebuild(Car);
	View.ToastTime = 2.4f;
	View.Toast = View.Cards[Index].Name + TEXT(" equipped");
	for (const auto& Combo : Cards::Combos)
	{
		if (Car.Mods.*Combo.Flag && !(Before.*Combo.Flag))
		{
			View.Toast = FString(TEXT("Combo! ")) + Combo.Effect;
		}
	}
}

void FDraft::Remove(FCar& Car, FName Id)
{
	Ranks.Remove(Id);
	Rebuild(Car);
}
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRaceNCheatDraftTest, "RaceNCheat.Arcade.Draft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext |
	EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FRaceNCheatDraftTest::RunTest(const FString& Parameters)
{
	using namespace Arcade;
	FView View;
	FDraft Draft;
	FRandomStream Random(407);
	FCar& Car = View.Cars[0];

	// Exercise actual weighted deals and choices with a repeatable sequence.
	auto Pick = [&](const TCHAR* Title)
	{
		for (int32 Attempt = 0; Attempt < 128; ++Attempt)
		{
			Draft.Deal(View, Random);
			for (int32 Slot = 0; Slot < 3; ++Slot)
			{
				const FCard& Card = View.Cards[Slot];
				if (Card.Name == Title)
				{
					Draft.Choose(View, Slot);
					return Card;
				}
			}
		}
		AddError(FString(TEXT("Upgrade never offered: ")) + Title);
		return FCard{};
	};

	for (int32 Rank = 0; Rank < 3; ++Rank)
	{
		const FCard Card = Pick(TEXT("Snap start"));
		TestEqual(TEXT("Offer shows current rank"), Card.Rank, Rank);
		Draft.Choose(View, 0);
		TestEqual(TEXT("One selection per deal"), Car.Mods.Accel, 1.f + (Rank + 1) * .25f);
	}
	for (int32 Deal = 0; Deal < 32; ++Deal)
	{
		Draft.Deal(View, Random);
		TSet<FString> Names;
		for (const FCard& Card : View.Cards)
		{
			TestTrue(TEXT("Exclude capped upgrades"), Card.Name != TEXT("Snap start") && Card.Rank < Card.MaxRank);
			Names.Add(Card.Name);
		}
		TestEqual(TEXT("Three unique cards"), Names.Num(), 3);
	}

	TestTrue(TEXT("Reveal matching partner"), Pick(TEXT("Box magnet")).Combo.Contains(TEXT("Big splash")));
	TestFalse(TEXT("First upgrade alone does not unlock combo"), Car.Mods.bDoubleMine);
	TestTrue(TEXT("Offer previews synergy"), Pick(TEXT("Big splash")).Combo.Contains(TEXT("Double mines")));
	TestTrue(TEXT("Two upgrades enable double mines"), Car.Mods.bDoubleMine);
	Pick(TEXT("Big tank"));
	Pick(TEXT("Bull bar"));
	Pick(TEXT("Solar cells"));
	Pick(TEXT("Bass drop"));
	TestTrue(TEXT("Independent synergies stack"), Car.Mods.bDoubleMine && Car.Mods.bElectric && Car.Mods.bPowerRam);
	Draft.Remove(Car, "Boom");
	TestTrue(TEXT("Removing one partner clears only its effects"),
		!Car.Mods.bDoubleMine && Car.Mods.Impact == 1.f && Car.Mods.Radius > 1.f && Car.Mods.bPowerRam && Car.Mods.bElectric);
	Draft.Remove(Car, "Launch");
	TestEqual(TEXT("Remove all ranks"), Car.Mods.Accel, 1.f);
	return true;
}
#endif
