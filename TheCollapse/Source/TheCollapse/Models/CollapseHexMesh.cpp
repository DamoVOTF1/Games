#include "Models/CollapseHexMesh.h"

#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

namespace
{
	struct FHexTriangle
	{
		FVector3f Corner[3];
		FVector3f Normal;
	};

	/** Adds a triangle facing Outwards, whichever order its corners come in. */
	void AddTriangle(TArray<FHexTriangle>& Out, const FVector3f& A, const FVector3f& B, const FVector3f& C, const FVector3f& Outwards)
	{
		FHexTriangle Triangle{{A, B, C}, FVector3f::CrossProduct(C - A, B - A).GetSafeNormal()};
		if (FVector3f::DotProduct(Triangle.Normal, Outwards) < 0.f)
		{
			Swap(Triangle.Corner[1], Triangle.Corner[2]);
			Triangle.Normal = -Triangle.Normal;
		}
		if (!Triangle.Normal.IsNearlyZero())
		{
			Out.Add(Triangle);
		}
	}
}

UStaticMesh* CollapseHexMesh::Make(UObject* Owner, int32 Seed, float Bevel, float Chipped)
{
	FRandomStream Random(Seed);
	constexpr int32 Around = 12; // the six corners and the middles of the six sides
	constexpr int32 Rings = 5;
	const float Heights[Rings] = {-50.f, -8.f, 26.f, 50.f, 50.f};
	FVector3f Points[Rings][Around];
	for (int32 Ring = 0; Ring < Rings; ++Ring)
	{
		for (int32 I = 0; I < Around; ++I)
		{
			const float Angle = UE_PI / 6.f * static_cast<float>(I);
			float Out = I % 2 == 0 ? 50.f : 57.735f;
			float Height = Heights[Ring];
			// Only ever cut inwards, so a block never pokes into the next one.
			if (Ring == 1 || Ring == 2)
			{
				Out *= 1.f - Chipped * Random.FRandRange(0.f, 0.07f);
				Height += Chipped * Random.FRandRange(-6.f, 6.f);
			}
			else if (Ring == 3)
			{
				Out *= 1.f - Bevel - Chipped * Random.FRandRange(0.f, 0.09f);
				Height -= Chipped * Random.FRandRange(0.f, 9.f);
			}
			else if (Ring == 4)
			{
				Out *= 0.52f + Chipped * Random.FRandRange(-0.1f, 0.1f);
				Height += Chipped * Random.FRandRange(-5.f, 6.f);
			}
			Points[Ring][I] = FVector3f(FMath::Cos(Angle) * Out, FMath::Sin(Angle) * Out, Height);
		}
	}
	if (Chipped <= 0.f)
	{
		// A plain tile: straight sides, with just the top edge cut back.
		for (int32 I = 0; I < Around; ++I)
		{
			Points[2][I].Z = 50.f - Bevel * 400.f;
		}
	}

	TArray<FHexTriangle> Triangles;
	const FVector3f Top(0.f, 0.f, 50.f + Chipped * Random.FRandRange(-2.f, 7.f));
	const FVector3f Up(0.f, 0.f, 1.f);
	for (int32 I = 0; I < Around; ++I)
	{
		const int32 Next = (I + 1) % Around;
		for (int32 Ring = 0; Ring + 1 < Rings; ++Ring)
		{
			const FVector3f& A = Points[Ring][I];
			const FVector3f& B = Points[Ring][Next];
			const FVector3f& C = Points[Ring + 1][I];
			const FVector3f& D = Points[Ring + 1][Next];
			const FVector3f Outwards = Ring < 3 ? FVector3f(A.X + B.X, A.Y + B.Y, 0.f) : Up;
			AddTriangle(Triangles, A, B, C, Outwards);
			AddTriangle(Triangles, B, D, C, Outwards);
		}
		AddTriangle(Triangles, Points[Rings - 1][I], Points[Rings - 1][Next], Top, Up);
	}

	FMeshDescription Description;
	FStaticMeshAttributes Attributes(Description);
	Attributes.Register();
	const FName Slot(TEXT("Hexagon"));
	const FPolygonGroupID Group = Description.CreatePolygonGroup();
	Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<FVector4f> Colours = Attributes.GetVertexInstanceColors();
	for (const FHexTriangle& Triangle : Triangles)
	{
		FVertexInstanceID Corners[3];
		for (int32 I = 0; I < 3; ++I)
		{
			const FVertexID Vertex = Description.CreateVertex();
			Positions[Vertex] = Triangle.Corner[I];
			// Round off shallow bends, keep sharp ones sharp.
			FVector3f Normal = FVector3f::ZeroVector;
			for (const FHexTriangle& Other : Triangles)
			{
				for (const FVector3f& Corner : Other.Corner)
				{
					if (Corner.Equals(Triangle.Corner[I], 0.01f) && FVector3f::DotProduct(Other.Normal, Triangle.Normal) > 0.8f)
					{
						Normal += Other.Normal;
						break;
					}
				}
			}
			Normal = Normal.GetSafeNormal();
			const FVector3f Side = FMath::Abs(Normal.Z) > 0.9f ? FVector3f(1.f, 0.f, 0.f) : Up;
			const FVertexInstanceID Corner = Description.CreateVertexInstance(Vertex);
			Normals[Corner] = Normal;
			Tangents[Corner] = FVector3f::CrossProduct(Side, Normal).GetSafeNormal();
			Signs[Corner] = 1.f;
			Colours[Corner] = FVector4f(1.f, 1.f, 1.f, 1.f);
			Corners[I] = Corner;
		}
		Description.CreateTriangle(Group, {Corners[0], Corners[1], Corners[2]});
	}

	UStaticMesh* Mesh = NewObject<UStaticMesh>(Owner);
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
