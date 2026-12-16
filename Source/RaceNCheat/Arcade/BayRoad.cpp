#include "ArcadeScene.h"
#include "ArcadeDrive.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

using namespace Arcade;

void AArcadeScene::Road(float Length)
{
	TArray<FVector> Points, Normals;
	TArray<FLinearColor> Colors;
	TArray<int32> Indices;
	const FLinearColor Orange(1,.145f,.012f), Edge(1,.32f,.018f), Yellow(1,.71f,.025f), Red(.92f,.024f,.055f), White(1,.92f,.83f), Black(.018f,.018f,.05f);
	constexpr int32 Count = 1200;
	for (int32 I = 0; I < Count; ++I)
	{
		const FRoadFrame A = Sample(Length * I / Count, Length);
		const FRoadFrame B = Sample(Length * (I+1) / Count, Length);
		const FTransform Start(A.Rotation, A.Position), End(B.Rotation, B.Position);
		auto Quad = [&](FVector L, FVector R, FLinearColor Color)
		{
			const int32 Base = Points.Num();
			Points.Append({Start.TransformPosition(L), Start.TransformPosition(R), End.TransformPosition(R), End.TransformPosition(L)});
			Indices.Append({Base, Base+1, Base+2, Base, Base+2, Base+3});
			const FVector Normal = FVector::CrossProduct(FVector::ForwardVector, R-L).GetSafeNormal();
			for (int32 J = 0; J < 4; ++J)
			{
				Colors.Add(Color);
				Normals.Add((J < 2 ? Start : End).TransformVector(Normal));
			}
		};
		if (I < 2)
		{
			for (int32 J = 0; J < 16; ++J)
			{
				Quad({0,-1320.+165*J,0}, {0,-1155.+165*J,0}, (I+J)%2 ? White : Black);
			}
		}
		else
		{
			Quad({0,-1320,0}, {0,1320,0}, I%12 == 0 ? FLinearColor(1,.165f,.013f) : Orange);
		}
		for (int32 Sign : { -1, 1 })
		{
			auto Strip = [&](double X, double Y, double Z, double H, FLinearColor Color)
			{
				const FVector L(0,Sign*X,Z), R(0,Sign*Y,H);
				Quad(Sign > 0 ? L : R, Sign > 0 ? R : L, Color);
			};
			Strip(1320,1350,0,0, Yellow);
			Strip(1350,1450,0,0, Edge);
			Strip(1450,1450,0,120, (I/2)%2 ? Red : White);
			Strip(1450,1530,120,120, (I/2)%2 ? Red : White);
			Strip(1530,1530,120,-82, Edge);
			if (I%4 == 0) Strip(875,890,3,3, Yellow);
			if (I%8 == 0) Strip(300,309,3,3, Edge);
		}
		Quad({0,1530,-82}, {0,-1530,-82}, Orange);
	}
	auto* Mesh = NewObject<UProceduralMeshComponent>(this);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetupAttachment(RootComponent);
	Mesh->RegisterComponent();
	Mesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Arcade/Ribbon.Ribbon")));
	Mesh->CreateMeshSection_LinearColor(0, Points, Indices, Normals, {}, Colors, {}, false, false);
}
