#pragma once

#include "CoreMinimal.h"

namespace Arcade
{
	constexpr float HalfWidth = 1450.f;
	constexpr int32 LapCount = 7;
	constexpr int32 Gates = 12;
	constexpr int32 Drivers = 4;

	enum class EPhase : uint8 { Menu, Options, Countdown, Racing, Draft, Results, Paused };
	enum class EItem : uint8 { None, Rocket, Mine, Oil, Shield, Pulse, Nitro };
	enum class ECue : uint8 { Count, Go, Boost, Drift, Rocket, Impact, Drop, Shield, Pickup, Upgrade, Finish, Click, Jump };
	const TCHAR* ItemName(EItem Item);

	struct FMods
	{
		float Speed = 1, Accel = 1, Recharge = 1, Efficiency = 1, Grip = 1, Steer = 1, Air = 1, Drift = 1;
		float Armor = 1, Ram = 1, Radius = 1, Cooldown = 1, Shield = 1, Impact = 1, Pulse = 1;
		int32 Extra = 0;
		bool bDoubleMine = false, bPowerRam = false, bElectric = false;
	};

	struct FCar
	{
		// Centimeters, seconds. S is signed cumulative centerline distance, X positive right.
		float S = 0, X = 0, Speed = 0, Side = 0, Height = 0, Vertical = 0, Yaw = 0, Boost = 100;
		float Shield = 0, Oil = 0, Stun = 0, Cooldown = 0, Grace = 0, Finish = 0;
		bool bBoost = false, bDrift = false;
		int32 Gate = 0, Charges = 0, Place = 1;
		EItem Item = EItem::None;
		FMods Mods;
	};

	struct FInput
	{
		float Gas = 0, Brake = 0, Turn = 0;
		bool bDrift = false, bBoost = false, bFire = false, bReset = false;
	};

	struct FCard
	{
		FString Name, Detail, Category, Rarity;
		int32 Rank = 0, MaxRank = 3;
		FString Combo;
	};

	struct FView
	{
		EPhase Phase = EPhase::Menu;
		FCar Cars[Drivers];
		FCard Cards[3];
		float Length = 0, Clock = 0, Countdown = 0, ToastTime = 0;
		FString Toast;
		int32 Choice = 0;
		bool bSound = true, bAssist = true;
	};

	struct FRoadFrame
	{
		FVector Position;
		FRotator Rotation;
		// Signed change of heading in radians per cm, positive toward right.
		float Curvature = 0;
	};
}
