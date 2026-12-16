#include "ArcadeScene.h"
#include "ArcadeDrive.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

using namespace Arcade;

namespace BayArt
{
	constexpr auto Ball = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	constexpr auto Box = TEXT("/Engine/BasicShapes/Cube.Cube");
	const FLinearColor Sky(.09f,.55f,1.28f), Sea(.005f,.30f,.58f), Foam(.07f,.83f,.85f), Sand(1,.69f,.26f);
	const FLinearColor Leaf(.08f,.65f,.16f), Rock(.05f,.25f,.39f), Gold(1,.59f,.008f), Ice(.025f,1.3f,2.1f);
	const FLinearColor Pink(1,.018f,.23f), Lime(.36f,1,.035f), Ink(.014f,.008f,.04f), Flare(3,.2f,.03f);

	UMaterialInstanceDynamic* Paint(USceneComponent* Component, FLinearColor Color, bool bGlow = false)
	{
		auto* Master = LoadObject<UMaterialInterface>(nullptr, bGlow ? TEXT("/Game/Arcade/Glow.Glow") : TEXT("/Game/Arcade/Plastic.Plastic"));
		auto* Material = UMaterialInstanceDynamic::Create(Master, Component);
		Material->SetVectorParameterValue(TEXT("Paint"), Color);
		return Material;
	}

	UStaticMesh* Model(const TCHAR* Asset)
	{
		const FString Path = Asset[0] == '/' ? FString(Asset) : FString::Printf(TEXT("/Game/Arcade/%s.%s"), Asset, Asset);
		return LoadObject<UStaticMesh>(nullptr, *Path);
	}
}

AArcadeScene::AArcadeScene()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Bay"));
}

UInstancedStaticMeshComponent* AArcadeScene::Batch(FName Key, const TCHAR* Asset, const FLinearColor* Color, bool bGlow)
{
	auto* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetStaticMesh(BayArt::Model(Asset));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	if (Color) Mesh->SetMaterial(0, BayArt::Paint(Mesh, *Color, bGlow));
	Mesh->RegisterComponent();
	Batches.Add(Key, Mesh);
	return Mesh;
}

void AArcadeScene::Build(float Length)
{
	using namespace BayArt;
	Road(Length);
	Batch("Sky", Ball, &Sky, true)->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(7500)));
	Batch("Water", Box, &Sea, true)->AddInstance(FTransform(FQuat::Identity, FVector(0,0,-50), FVector(6000,6000,1)));
	auto* Surf = Batch("Surf", Ball, &Foam, true);
	auto* Beach = Batch("Beach", Ball, &Sand);
	auto* Grass = Batch("Grass", Ball, &Leaf);
	auto* Hills = Batch("Islets", Ball, &Rock);
	auto* Palm = Batch("Palms", TEXT("Palm"));
	auto* Clouds = Batch("Clouds", TEXT("Cloud"));
	auto* Buoys = Batch("Buoys", TEXT("Buoy"));
	auto* Piers = Batch("Piers", TEXT("Support"));
	auto* GatesArt = Batch("Gates", TEXT("Gate"));
	auto* Ramps = Batch("Ramps", TEXT("Ramp"));
	auto* Marks = Batch("Marks", Box, &Gold, true);
	auto* Pads = Batch("Pads", Box, &Ink);
	auto* Stripes = Batch("Stripes", Box, &Ice, true);
	Batch("Bumpers", TEXT("Buoy"));
	for (const FTrackZone& Zone : Zones)
	{
		const FRoadFrame F = Sample(Length * Zone.Fraction, Length);
		const FQuat Q = F.Rotation.Quaternion();
		const FVector Center = F.Position + Q.GetRightVector() * Zone.Lane;
		if (Zone.bPad)
		{
			Pads->AddInstance(FTransform(Q, Center + Q.GetUpVector()*5, FVector(12,7.4,.12)));
			for (int32 J = -1; J <= 1; ++J)
			{
				for (float Sign : {1.f,-1.f})
				{
					Stripes->AddInstance(FTransform(Q*FRotator(0,-Sign*60,0).Quaternion(),
						Center + Q.RotateVector(FVector(J*345,Sign*145,16)), FVector(3.65,.94,.1)));
				}
			}
		}
		else
		{
			for (int32 J = -7; J <= 7; ++J)
			{
				Marks->AddInstance(FTransform(Q*FRotator(0,32,0).Quaternion(),
					Center + Q.RotateVector(FVector(0,J*117,7)), FVector(3,.55,.09)));
			}
		}
	}
	FRandomStream Rng(456);
	for (int32 I = 0; I < 96; ++I)
	{
		const float S = Length * I / 96.f;
		const FRoadFrame F = Sample(S, Length);
		const FQuat Q = F.Rotation.Quaternion();
		if (I % 8 == 0)
		{
			GatesArt->AddInstance(FTransform(Q, F.Position, FVector(1,1,I == 0 ? 1.15 : .88)));
		}
		if (I % 2 == 0)
		{
			// Align the top crossbar with the bank, keeping both ends below the deck.
			Piers->AddInstance(FTransform(Q, F.Position - Q.GetUpVector()*68, FVector(1,1,F.Position.Z/900)));
		}
		const float Side = I % 2 == 0 ? 1 : -1;
		const FVector Right = FRotationMatrix(FRotator(0,F.Rotation.Yaw,0)).GetUnitAxis(EAxis::Y) * Side;
		FVector Base = F.Position + Right * Rng.FRandRange(5200, 11600);
		Base.Z = 0;
		const FRotator Facing(0, Rng.FRandRange(-180,180), 0);
		Buoys->AddInstance(FTransform(Facing, Base - Right*3200, FVector(1.6f)));
		if (I % 3 != 0)
		{
			Surf->AddInstance(FTransform(Facing, Base, FVector(72,58,1.8f)));
			Beach->AddInstance(FTransform(Facing, Base, FVector(61,54,16)));
			Grass->AddInstance(FTransform(Facing, Base + FVector(0,0,500), FVector(44,39,12)));
			for (int32 J = -1; J <= 1; ++J)
			{
				Palm->AddInstance(FTransform(FRotator(0, J*107 + Facing.Yaw, 0), Base + FVector(800*J,0,970), FVector(Rng.FRandRange(1.6f,3.7f))));
			}
		}
		const double T = UE_TWO_PI * I / 96;
		const FVector Outer(cos(T),sin(T),0);
		const float Height = Rng.FRandRange(45,235);
		Hills->AddInstance(FTransform(Facing, Outer * Rng.FRandRange(80000,108000), FVector(228,260,Height)));
		Clouds->AddInstance(FTransform(Facing, Outer*Rng.FRandRange(39000,132000) + FVector(0,0,Rng.FRandRange(10800,29000)), FVector(Rng.FRandRange(1.8f,6.5f))));
	}
	for (const float Lip : { .30f, .72f })
	{
		const FRoadFrame F = Sample(Length * Lip - 1000, Length);
		Ramps->AddInstance(FTransform(F.Rotation, F.Position, FVector(1,.558f,1)));
		for (int32 J = 0; J < 5; ++J)
		{
			const FRoadFrame Arrow = Sample(Length*Lip - 1400 - J*380, Length);
			for (float Side : { -1.f, 1.f })
			{
				Marks->AddInstance(FTransform(Arrow.Rotation.Quaternion()*FRotator(0,-Side*65,0).Quaternion(),
					Arrow.Position+Arrow.Rotation.RotateVector(FVector(0,Side*340,7)), FVector(7.8f,.88f,.08f)));
			}
		}
	}

	const FLinearColor Paints[Drivers] = { Ice, Gold, Pink, Lime };
	for (int32 I = 0; I < Drivers; ++I)
	{
		auto* Car = NewObject<UStaticMeshComponent>(this);
		Car->SetupAttachment(RootComponent);
		Car->SetStaticMesh(Model(TEXT("Comet")));
		Car->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (I) Car->SetMaterialByName(TEXT("Body"), Paint(Car, Paints[I]));
		Car->RegisterComponent();
		Cars.Add(Car);
	}
	Batch("Boxes", Box, &Pink);
	Batch("Stars", Box, &Gold, true);
	Batch("Sparks", Ball, &Ice, true);
	Batch("Heat", Ball, &Flare, true);
	Batch("Tar", Ball, &Ink);
}

void AArcadeScene::Render(const FView& View, const FItems& Items)
{
	if (LastDrawTime == View.Clock) return;
	LastDrawTime = View.Clock;
	auto* Boxes = Batches.FindChecked("Boxes").Get();
	auto* Stars = Batches.FindChecked("Stars").Get();
	auto* Sparks = Batches.FindChecked("Sparks").Get();
	auto* Heat = Batches.FindChecked("Heat").Get();
	auto* Tar = Batches.FindChecked("Tar").Get();
	auto* Bumpers = Batches.FindChecked("Bumpers").Get();
	for (auto* Mesh : {Boxes, Stars, Sparks, Heat, Tar, Bumpers}) Mesh->ClearInstances();
	const float Time = View.Clock;
	for (const FTrackZone& Zone : Zones)
	{
		if (Zone.bPad) continue;
		const FRoadFrame F = Sample(View.Length * Zone.Fraction, View.Length);
		const FQuat Q = F.Rotation.Quaternion();
		const FVector Base = F.Position + Q.GetRightVector()*Zone.Center(Time);
		Bumpers->AddInstance(FTransform(Q, Base, FVector(1.5,1.5,1)));
		Heat->AddInstance(FTransform(Q, Base + Q.GetUpVector()*490, FVector(.95+.28*sin(Time*11))));
	}
	for (int32 I = 0; I < Drivers; ++I)
	{
		const FCar& Car = View.Cars[I];
		Cars[I]->SetVisibility(!Car.Finish || !I);
		if (Car.Finish && I) continue;
		const FRoadFrame F = Sample(Car.S, View.Length);
		const FQuat Base = F.Rotation.Quaternion();
		const FVector Ground = F.Position + Base.RotateVector(FVector(0,Car.X,5));
		const float Lift = RampLift(Car, View.Length);
		const FVector Center = Ground + Base.GetUpVector()*(Car.Height + Lift);
		const FQuat Q = Base * FRotator(Car.Vertical * .009 + (Lift > 0 && Car.Height <= 0 ? 10 : 0), Car.Yaw, Car.Side * .0016).Quaternion();
		Cars[I]->SetWorldLocationAndRotation(Center, Q);
		if (Car.bBoost || Car.bDrift)
		{
			for (float Side : {-1.f,1.f})
			{
				const float Tail = Car.bBoost ? 138 + 31*sin(Time*60) : 88;
				const FVector Pipe(-204, Side*(Car.bBoost ? 80 : 105), Car.bBoost ? 46 : 12);
				Sparks->AddInstance(FTransform(Q, Center+Q.RotateVector(Pipe-FVector(Tail,0,0)), FVector(Tail*.02,.29,.22)));
				for (int32 J = 0; J < 4; ++J)
				{
					const float Age = FMath::Frac(Time * 3.4f + J*.25f);
					const FVector Offset(Tail*(.4+1.85*Age), 28*Age*sin(Time*19+J), 39*Age*cos(J*3+Time*14));
					Stars->AddInstance(FTransform(Q, Center+Q.RotateVector(Pipe-Offset), FVector(.48,.14,.14)*(1-Age)));
				}
			}
		}
		if (Car.Shield > 0 || Car.Grace > 0)
		{
			for (int32 J = 0; J < 18; ++J)
			{
				const double T = UE_TWO_PI * J / 18 + Time*3;
				Sparks->AddInstance(FTransform(Q, Center+Q.RotateVector(FVector(270*cos(T),175*sin(T),85+24*sin(T*3))), FVector(.26f)));
			}
		}
	}
	for (const FThing& Thing : Items.Things)
	{
		if (!Thing.IsVisible()) continue;
		const FRoadFrame F = Sample(Thing.S, View.Length);
		const FQuat Q = F.Rotation.Quaternion();
		const FVector P = F.Position + Q.GetRightVector()*Thing.X;
		if (Thing.Owner < 0)
		{
			const FVector Spot = P + Q.GetUpVector()*(150 + 25*sin(Time*3));
			Boxes->AddInstance(FTransform(Q * FRotator(45,Time*80,35).Quaternion(), Spot, FVector(1.42f)));
			Stars->AddInstance(FTransform(Q * FRotator(45,-Time*80,35).Quaternion(), Spot, FVector(1.56f,.7f,1.56f)));
		}
		else if (Thing.Type == EItem::Oil)
		{
			Tar->AddInstance(FTransform(Q,P+Q.GetUpVector()*8,FVector(8,7,.14f)));
		}
		else if (Thing.Type == EItem::Mine)
		{
			Tar->AddInstance(FTransform(Q,P+Q.GetUpVector()*38,FVector(2.9f,2.9f,.85f)));
			Heat->AddInstance(FTransform(Q,P+Q.GetUpVector()*75,FVector(1.9f,1.9f,.65f)));
		}
		else
		{
			Heat->AddInstance(FTransform(Q,P+Q.GetUpVector()*95,FVector(2.3f,.87f,.87f)));
			Stars->AddInstance(FTransform(Q,P+Q.RotateVector(FVector(-194,0,95)),FVector(2.4f,.32f,.32f)));
		}
	}
	for (const FBurst& Burst : Items.Bursts)
	{
		const FRoadFrame F = Sample(Burst.S, View.Length);
		const double Radius = (1 - Burst.Life/.4) * Burst.Radius;
		auto* Mesh = Burst.Type == EItem::Shield || Burst.Type == EItem::Pulse ? Sparks : Heat;
		for (int32 J = 0; J < 24; ++J)
		{
			const double T = J * UE_TWO_PI / 24;
			const FVector P(Radius*cos(T),Burst.X+Radius*sin(T),65+Radius*.17*(J%3));
			Mesh->AddInstance(FTransform(FQuat::Identity, F.Position+F.Rotation.RotateVector(P), FVector(1.25*Burst.Life)));
		}
	}
}
