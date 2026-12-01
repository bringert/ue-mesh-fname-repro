#include "ReproGameMode.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Materials/Material.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "StaticMeshAttributes.h"
#include "TimerManager.h"
#include "UObject/UObjectArray.h"
#include <cstdio>

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, MeshFNameRepro, "MeshFNameRepro");

AReproGameMode::AReproGameMode()
{
	DefaultPawnClass = nullptr;
	PrimaryActorTick.bCanEverTick = true;
}

void AReproGameMode::BeginPlay()
{
	Super::BeginPlay();
	const TCHAR* Cmd = FCommandLine::Get();
	FParse::Value(Cmd, TEXT("MeshesPerSecond="), MeshesPerSecond);
	FParse::Value(Cmd, TEXT("Live="), Live);
	double ExitAfter = 0.0;
	FParse::Value(Cmd, TEXT("ExitAfter="), ExitAfter);

	// One triangle, shared by every mesh.
	FStaticMeshAttributes Attributes(Triangle);
	Attributes.Register();
	const FPolygonGroupID Group = Triangle.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Material");
	const FVector3f Corners[3] = {{0, 0, 0}, {0, 100, 0}, {0, 0, 100}};
	TArray<FVertexInstanceID> Instances;
	for (const FVector3f& Corner : Corners)
	{
		const FVertexID Vertex = Triangle.CreateVertex();
		Attributes.GetVertexPositions()[Vertex] = Corner;
		const FVertexInstanceID Instance = Triangle.CreateVertexInstance(Vertex);
		Attributes.GetVertexInstanceNormals()[Instance] = FVector3f(-1, 0, 0);
		Attributes.GetVertexInstanceTangents()[Instance] = FVector3f(0, 1, 0);
		Attributes.GetVertexInstanceBinormalSigns()[Instance] = 1.0f;
		Attributes.GetVertexInstanceUVs()[Instance] = FVector2f(Corner.Y / 100, Corner.Z / 100);
		Instances.Add(Instance);
	}
	Triangle.CreateTriangle(Group, Instances);

	Holder = GetWorld()->SpawnActor<AActor>(FVector(500, 0, 0), FRotator::ZeroRotator);
	Holder->SetRootComponent(NewObject<USceneComponent>(Holder, TEXT("Root")));
	Holder->GetRootComponent()->RegisterComponent();

	printf("Mesh FName repro: %.0f meshes/s, %d alive at once\n", MeshesPerSecond, Live);
	fflush(stdout);
	StartTime = FPlatformTime::Seconds();
	if (ExitAfter > 0)
	{
		FTimerHandle H;
		GetWorld()->GetTimerManager().SetTimer(H, [] { FPlatformMisc::RequestExit(false); }, ExitAfter, false);
	}
}

void AReproGameMode::SpawnMesh()
{
	// The usual runtime pattern: a component, and a mesh with no name of its
	// own (so an auto-numbered one, StaticMesh_<n>) owned by the component.
	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Holder);
	UStaticMesh* Mesh = NewObject<UStaticMesh>(Component);
	Mesh->GetStaticMaterials().Add(FStaticMaterial(UMaterial::GetDefaultMaterial(MD_Surface), TEXT("Material")));
	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bBuildSimpleCollision = false;
	Params.bFastBuild = true;
	Mesh->BuildFromMeshDescriptions({&Triangle}, Params);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetStaticMesh(Mesh);
	Component->SetupAttachment(Holder->GetRootComponent());
	Component->SetRelativeLocation(FVector(0, (Created % 20) * 10.0 - 100.0, (Created / 20 % 20) * 10.0 - 100.0));
	Component->RegisterComponent();
	LiveComponents.Add(Component);
	Created++;

	while (LiveComponents.Num() > Live)
	{
		LiveComponents[0]->DestroyComponent();
		LiveComponents.RemoveAt(0);
	}
}

void AReproGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double T = FPlatformTime::Seconds() - StartTime;
	while (Created < T * MeshesPerSecond)
	{
		SpawnMesh();
	}
	if (T >= NextReport)
	{
		NextReport += 10.0;
		Report();
	}
}

void AReproGameMode::Report()
{
	const double T = FPlatformTime::Seconds() - StartTime;
	const int32 Names = FName::GetNumAnsiNames() + FName::GetNumWideNames();
	const double NamesMb = FName::GetNameEntryMemorySize() / (1024.0 * 1024.0);
	const double MemMb = FPlatformMemory::GetStats().UsedPhysical / (1024.0 * 1024.0);
	const int32 Objects = GUObjectArray.GetObjectArrayNumMinusAvailable();
	printf("t %4.0f s  meshes created %lld  FNames %d (%.1f MB)  UObjects %d  RSS %.0f MB\n", T, Created, Names, NamesMb,
		Objects, MemMb);

	// FName::DebugDump() lists the entries in the order they were created, so
	// everything after the baseline is new. Group the new names by pattern.
	const TArray<const FNameEntry*> Entries = FName::DebugDump();
	if (BaselineEntries < 0)
	{
		if (T >= 30.0)
		{
			BaselineEntries = Entries.Num();
			BaselineNames = Names;
			CreatedAtBaseline = Created;
			printf("  baseline: %d FNames\n", Names);
		}
		fflush(stdout);
		return;
	}
	int32 LodPath = 0, BufferLabel = 0, Other = 0;
	FString Example[3];
	for (int32 I = BaselineEntries; I < Entries.Num(); ++I)
	{
		const FString N = Entries[I]->GetPlainNameString();
		int32 Kind;
		if (N.Contains(TEXT(" [LOD")))
		{
			Kind = 0;
			LodPath++;
		}
		else if (N.EndsWith(TEXT("_IB")) || N.EndsWith(TEXT("_VB")) || N.EndsWith(TEXT("_TC")) || N.EndsWith(TEXT("_TB"))
			|| N.EndsWith(TEXT("_CB")) || N.EndsWith(TEXT("_IB_DepthOnly")))
		{
			Kind = 1;
			BufferLabel++;
		}
		else
		{
			Kind = 2;
			Other++;
		}
		Example[Kind] = N;
	}
	printf("  new since baseline: %d names for %lld meshes  (\"<mesh path> [LOD<n>]\" %d, mesh buffer labels %d, other %d)\n",
		Names - BaselineNames, Created - CreatedAtBaseline, LodPath, BufferLabel, Other);
	const TCHAR* Labels[3] = {TEXT("LOD path"), TEXT("buffer label"), TEXT("other")};
	for (int32 K = 0; K < 3; ++K)
	{
		if (!Example[K].IsEmpty())
		{
			printf("    e.g. %-12s %s\n", TCHAR_TO_UTF8(Labels[K]), TCHAR_TO_UTF8(*Example[K]));
		}
	}
	fflush(stdout);
}
