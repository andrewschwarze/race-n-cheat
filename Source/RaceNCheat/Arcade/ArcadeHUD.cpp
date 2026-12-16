#include "ArcadeHUD.h"
#include "ArcadeMode.h"
#include "ArcadeDrive.h"
#include "ArcadeTypes.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"

namespace ArcadeHUD
{
	using namespace Arcade;

	const FLinearColor Navy(FColor(13, 24, 58));
	const FLinearColor Blue(FColor(36, 53, 102));
	const FLinearColor White(FColor(250, 253, 255));
	const FLinearColor Mist(FColor(181, 207, 242));
	const FLinearColor Gold(FColor(255, 223, 49));
	const FLinearColor Mint(FColor(44, 248, 215));
	const FLinearColor Coral(FColor(255, 68, 88));

	FString RaceTime(float Seconds)
	{
		const int32 T = FMath::FloorToInt(Seconds * 100);
		return FString::Printf(TEXT("%02d:%02d.%02d"), T / 6000, (T / 100) % 60, T % 100);
	}

	FString Place(int32 Position)
	{
		static const TCHAR* Ordinals[] = {TEXT("1ST"), TEXT("2ND"), TEXT("3RD"), TEXT("4TH")};
		return Ordinals[FMath::Clamp(Position - 1, 0, 3)];
	}

	struct FLabel : public FCanvasTextStringViewItem
	{
		using FCanvasTextStringViewItem::FCanvasTextStringViewItem;
		using FCanvasTextStringViewItem::GetTextSize;
	};

	// Lay out against a 1280 x 720 safe area. Extend the scenery and edge panels
	// through the margins without stretching text or mouse targets.
	struct FLayout
	{
		UCanvas& Canvas;
		const FView& View;
		TArray<FBox2D>& Targets;
		float Unit;
		float Left;
		float Top;

		FLayout(UCanvas& InCanvas, const FView& InView, TArray<FBox2D>& InTargets)
			: Canvas(InCanvas), View(InView), Targets(InTargets)
		{
			Unit = FMath::Min(Canvas.SizeX / 1280.f, Canvas.SizeY / 720.f);
			Left = (Canvas.SizeX / Unit - 1280) * .5f;
			Top = (Canvas.SizeY / Unit - 720) * .5f;
		}

		FVector2D Pixel(float X, float Y) const
		{
			return FVector2D((X + Left) * Unit, (Y + Top) * Unit);
		}

		void Target(float X, float Y, float W, float H)
		{
			Targets.Emplace(Pixel(X, Y), Pixel(X + W, Y + H));
		}

		void Plate(float X, float Y, float W, float H, FLinearColor Tint, float Slant = 0)
		{
			FCanvasUVTri A{}, B{};
			A.V0_Pos = B.V0_Pos = Pixel(X + Slant, Y);
			A.V1_Pos = Pixel(X + Slant + W, Y);
			A.V2_Pos = B.V1_Pos = Pixel(X + W, Y + H);
			B.V2_Pos = Pixel(X, Y + H);
			A.V0_Color = A.V1_Color = A.V2_Color = Tint;
			B.V0_Color = B.V1_Color = B.V2_Color = Tint;
			Canvas.K2_DrawTriangle(nullptr, {A, B});
		}

		// H is the desired em size. Fit long labels horizontally within their panel.
		void Label(const FString& S, float X, float Y, float H, FLinearColor Tint, float MaxW, float Anchor = 0.f, bool bTilt = true)
		{
			// Canvas requires a valid UFont even when rendering a Slate typeface.
			FLabel Text(Pixel(X, Y), FStringView(S), UEngine::GetLargeFont(), Tint);
			if (!Text.Font)
			{
				return;
			}
			Text.SlateFontInfo = FCoreStyle::GetDefaultFontStyle(bTilt ? TEXT("BlackItalic") : TEXT("Bold"), .75f * H * Unit);
			const FVector2D Size = Text.GetTextSize(1.f);
			const double W = FMath::Min(Size.X, double(MaxW * Unit));
			Text.Scale.X = W / FMath::Max(Size.X, 1.);
			Text.Position.X -= W * Anchor;
			Text.Position.Y -= Size.Y * .5;
			Canvas.DrawItem(Text);
		}

		void Checkers(float X, float Y, float Tile, int32 Cols, int32 Rows, FLinearColor Color)
		{
			for (int32 J = 0; J < Rows; ++J)
			{
				for (int32 I = J % 2; I < Cols; I += 2)
				{
					Plate(X + (I - J * .2f) * Tile, Y + J * Tile, Tile, Tile, Color, Tile * .2f);
				}
			}
		}

		void Arrows(float X, float Y, float H, FLinearColor Color)
		{
			for (int32 I = 0; I < 2; ++I)
			{
				Plate(X + H * .5f, Y, H * .34f, H * .5f, Color, H * -.37f);
				Plate(X + H * .13f, Y + H * .5f, H * .34f, H * .5f, Color, H * .37f);
				X += H * .52f;
			}
		}

		void Button(const FString& Caption, float X, float Y, float Width)
		{
			const bool bHot = View.Choice == Targets.Num();
			Target(X, Y, Width + 14, 60);
			Plate(X, Y + 5, Width, 60, bHot ? Coral : Navy, 14);
			Plate(X, Y, Width, 60, bHot ? Gold : Blue, 14);
			Label(Caption, X + 30, Y + 30, 26, bHot ? Navy : White, Width - 93);
			if (bHot)
			{
				Arrows(X + Width - 50, Y + 17, 26, Navy);
			}
		}

		void Footer()
		{
			Plate(-Left, 660 + Top, 1280 + 2 * Left, 60, Navy);
			Label(TEXT("ARROWS  /  D-PAD     Move"), 52 - Left, 690 + Top, 17, Mist, 240, 0, false);
			Label(TEXT("ENTER  /  A     Select"), 320 - Left, 690 + Top, 17, White, 215, 0, false);
			Label(TEXT("SUNBURST BAY"), 1120 + Left, 690 + Top, 22, Mint, 220, 1);
			Label(FString::Printf(TEXT("%d LAPS"), LapCount), 1224 + Left, 690 + Top, 22, Gold, 84, 1);
		}

		void Menu()
		{
			Plate(-240 - Left, -Top, 660 + Left, 720 + 2 * Top, Coral, 154);
			Plate(-240 - Left, -Top, 648 + Left, 720 + 2 * Top, Gold, 154);
			Plate(-240 - Left, -Top, 640 + Left, 720 + 2 * Top, Navy, 154);
			if (View.Phase == EPhase::Menu)
			{
				Checkers(78, 55, 14, 9, 2, Mint);
				Plate(206, 55, 137, 11, Mint, 3);
				Plate(206, 72, 239, 11, Mint, 3);
				Label(TEXT("RACE"), 74, 145, 122, Blue, 293);
				Label(TEXT("RACE"), 76, 136, 122, White, 293);
				Plate(366, 101, 78, 79, Coral, 17);
				Label(TEXT("N"), 412, 141, 77, White, 65, .5f);
				Label(TEXT("CHEAT"), 52, 241, 127, Coral, 378);
				Label(TEXT("CHEAT"), 54, 233, 127, Gold, 378);
				Label(TEXT("SUNBURST BAY"), 64, 314, 28, Mint, 300);
				Checkers(310, 301, 12, 8, 2, Blue);
				Button(TEXT("START RACE"), 60, 381, 339);
				Button(TEXT("OPTIONS"), 60, 461, 339);
				Button(TEXT("QUIT"), 60, 541, 339);
			}
			else
			{
				const bool bOptions = View.Phase == EPhase::Options;
				Checkers(72, 94, 19, 10, 2, Mint);
				Label(bOptions ? TEXT("OPTIONS") : TEXT("PAUSED"), 58, 201, 82, Gold, 366);
				Button(bOptions ? (View.bSound ? TEXT("SOUND    ON") : TEXT("SOUND    OFF")) : TEXT("RESUME"), 60, 305, 350);
				Button(bOptions ? (View.bAssist ? TEXT("STEERING ASSIST    ON") : TEXT("STEERING ASSIST    OFF")) : TEXT("RESTART"), 60, 385, 350);
				Button(bOptions ? TEXT("BACK") : TEXT("MAIN MENU"), 60, 465, 350);

				Plate(622, 93, 561, 498, Navy, 48);
				Plate(670, 93, 560, 9, Mint, 1);
				Label(TEXT("CONTROLS"), 694, 154, 38, White, 287);
				static const TCHAR* Controls[][3] = {
					{TEXT("Accelerate / brake"), TEXT("W / S"), TEXT("RT / LT")},
					{TEXT("Steer"), TEXT("A / D"), TEXT("Left stick")},
					{TEXT("Drift"), TEXT("Space"), TEXT("X")},
					{TEXT("Boost"), TEXT("Shift"), TEXT("A")},
					{TEXT("Use item"), TEXT("E"), TEXT("B")},
					{TEXT("Recover"), TEXT("R"), TEXT("Y")},
					{TEXT("Pause"), TEXT("P"), TEXT("Start")}
				};
				for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(Controls)); ++I)
				{
					const float Y = 222 + I * 50;
					Label(Controls[I][0], 690, Y, 21, White, 198, 0, false);
					Label(Controls[I][1], 958, Y, 21, Gold, 116, .5f, false);
					Label(Controls[I][2], 1103, Y, 21, Mint, 116, .5f, false);
				}
			}
			Footer();
		}

		FLinearColor Paint(int32 Driver)
		{
			static const FLinearColor Colors[] = {Mint, Gold, FLinearColor(FColor(255, 102, 163)), FLinearColor(FColor(169, 242, 77))};
			return Colors[Driver];
		}

		void Results()
		{
			Plate(226, 66, 790, 552, Coral, 60);
			Plate(225, 55, 790, 552, Navy, 60);
			Checkers(337, 97, 22, 7, 2, Mint);
			Checkers(811, 97, 22, 7, 2, Mint);
			Label(View.Cars[0].Place == 1 ? TEXT("VICTORY!") : TEXT("FINISH!"), 641, 119, 61, Gold, 299, .5f);
			static const TCHAR* Names[] = {TEXT("YOU"), TEXT("MANGO"), TEXT("PIP"), TEXT("SPROUT")};
			for (int32 I = 0; I < Drivers; ++I)
			{
				const FCar& Car = View.Cars[I];
				const float Y = 222 + (Car.Place - 1) * 65;
				Plate(323, Y - 28, 629, 56, I == 0 ? Blue : Navy, 10);
				Plate(323, Y - 28, 10, 56, Paint(I), 10);
				Label(Place(Car.Place), 360, Y, 31, White, 90);
				Label(Names[I], 493, Y, 31, Paint(I), 180);
				Label(Car.Finish > 0 ? RaceTime(Car.Finish) : TEXT("On track"), 916, Y, 27, I == 0 ? White : Mist, 193, 1, false);
			}
			Button(TEXT("RESTART"), 312, 490, 291);
			Button(TEXT("MAIN MENU"), 649, 490, 291);
			Footer();
		}

		void Draft()
		{
			Label(TEXT("PICK AN UPGRADE"), 640, 102, 69, White, 815, .5f);
			Label(TEXT("Keep it for the rest of this race."), 640, 160, 25, Gold, 741, .5f, false);
			for (int32 I = 0; I < 3; ++I)
			{
				const FCard& Card = View.Cards[I];
				const bool bHot = View.Choice == I;
				const float X = 61 + I * 394;
				const float Y = bHot ? 211 : 232;
				const FLinearColor Accent = Card.Rarity.Equals(TEXT("Epic"), ESearchCase::IgnoreCase) ? FLinearColor(FColor(247, 142, 255))
					: Card.Rarity.Equals(TEXT("Rare"), ESearchCase::IgnoreCase) ? Mint : White;
				Target(X, Y, 371, 362);
				Plate(X, Y + 9, 352, 362, bHot ? Coral : Blue, 19);
				Plate(X, Y, 352, 362, bHot ? Gold : Blue, 19);
				Plate(X + 5, Y + 5, 342, 352, Navy, 19);
				Label(Card.Category.ToUpper(), X + 43, Y + 44, 20, Mist, 152);
				Label(Card.Rarity.ToUpper(), X + 335, Y + 44, 20, Accent, 121, 1);
				Plate(X + 42, Y + 75, 293, 3, Blue);
				Label(Card.Name.ToUpper(), X + 38, Y + 120, 35, White, 296);

				TArray<FString> Words;
				Card.Detail.ParseIntoArrayWS(Words);
				FString Line;
				float Baseline = Y + 168;
				for (const FString& Word : Words)
				{
					if (Line.Len() + Word.Len() > 26 && Baseline < Y + 193)
					{
						Label(Line, X + 36, Baseline, 21, Mist, 298, 0, false);
						Baseline += 27;
						Line.Reset();
					}
					Line += Word + TEXT(" ");
				}
				Label(Line, X + 36, Baseline, 21, Mist, 298, 0, false);
				if (!Card.Combo.IsEmpty())
				{
					Label(Card.Combo, X + 34, Y + 226, 20, Mint, 294);
				}
				Label(FString::Printf(TEXT("RANK   %d / %d"), Card.Rank, Card.MaxRank), X + 31, Y + 267, 19, White, 137);
				for (int32 R = 0; R < Card.MaxRank; ++R)
				{
					const float Segment = 136.f / Card.MaxRank;
					Plate(X + 183 + R * Segment, Y + 259, Segment - 6, 15, R < Card.Rank ? Mint : R == Card.Rank ? Gold : Blue, 4);
				}
				Plate(X, Y + 302, 352, 60, bHot ? Gold : Blue, 4);
				Label(bHot ? TEXT("INSTALL") : TEXT("SELECT"), X + 177, Y + 332, 24, bHot ? Navy : White, 181, .5f);
				if (bHot)
				{
					Arrows(X + 278, Y + 320, 24, Navy);
				}
			}
			Footer();
		}

		void Race()
		{
			const FCar& Car = View.Cars[0];
			const int32 Lap = FMath::Clamp(Car.Gate / Gates + 1, 1, LapCount);
			const int32 Speed = FMath::RoundToInt(FMath::Abs(Car.Speed) * .036f);

			Plate(-Left - 20, 24 - Top, 290, 77, Navy, 17);
			Plate(-Left - 20, 24 - Top, 157, 77, Gold, 17);
			Label(Place(Car.Place), 70 - Left, 61 - Top, 46, Navy, 106, .5f);
			Label(TEXT("LAP"), 205 - Left, 44 - Top, 17, Mist, 90, .5f);
			Label(FString::Printf(TEXT("%d / %d"), Lap, LapCount), 205 - Left, 76 - Top, 34, White, 93, .5f);
			Plate(1037 + Left, 24 - Top, 251, 64, Navy, 14);
			Label(RaceTime(View.Clock), 1159 + Left, 56 - Top, 34, White, 205, .5f);

			// A fixed map helps the driver anticipate the next turn.
			auto Map = [this](float S)
			{
				const FVector P = Sample(S, View.Length).Position;
				return Pixel(1168 + Left + P.X*.00162, 199 - Top + P.Y*.00162);
			};
			constexpr int32 Pieces = 72;
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				FVector2D Prev = Map(0);
				for (int32 I = 1; I <= Pieces; ++I)
				{
					const FVector2D End = Map(View.Length*I/Pieces);
					FCanvasLineItem Line(Prev, End);
					Line.SetColor(Pass ? Mist : Navy);
					Line.LineThickness = (Pass ? 3 : 9) * Unit;
					Canvas.DrawItem(Line);
					Prev = End;
				}
			}
			for (int32 I = Drivers - 1; I >= 0; --I)
			{
				const FVector2D Pos = Map(View.Cars[I].S);
				const float X = Pos.X / Unit - Left, Y = Pos.Y / Unit - Top;
				const float R = I == 0 ? 8 : 5;
				Plate(X-R-2,Y-R-2,2*R+4,2*R+4,Navy,2);
				Plate(X-R,Y-R,2*R,2*R,Paint(I),2);
			}

			// Lap strip. Align rivals to the player's lap so lapped cars stay at the correct end.
			Plate(416, 33 - Top, 448, 30, Navy, 7);
			Plate(442, 46 - Top, 384, 4, Blue);
			Checkers(833, 39 - Top, 6, 3, 3, White);
			for (int32 I = Drivers - 1; I >= 0; --I)
			{
				const float Progress = View.Cars[I].S / FMath::Max(View.Length, 1.f) - (Lap - 1);
				const float X = 442 + 384 * FMath::Clamp(Progress, 0.f, 1.f);
				Plate(X - 7, 41 - Top, 11, 14, Paint(I), 3);
				if (I == 0)
				{
					Plate(X - 9, 64 - Top, 16, 5, White, 1);
				}
			}

			const float Bottom = 720 + Top;
			Plate(955 + Left, Bottom - 147, 348, 116, Navy, 26);
			Label(FString::FromInt(Speed), 1129 + Left, Bottom - 110, 67, White, 137, 1);
			Label(TEXT("KM/H"), 1148 + Left, Bottom - 98, 23, Mist, 93);
			Label(Car.bDrift ? TEXT("DRIFT") : TEXT("BOOST"), 980 + Left, Bottom - 56, 18, Car.bDrift ? Gold : White, 69);
			for (int32 I = 0; I < 10; ++I)
			{
				const float X = 1059 + Left + I * 19;
				Plate(X, Bottom - 68, 16, 22, Blue, 5);
				const float Amount = FMath::Clamp(Car.Boost * .1f - I, 0.f, 1.f);
				if (Amount > 0)
				{
					Plate(X, Bottom - 68, 16 * Amount, 22, Car.bBoost ? Gold : Mint, 5);
				}
			}

			Plate(-Left - 24, Bottom - 121, 288, 90, Navy, 20);
			if (Car.Item != EItem::None && Car.Charges > 0)
			{
				Label(Car.Cooldown > 0 ? FString::Printf(TEXT("READY IN %.1f s"), Car.Cooldown) : TEXT("USE ITEM     E / B"), 28 - Left, Bottom - 96, 17, Mint, 216);
				Label(FString(ItemName(Car.Item)).ToUpper(), 26 - Left, Bottom - 59, 33, White, 167);
				Label(FString::Printf(TEXT("x%d"), Car.Charges), 240 - Left, Bottom - 59, 25, Gold, 43, 1);
			}
			else
			{
				Label(TEXT("ITEM SLOT"), 28 - Left, Bottom - 96, 17, Mint, 216);
				Label(TEXT("EMPTY"), 26 - Left, Bottom - 59, 33, Mist, 173);
			}
			if (Car.Shield > 0 || Car.Oil > 0)
			{
				Plate(-Left - 8, Bottom - 163, 206, 36, Car.Shield > 0 ? Mint : Coral, 8);
				Label(Car.Shield > 0 ? FString::Printf(TEXT("SHIELD    %.1f s"), Car.Shield) : TEXT("SLIDING!"), 28 - Left, Bottom - 145, 20, Navy, 154);
			}

			if (View.Phase == EPhase::Countdown || View.Clock < .78f)
			{
				const bool bGo = View.Phase == EPhase::Racing;
				Plate(509, 141, 240, 134, Navy, 30);
				Plate(509, 270, 240, 8, bGo ? Mint : Gold, 2);
				Label(bGo ? TEXT("GO!") : FString::FromInt(FMath::Max(1, FMath::CeilToInt(View.Countdown))), 642, 204, 112, bGo ? Mint : White, 207, .5f);
				Plate(294, Bottom - 99, 679, 62, Navy, 14);
				Label(TEXT("W / RT   Gas      A D / Stick   Steer      Space / X   Drift      Shift / A   Boost"), 640, Bottom - 68, 19, White, 639, .5f, false);
			}
			else if (View.ToastTime > 0 && !View.Toast.IsEmpty())
			{
				Plate(424, 100 - Top, 424, 48, Navy, 11);
				Label(View.Toast, 640, 124 - Top, 25, Gold, 388, .5f);
			}
		}
	};
}

int32 AArcadeHUD::Hit(float X, float Y) const
{
	return Targets.IndexOfByPredicate([X,Y](const FBox2D& Box)
	{
		return Box.IsInside(FVector2D(X, Y));
	});
}

void AArcadeHUD::DrawHUD()
{
	Super::DrawHUD();
	Targets.Reset();
	const AArcadeMode* Mode = GetWorld()->GetAuthGameMode<AArcadeMode>();
	if (!Mode || !Canvas || Canvas->SizeX <= 0 || Canvas->SizeY <= 0)
	{
		return;
	}

	ArcadeHUD::FLayout UI(*Canvas, Mode->View, Targets);
	using Arcade::EPhase;
	switch (Mode->View.Phase)
	{
	case EPhase::Menu:
	case EPhase::Options:
	case EPhase::Paused:
		UI.Menu();
		break;
	case EPhase::Racing:
	case EPhase::Countdown:
		UI.Race();
		break;
	case EPhase::Draft:
	case EPhase::Results:
		DrawRect(ArcadeHUD::Navy.CopyWithNewOpacity(.8f), 0, 0, Canvas->SizeX, Canvas->SizeY);
		if (Mode->View.Phase == EPhase::Draft)
		{
			UI.Draft();
		}
		else
		{
			UI.Results();
		}
		break;
	}
}
