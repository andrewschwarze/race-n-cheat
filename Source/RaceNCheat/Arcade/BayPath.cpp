#include "ArcadeDrive.h"

namespace Arcade
{
namespace Bay
{
	constexpr int32 Count = 2048;

	// Resample the bay outline by arc length once. The fixed lookup also keeps
	// AI lookahead and the road builder on exactly the same bank and gradient.
	struct FCourse
	{
		FRoadFrame Frames[Count];
		float Length = 0;

		FCourse()
		{
			TArray<FVector> Points;
			TArray<double> Arc;
			for (int32 I = 0; I <= Count; ++I)
			{
				const double T = UE_TWO_PI * I / Count;
				// Vary the radius at two frequencies to alternate sweepers
				// and reverse curves. Both launch ramps sit on gentle bends.
				const double Radius = 41000 + 6300*cos(4*T + 8.78) + 2400*cos(3*T + 8.0);
				Points.Emplace(Radius * sin(T), -Radius * cos(T),
					5200 + 1850 * sin(2*T) + 760 * cos(5*T));
				Arc.Add(I ? Arc.Last() + FVector::Distance(Points[I], Points[I-1]) : 0.);
			}
			Length = Arc.Last();
			int32 J = 1;
			for (int32 I = 0; I < Count; ++I)
			{
				const double S = Arc.Last() * I / Count;
				while (Arc[J] < S)
				{
					++J;
				}
				Frames[I].Position = FMath::Lerp(Points[J-1], Points[J], (S - Arc[J-1]) / (Arc[J] - Arc[J-1]));
			}
			for (int32 I = 0; I < Count; ++I)
			{
				Frames[I].Rotation = (Frames[(I+2)%Count].Position - Frames[(I+Count-2)%Count].Position).Rotation();
			}
			for (int32 I = 0; I < Count; ++I)
			{
				FRoadFrame& F = Frames[I];
				const double Bend = FMath::FindDeltaAngleDegrees(Frames[(I+Count-6)%Count].Rotation.Yaw, Frames[(I+6)%Count].Rotation.Yaw);
				F.Curvature = FMath::DegreesToRadians(Bend) * Count / (12 * Length);
				F.Rotation.Roll = FMath::Clamp(F.Curvature * 170000.f, -18.f, 18.f);
			}
		}
	};

	const FCourse& Course()
	{
		static const FCourse Data;
		return Data;
	}
}

float TrackLength()
{
	return Bay::Course().Length;
}

float RampLift(const FCar& Car, float Length)
{
	const float Lap = FMath::Frac(Car.S / Length);
	for (float Ramp : {.30f, .72f})
	{
		const float Gap = (Ramp - Lap) * Length;
		if (Gap >= 0 && Gap < 1000 && FMath::Abs(Car.X) <= 800)
		{
			return 200 - .2f * Gap;
		}
		if (Gap < 0 && Gap > -2200 && Car.Height > 0)
		{
			return (1 + Gap / 2200) * 200;
		}
	}
	return 0;
}

FRoadFrame Sample(float S, float Length)
{
	const float Key = FMath::Frac(S / Length) * Bay::Count;
	const int32 I = FMath::FloorToInt(Key);
	const FRoadFrame& A = Bay::Course().Frames[(I + Bay::Count) % Bay::Count];
	const FRoadFrame& B = Bay::Course().Frames[(I + Bay::Count + 1) % Bay::Count];
	const float Alpha = Key - I;
	return { FMath::Lerp(A.Position, B.Position, Alpha), FMath::Lerp(A.Rotation, B.Rotation, Alpha),
		FMath::Lerp(A.Curvature, B.Curvature, Alpha) };
}
}
