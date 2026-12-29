#include "World/Bridge.h"

#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "StaticMeshAttributes.h"
#include "TextureResource.h"
#include "UObject/Package.h"

DEFINE_LOG_CATEGORY(LogFullCircuit);

namespace
{
	/** One corner as Tools/models/kit.py writes it. */
	struct FSavedCorner
	{
		float Place[3];
		float Normal[3];
		uint8 Paint[4];
		float Shine[2]; // metal, then rough
	};
	static_assert(sizeof(FSavedCorner) == 36, "Must match save() in Tools/models/kit.py");

	struct FCircuitMesh
	{
		TArray<FVector3f> Places; // in Unreal units
		TArray<FVector3f> Normals;
		TArray<FVector4f> Paints;
		TArray<FVector2f> Shines;
		TArray<uint32> Corners;

		uint32 Add(const FVector3f& Place, const FVector3f& Normal, const FVector2f& Shine)
		{
			Places.Add(Place);
			Normals.Add(Normal);
			Paints.Add(FVector4f(1.f, 1.f, 1.f, 1.f));
			Shines.Add(Shine);
			return static_cast<uint32>(Places.Num() - 1);
		}
		void Square(const FVector3f& A, const FVector3f& B, const FVector3f& C, const FVector3f& D, const FVector3f& Normal)
		{
			const uint32 First = Add(A, Normal, FVector2f(0.f, 0.f));
			Add(B, Normal, FVector2f(1.f, 0.f));
			Add(C, Normal, FVector2f(1.f, 1.f));
			Add(D, Normal, FVector2f(0.f, 1.f));
			Corners.Append({First, First + 1, First + 2, First, First + 2, First + 3});
		}
	};

	UStaticMesh* Finish(const FCircuitMesh& Raw)
	{
		const int32 Count = Raw.Places.Num();
		FMeshDescription Description;
		FStaticMeshAttributes Attributes(Description);
		Attributes.Register();
		Description.ReserveNewVertices(Count);
		Description.ReserveNewVertexInstances(Count);
		Description.ReserveNewTriangles(Raw.Corners.Num() / 3);
		const FName Slot(TEXT("Paint"));
		const FPolygonGroupID Group = Description.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
		TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector4f> Colours = Attributes.GetVertexInstanceColors();
		TVertexInstanceAttributesRef<FVector2f> Uvs = Attributes.GetVertexInstanceUVs();
		TArray<FVertexInstanceID> Made;
		Made.Reserve(Count);
		for (int32 I = 0; I < Count; ++I)
		{
			const FVertexID Vertex = Description.CreateVertex();
			Positions[Vertex] = Raw.Places[I];
			const FVertexInstanceID Corner = Description.CreateVertexInstance(Vertex);
			const FVector3f Normal = Raw.Normals[I].GetSafeNormal();
			const FVector3f Other = FMath::Abs(Normal.Y) > 0.9f ? FVector3f(1.f, 0.f, 0.f) : FVector3f(0.f, 1.f, 0.f);
			Normals[Corner] = Normal;
			Tangents[Corner] = FVector3f::CrossProduct(Other, Normal).GetSafeNormal();
			Signs[Corner] = 1.f;
			Colours[Corner] = Raw.Paints[I];
			Uvs.Set(Corner, 0, Raw.Shines[I]);
			Made.Add(Corner);
		}
		for (int32 I = 0; I + 2 < Raw.Corners.Num(); I += 3)
		{
			const uint32 A = Raw.Corners[I];
			uint32 B = Raw.Corners[I + 1];
			uint32 C = Raw.Corners[I + 2];
			const uint32 Limit = static_cast<uint32>(Count);
			if (A >= Limit || B >= Limit || C >= Limit || A == B || B == C || A == C)
			{
				continue;
			}
			// Goes round whichever way puts the outside where the normals point.
			const FVector3f Way = FVector3f::CrossProduct(Raw.Places[C] - Raw.Places[A], Raw.Places[B] - Raw.Places[A]);
			if (FVector3f::DotProduct(Way, Raw.Normals[A] + Raw.Normals[B] + Raw.Normals[C]) < 0.f)
			{
				Swap(B, C);
			}
			Description.CreateTriangle(Group, {Made[A], Made[B], Made[C]});
		}
		UStaticMesh* Mesh = NewObject<UStaticMesh>(GetTransientPackage());
		Mesh->bSupportRayTracing = false;
		FStaticMaterial Material;
		Material.MaterialSlotName = Slot;
		Mesh->GetStaticMaterials().Add(Material);
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bMarkPackageDirty = false;
		Params.bCommitMeshDescription = false;
		Params.bFastBuild = true; // the only kind a packaged game can do
		Mesh->BuildFromMeshDescriptions({&Description}, Params);
		// Kept until the game closes.
		Mesh->AddToRoot();
		return Mesh;
	}

	UStaticMesh* ReadModel(const FString& Name)
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Models") / Name + TEXT(".mesh");
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
		{
			UE_LOG(LogFullCircuit, Error, TEXT("There is no model called %s"), *Name);
			return nullptr;
		}
		constexpr int64 Header = 12;
		uint32 Counts[2] = {0, 0};
		if (Bytes.Num() >= Header)
		{
			FMemory::Memcpy(Counts, Bytes.GetData() + 4, sizeof(Counts));
		}
		const int64 CornerBytes = static_cast<int64>(Counts[0]) * static_cast<int64>(sizeof(FSavedCorner));
		const int64 IndexBytes = static_cast<int64>(Counts[1]) * 3 * static_cast<int64>(sizeof(uint32));
		if (Counts[0] == 0 || Bytes.Num() != Header + CornerBytes + IndexBytes || FMemory::Memcmp(Bytes.GetData(), "FCM1", 4) != 0)
		{
			UE_LOG(LogFullCircuit, Error, TEXT("The model %s is damaged"), *Name);
			return nullptr;
		}
		TArray<FSavedCorner> Saved;
		Saved.SetNumUninitialized(static_cast<int32>(Counts[0]));
		FMemory::Memcpy(Saved.GetData(), Bytes.GetData() + Header, static_cast<SIZE_T>(CornerBytes));
		FCircuitMesh Raw;
		Raw.Corners.SetNumUninitialized(static_cast<int32>(Counts[1] * 3));
		FMemory::Memcpy(Raw.Corners.GetData(), Bytes.GetData() + Header + CornerBytes, static_cast<SIZE_T>(IndexBytes));
		for (const FSavedCorner& One : Saved)
		{
			Raw.Places.Add(FVector3f(One.Place[0], One.Place[1], One.Place[2]) * static_cast<float>(Bridge::Metre));
			Raw.Normals.Add(FVector3f(One.Normal[0], One.Normal[1], One.Normal[2]));
			// Unreal keeps these as bytes with the screen's curve on, and hands the material those same bytes.
			Raw.Paints.Add(FVector4f(FLinearColor(FColor(One.Paint[0], One.Paint[1], One.Paint[2], One.Paint[3]))));
			Raw.Shines.Add(FVector2f(One.Shine[0], One.Shine[1]));
		}
		return Finish(Raw);
	}

	UTexture2D* ReadPicture(const FString& Name)
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Textures") / Name + TEXT(".png");
		FImage Image;
		if (!FImageUtils::LoadImage(*Path, Image))
		{
			UE_LOG(LogFullCircuit, Error, TEXT("Could not read the picture %s"), *Path);
			return nullptr;
		}
		Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		int32 Wide = Image.SizeX;
		int32 High = Image.SizeY;
		TArray<FColor> Pixels(Image.AsBGRA8());
		UTexture2D* Picture = UTexture2D::CreateTransient(Wide, High, PF_B8G8R8A8);
		if (!Picture)
		{
			return nullptr;
		}
		Picture->SRGB = !Name.EndsWith(TEXT("_N"));
		Picture->NeverStream = true;
		FTexturePlatformData* Data = Picture->GetPlatformData();
		// The full size, then half that, and half that again, so that it does not shimmer from far away.
		for (int32 Level = 0;; ++Level)
		{
			if (Level > 0)
			{
				Data->Mips.Add(new FTexture2DMipMap(Wide, High, 1));
			}
			FByteBulkData& Bulk = Data->Mips[Level].BulkData;
			Bulk.Lock(LOCK_READ_WRITE);
			void* To = Bulk.Realloc(static_cast<int64>(Wide) * High * static_cast<int64>(sizeof(FColor)));
			FMemory::Memcpy(To, Pixels.GetData(), static_cast<SIZE_T>(Wide) * static_cast<SIZE_T>(High) * sizeof(FColor));
			Bulk.Unlock();
			if (Wide % 2 != 0 || High % 2 != 0)
			{
				break;
			}
			const int32 HalfWide = Wide / 2;
			const int32 HalfHigh = High / 2;
			TArray<FColor> Half;
			Half.SetNumUninitialized(HalfWide * HalfHigh);
			for (int32 Y = 0; Y < HalfHigh; ++Y)
			{
				for (int32 X = 0; X < HalfWide; ++X)
				{
					const FColor* Top = &Pixels[2 * Y * Wide + 2 * X];
					const FColor* Bottom = Top + Wide;
					Half[Y * HalfWide + X] = FColor(static_cast<uint8>((Top[0].R + Top[1].R + Bottom[0].R + Bottom[1].R) / 4), static_cast<uint8>((Top[0].G + Top[1].G + Bottom[0].G + Bottom[1].G) / 4),
						static_cast<uint8>((Top[0].B + Top[1].B + Bottom[0].B + Bottom[1].B) / 4), static_cast<uint8>((Top[0].A + Top[1].A + Bottom[0].A + Bottom[1].A) / 4));
				}
			}
			Pixels = MoveTemp(Half);
			Wide = HalfWide;
			High = HalfHigh;
		}
		Picture->UpdateResource();
		Picture->AddToRoot();
		return Picture;
	}

	UMaterialInterface* FindMaterial(const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/M_%s.M_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** Where to cut the ground one way: at the edges of the holes, and every metre and a half as far out as Fine. */
	TArray<double> Cuts(const TArray<FVector4>& Holes, bool bAcross, double Fine)
	{
		constexpr double Far = 400.0;
		TArray<double> Edges = {-Far, Far};
		if (Fine > 0.0)
		{
			Edges.Add(-Fine);
			Edges.Add(Fine);
		}
		for (const FVector4& Hole : Holes)
		{
			Edges.AddUnique(FMath::Clamp(bAcross ? Hole.X : Hole.Y, -Far, Far));
			Edges.AddUnique(FMath::Clamp(bAcross ? Hole.Z : Hole.W, -Far, Far));
		}
		Edges.Sort();
		if (Fine <= 0.0)
		{
			return Edges;
		}
		TArray<double> All;
		for (int32 I = 0; I + 1 < Edges.Num(); ++I)
		{
			const double Middle = FMath::Abs(Edges[I] + Edges[I + 1]) * 0.5;
			const int32 Many = FMath::Max(1, FMath::CeilToInt32((Edges[I + 1] - Edges[I]) / (Middle < Fine ? 1.5 : 12.0)));
			for (int32 K = 0; K < Many; ++K)
			{
				All.Add(FMath::Lerp(Edges[I], Edges[I + 1], static_cast<double>(K) / static_cast<double>(Many)));
			}
		}
		All.Add(Far);
		return All;
	}

	bool IsHole(const TArray<FVector4>& Holes, double X, double Y)
	{
		return Holes.ContainsByPredicate([X, Y](const FVector4& Hole) { return X > Hole.X && X < Hole.Z && Y > Hole.Y && Y < Hole.W; });
	}
}

namespace Bridge
{
	FLinearColor ToColour(const circuit::V3& C)
	{
		return FLinearColor(FColor(static_cast<uint8>(FMath::Clamp(C.X, 0.f, 1.f) * 255.f), static_cast<uint8>(FMath::Clamp(C.Y, 0.f, 1.f) * 255.f), static_cast<uint8>(FMath::Clamp(C.Z, 0.f, 1.f) * 255.f)));
	}

	FString ToFString(const std::string& In)
	{
		return FString(UTF8_TO_TCHAR(In.c_str()));
	}

	double Degrees(float Radians)
	{
		return static_cast<double>(Radians) * 180.0 / UE_DOUBLE_PI;
	}

	UStaticMesh* Model(const FString& Name)
	{
		static TMap<FString, TWeakObjectPtr<UStaticMesh>> Loaded;
		if (const TWeakObjectPtr<UStaticMesh>* Known = Loaded.Find(Name); Known && Known->IsValid())
		{
			return Known->Get();
		}
		UStaticMesh* Mesh = ReadModel(Name);
		if (Mesh)
		{
			Loaded.Add(Name, Mesh);
		}
		return Mesh;
	}

	UStaticMesh* Sheet()
	{
		static TWeakObjectPtr<UStaticMesh> Known;
		if (!Known.IsValid())
		{
			FCircuitMesh Raw;
			Raw.Square(FVector3f(-50.f, -50.f, 0.f), FVector3f(50.f, -50.f, 0.f), FVector3f(50.f, 50.f, 0.f), FVector3f(-50.f, 50.f, 0.f), FVector3f(0.f, 0.f, 1.f));
			Known = Finish(Raw);
		}
		return Known.Get();
	}

	FQuat Upright(const circuit::V2& Slope)
	{
		return FQuat::FindBetweenNormals(FVector::UpVector, FVector(-Slope.X, -Slope.Y, 1.0).GetSafeNormal());
	}

	UStaticMesh* Ground(const TArray<FVector4>& Holes, const circuit::Land& Hills)
	{
		// Cut along the edges of every hole, so that each piece is either all land or all water, and then finely enough for the hills to be
		// smooth where the circuit is. It goes on past what a screen can see.
		const TArray<double> Xs = Cuts(Holes, true, 140.0);
		const TArray<double> Ys = Cuts(Holes, false, 80.0);
		FCircuitMesh Raw;
		for (const double Y : Ys)
		{
			for (const double X : Xs)
			{
				const circuit::V2 P{static_cast<float>(X), static_cast<float>(Y)};
				const circuit::V2 Slope = Hills.Slope(P);
				Raw.Add(FVector3f(ToWorld(P, Hills.Height(P))), FVector3f(FVector(-Slope.X, -Slope.Y, 1.0).GetSafeNormal()), FVector2f(0.f, 0.f));
			}
		}
		const uint32 Row = static_cast<uint32>(Xs.Num());
		for (int32 J = 0; J + 1 < Ys.Num(); ++J)
		{
			for (int32 I = 0; I + 1 < Xs.Num(); ++I)
			{
				if (!IsHole(Holes, (Xs[I] + Xs[I + 1]) * 0.5, (Ys[J] + Ys[J + 1]) * 0.5))
				{
					const uint32 A = static_cast<uint32>(J) * Row + static_cast<uint32>(I);
					Raw.Corners.Append({A, A + 1, A + 1 + Row, A, A + 1 + Row, A + Row});
				}
			}
		}
		return Finish(Raw);
	}

	UStaticMesh* Slabs(const std::vector<circuit::Slab>& From)
	{
		FCircuitMesh Raw;
		for (const circuit::Slab& One : From)
		{
			FVector At[4];
			for (int32 I = 0; I < 4; ++I)
			{
				At[I] = ToWorld(One.At[I]);
			}
			const FVector Out = FVector::CrossProduct(At[1] - At[0], At[3] - At[0]).GetSafeNormal();
			const uint32 First = static_cast<uint32>(Raw.Places.Num());
			const FLinearColor Paint = ToColour(One.Colour);
			for (int32 I = 0; I < 4; ++I)
			{
				Raw.Places.Add(FVector3f(At[I]));
				Raw.Normals.Add(FVector3f(Out));
				Raw.Paints.Add(FVector4f(Paint.R, Paint.G, Paint.B, 0.f));
				Raw.Shines.Add(FVector2f(0.f, One.Rough));
			}
			Raw.Corners.Append({First, First + 1, First + 2, First, First + 2, First + 3});
		}
		return Finish(Raw);
	}

	UStaticMesh* Quay(const TArray<FVector4>& Holes)
	{
		constexpr double Down = -400.0;
		const TArray<double> Xs = Cuts(Holes, true, 0.0);
		const TArray<double> Ys = Cuts(Holes, false, 0.0);
		const auto At = [](double X, double Y, double Z) { return FVector3f(FVector(X * Metre, Y * Metre, Z)); };
		FCircuitMesh Raw;
		for (int32 I = 0; I + 1 < Xs.Num(); ++I)
		{
			for (int32 J = 0; J + 1 < Ys.Num(); ++J)
			{
				const double X0 = Xs[I];
				const double X1 = Xs[I + 1];
				const double Y0 = Ys[J];
				const double Y1 = Ys[J + 1];
				const double X = (X0 + X1) * 0.5;
				const double Y = (Y0 + Y1) * 0.5;
				if (!IsHole(Holes, X, Y))
				{
					continue;
				}
				// A side with land next to it needs a wall, facing the water.
				if (I > 0 && !IsHole(Holes, (Xs[I - 1] + X0) * 0.5, Y))
				{
					Raw.Square(At(X0, Y0, 0.0), At(X0, Y1, 0.0), At(X0, Y1, Down), At(X0, Y0, Down), FVector3f(1.f, 0.f, 0.f));
				}
				if (I + 2 < Xs.Num() && !IsHole(Holes, (X1 + Xs[I + 2]) * 0.5, Y))
				{
					Raw.Square(At(X1, Y0, 0.0), At(X1, Y1, 0.0), At(X1, Y1, Down), At(X1, Y0, Down), FVector3f(-1.f, 0.f, 0.f));
				}
				if (J > 0 && !IsHole(Holes, X, (Ys[J - 1] + Y0) * 0.5))
				{
					Raw.Square(At(X0, Y0, 0.0), At(X1, Y0, 0.0), At(X1, Y0, Down), At(X0, Y0, Down), FVector3f(0.f, 1.f, 0.f));
				}
				if (J + 2 < Ys.Num() && !IsHole(Holes, X, (Y1 + Ys[J + 2]) * 0.5))
				{
					Raw.Square(At(X0, Y1, 0.0), At(X1, Y1, 0.0), At(X1, Y1, Down), At(X0, Y1, Down), FVector3f(0.f, -1.f, 0.f));
				}
			}
		}
		return Raw.Corners.IsEmpty() ? nullptr : Finish(Raw);
	}

	UTexture2D* Picture(const FString& Name)
	{
		static TMap<FString, TWeakObjectPtr<UTexture2D>> Loaded;
		if (const TWeakObjectPtr<UTexture2D>* Known = Loaded.Find(Name); Known && Known->IsValid())
		{
			return Known->Get();
		}
		UTexture2D* Made = ReadPicture(Name);
		if (Made)
		{
			Loaded.Add(Name, Made);
		}
		return Made;
	}

	bool HasMaterial(const TCHAR* Name)
	{
		return FindMaterial(Name) != nullptr;
	}

	UMaterialInstanceDynamic* Material(UObject* Owner, const TCHAR* Name)
	{
		UMaterialInterface* Base = FindMaterial(Name);
		if (!Base)
		{
			UE_LOG(LogFullCircuit, Warning, TEXT("There is no material called M_%s. Run Tools/PackageWindows.bat to make them."), Name);
			Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
		return Base ? UMaterialInstanceDynamic::Create(Base, Owner) : nullptr;
	}
}
