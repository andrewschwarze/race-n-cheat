#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArcadeItems.h"
#include "ArcadeScene.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;

UCLASS()
class AArcadeScene : public AActor
{
	GENERATED_BODY()

public:
	AArcadeScene();
	void Build(float Length);
	void Render(const Arcade::FView& View, const Arcade::FItems& Items);

private:
	float LastDrawTime = -1;
	UPROPERTY()
	TMap<FName, TObjectPtr<UInstancedStaticMeshComponent>> Batches;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Cars;

	UInstancedStaticMeshComponent* Batch(FName Key, const TCHAR* Asset, const FLinearColor* Color = nullptr, bool bGlow = false);
	void Road(float Length);
};
