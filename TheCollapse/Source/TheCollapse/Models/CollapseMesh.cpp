#include "Models/CollapseMesh.h"

#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Models/CollapseStyle.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"

namespace
{
	/** One vertex as Tools/models/kit.py writes it. */
	struct FStoredVertex
	{
		float Position[3];
		int8 Normal[4];
		uint8 Colour[4];
		uint8 Surface[4];
	};
	static_assert(sizeof(FStoredVertex) == 24, "Must match Mesh.save in Tools/models/kit.py");

	FString MeshPath(const FString& Name)
	{
		return FPaths::ProjectContentDir() / TEXT("Models") / Name + TEXT(".mesh");
	}

	UStaticMesh* ReadMesh(const FString& Name)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *MeshPath(Name), FILEREAD_Silent))
		{
			UE_LOG(LogCollapse, Error, TEXT("There is no model called %s"), *Name);
			return nullptr;
		}
		constexpr int64 HeaderSize = 12;
		uint32 Counts[2] = {0, 0};
		if (Bytes.Num() >= HeaderSize)
		{
			FMemory::Memcpy(Counts, Bytes.GetData() + 4, sizeof(Counts));
		}
		const int64 VertexBytes = static_cast<int64>(Counts[0]) * static_cast<int64>(sizeof(FStoredVertex));
		const int64 IndexBytes = static_cast<int64>(Counts[1]) * 3 * static_cast<int64>(sizeof(uint16));
		if (Counts[0] == 0 || Counts[1] == 0 || Bytes.Num() != HeaderSize + VertexBytes + IndexBytes || FMemory::Memcmp(Bytes.GetData(), "CMSH", 4) != 0)
		{
			UE_LOG(LogCollapse, Error, TEXT("The model %s is damaged"), *Name);
			return nullptr;
		}
		TArray<FStoredVertex> Vertices;
		Vertices.SetNumUninitialized(static_cast<int32>(Counts[0]));
		FMemory::Memcpy(Vertices.GetData(), Bytes.GetData() + HeaderSize, static_cast<SIZE_T>(VertexBytes));
		TArray<uint16> Indexes;
		Indexes.SetNumUninitialized(static_cast<int32>(Counts[1] * 3));
		FMemory::Memcpy(Indexes.GetData(), Bytes.GetData() + HeaderSize + VertexBytes, static_cast<SIZE_T>(IndexBytes));

		FMeshDescription Description;
		FStaticMeshAttributes Attributes(Description);
		Attributes.Register();
		Description.ReserveNewVertices(Vertices.Num());
		Description.ReserveNewVertexInstances(Vertices.Num());
		Description.ReserveNewTriangles(static_cast<int32>(Counts[1]));
		const FName Slot(TEXT("Model"));
		const FPolygonGroupID Group = Description.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
		TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector4f> Colours = Attributes.GetVertexInstanceColors();
		TVertexInstanceAttributesRef<FVector2f> Surfaces = Attributes.GetVertexInstanceUVs();
		TArray<FVertexInstanceID> Corners;
		Corners.Reserve(Vertices.Num());
		for (const FStoredVertex& From : Vertices)
		{
			const FVertexID Vertex = Description.CreateVertex();
			Positions[Vertex] = FVector3f(From.Position[0], From.Position[1], From.Position[2]);
			const FVertexInstanceID Corner = Description.CreateVertexInstance(Vertex);
			const FVector3f Normal = FVector3f(From.Normal[0], From.Normal[1], From.Normal[2]).GetSafeNormal();
			const FVector3f Side = FMath::Abs(Normal.Z) > 0.9f ? FVector3f(1.f, 0.f, 0.f) : FVector3f(0.f, 0.f, 1.f);
			Normals[Corner] = Normal;
			Tangents[Corner] = FVector3f::CrossProduct(Side, Normal).GetSafeNormal();
			Signs[Corner] = 1.f;
			// Unreal turns this back into the same bytes, so the material has to undo the sRGB curve.
			Colours[Corner] = FVector4f(FLinearColor(FColor(From.Colour[0], From.Colour[1], From.Colour[2], From.Colour[3])));
			Surfaces.Set(Corner, 0, FVector2f(From.Surface[0] / 255.f, From.Surface[1] / 255.f));
			Corners.Add(Corner);
		}
		const auto At = [&Vertices](int32 I) { return FVector3f(Vertices[I].Position[0], Vertices[I].Position[1], Vertices[I].Position[2]); };
		for (int32 I = 0; I + 2 < Indexes.Num(); I += 3)
		{
			const int32 A = Indexes[I];
			int32 B = Indexes[I + 1];
			int32 C = Indexes[I + 2];
			if (A >= Corners.Num() || B >= Corners.Num() || C >= Corners.Num() || A == B || B == C || A == C)
			{
				continue;
			}
			// Unreal wants the corners the other way round from the sculpting kit, seen from outside.
			const FVector3f Facing = FVector3f::CrossProduct(At(C) - At(A), At(B) - At(A));
			if (FVector3f::DotProduct(Facing, Normals[Corners[A]] + Normals[Corners[B]] + Normals[Corners[C]]) < 0.f)
			{
				Swap(B, C);
			}
			Description.CreateTriangle(Group, {Corners[A], Corners[B], Corners[C]});
		}

		UStaticMesh* Mesh = NewObject<UStaticMesh>(GetTransientPackage());
		Mesh->bSupportRayTracing = false;
		FStaticMaterial Material;
		Material.MaterialSlotName = Slot;
		Mesh->GetStaticMaterials().Add(Material);
		UStaticMesh::FBuildMeshDescriptionsParams Build;
		Build.bMarkPackageDirty = false;
		Build.bCommitMeshDescription = false;
		Build.bFastBuild = true; // the only kind a packaged game can do
		Mesh->BuildFromMeshDescriptions({&Description}, Build);
		return Mesh;
	}
}

bool CollapseMesh::Exists(const FString& Name)
{
	return FPaths::FileExists(MeshPath(Name));
}

UStaticMesh* CollapseMesh::Load(const FString& Name)
{
	static TMap<FString, TWeakObjectPtr<UStaticMesh>> Loaded;
	if (const TWeakObjectPtr<UStaticMesh>* Known = Loaded.Find(Name); Known && Known->IsValid())
	{
		return Known->Get();
	}
	UStaticMesh* Mesh = ReadMesh(Name);
	if (Mesh)
	{
		// Kept until the game closes, so the next floor does not have to load it again.
		Mesh->AddToRoot();
		Loaded.Add(Name, Mesh);
	}
	return Mesh;
}
