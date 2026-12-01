# UE mesh FName repro

A minimal Unreal Engine 5.8 project (no plugins, no content) showing that
every static mesh created at runtime adds FName strings that are never freed.
In non-Shipping builds, an app that keeps creating and destroying meshes
(streamed map tiles, procedural content) eventually fails with:

```
Assertion failed: CurrentBlock < FNameMaxBlocks [File:./Runtime/Core/Private/UObject/UnrealNames.cpp] [Line: 870]
FName overflow, allocated 1024MB of string data. FName strings are never freed and should be created sparingly.
```

`AReproGameMode` (all of the code, `Source/MeshFNameRepro/`) creates a
one-triangle `UStaticMesh` 10 times a second with `BuildFromMeshDescriptions`,
each on its own `UStaticMeshComponent`, and destroys the oldest once 50 are
alive. Every 10 s it prints the FName count and, from 30 s on, groups the
names added since then by pattern (`FName::DebugDump()`).

## Run

```bash
Build.sh MeshFNameReproEditor Linux Development -Project=$PWD/MeshFNameRepro.uproject
UnrealEditor $PWD/MeshFNameRepro.uproject -game -ExitAfter=600
```

or package it as Development and run the game. Options: `-MeshesPerSecond=10
-Live=50 -ExitAfter=600`.

## Results

UE 5.8.4, Linux, Vulkan, 600 s, 5,700 meshes after the 30 s baseline:

| Build | New FNames | per mesh | `<mesh path> [LOD0]` | buffer labels |
|---|---|---|---|---|
| editor `-game` | 5,700 | 1 | 5,700 | 0 |
| packaged Development | 34,204 | 6 | 5,700 | 28,500 |
| editor `-game`, engine with the fix below | 0 | 0 | 0 | 0 |

The live UObject count stays flat. Example names from the packaged game:

```
/Engine/Maps/Entry.Entry:PersistentLevel.Actor_2147482393.StaticMeshComponent_2147464392.StaticMesh_2147464391 [LOD0]
StaticMesh_2147464394_CB
```

## Cause

Both come from `FStaticMeshLODResources::InitResources` (`StaticMesh.cpp`):

- `UStaticMesh::GetLODPathName()` interns `"<mesh path> [LOD<n>]"` when
  `RHI_ENABLE_RESOURCE_INFO` is on. A runtime mesh has a unique path, so
  every mesh adds a name.
- `NameRHIResources` (non-Shipping/Test) labels the GPU buffers
  `<mesh name>_IB/_VB/_TC/_TB/_CB`, and each label becomes an FName. A
  packaged game numbers runtime objects from one global counter, so every
  mesh name, and every label, is new. (In the editor, meshes owned by
  different components are all named `StaticMesh_0`, so the labels repeat.)

## Fix tested

With UE 5.8.4 built from source (tag `5.8.4-release`), this removed the
`[LOD0]` names (last row above):

```cpp
FName UStaticMesh::GetLODPathName(const UStaticMesh* Mesh, int32 LODIndex)
{
#if RHI_ENABLE_RESOURCE_INFO
	if (Mesh && !Mesh->IsAsset())
	{
		return NAME_None; // runtime meshes: unique paths would fill the FName table
	}
	return FName(FString::Printf(TEXT("%s [LOD%d]"), Mesh ? *Mesh->GetPathName() : TEXT("UnknownStaticMesh"), LODIndex));
#else
	return NAME_None;
#endif
}
```

The buffer labels could be skipped the same way for non-asset meshes, or kept
as plain strings by the RHI.
