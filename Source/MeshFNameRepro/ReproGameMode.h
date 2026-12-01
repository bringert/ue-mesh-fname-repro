#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MeshDescription.h"
#include "ReproGameMode.generated.h"

class UStaticMeshComponent;

/**
 * Creates small static meshes at runtime and destroys them again, the way
 * apps that stream or generate content do: each mesh is built from a mesh
 * description (UStaticMesh::BuildFromMeshDescriptions), shown on its own
 * UStaticMeshComponent and destroyed a few seconds later. Every 10 s it prints
 * the size of the FName table and groups the names added since a baseline.
 *
 * Command line (all optional):
 *   -MeshesPerSecond=10   meshes created per second
 *   -Live=50              meshes alive at once (the oldest is destroyed)
 *   -ExitAfter=600        quit after this many seconds (0 = never)
 */
UCLASS()
class AReproGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AReproGameMode();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void SpawnMesh();
	void Report();

	UPROPERTY()
	TObjectPtr<AActor> Holder;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> LiveComponents;

	FMeshDescription Triangle;
	double MeshesPerSecond = 10.0;
	int32 Live = 50;
	double StartTime = 0.0;
	double NextReport = 10.0;
	int64 Created = 0;
	int64 CreatedAtBaseline = 0;
	/** FName entries that existed at the baseline (30 s). */
	int32 BaselineEntries = -1;
	int32 BaselineNames = 0;
};
