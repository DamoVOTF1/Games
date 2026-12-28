#include "World/MotoStyle.h"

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

DEFINE_LOG_CATEGORY(LogGateDrop);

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

	/** What a mesh is made of, whichever way it came. */
	struct FMotoShape
	{
		TArray<FVector3f> Points;
		TArray<FVector3f> Normals;
		TArray<FVector3f> Tangents;
		TArray<FVector4f> Colours;
		TArray<FVector2f> Places;
		TArray<int32> Corners;
	};

	UStaticMesh* Assemble(const FMotoShape& From)
	{
		const int32 Count = From.Points.Num();
		FMeshDescription Description;
		FStaticMeshAttributes Attributes(Description);
		Attributes.Register();
		Description.ReserveNewVertices(Count);
		Description.ReserveNewVertexInstances(Count);
		Description.ReserveNewTriangles(From.Corners.Num() / 3);
		const FName Slot(TEXT("Model"));
		const FPolygonGroupID Group = Description.CreatePolygonGroup();
		Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
		TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
		TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
		TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
		TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
		TVertexInstanceAttributesRef<FVector4f> Colours = Attributes.GetVertexInstanceColors();
		TVertexInstanceAttributesRef<FVector2f> Places = Attributes.GetVertexInstanceUVs();
		TArray<FVertexInstanceID> Corners;
		Corners.Reserve(Count);
		for (int32 I = 0; I < Count; ++I)
		{
			const FVertexID Vertex = Description.CreateVertex();
			Positions[Vertex] = From.Points[I];
			const FVertexInstanceID Corner = Description.CreateVertexInstance(Vertex);
			Normals[Corner] = From.Normals[I];
			Tangents[Corner] = From.Tangents[I];
			Signs[Corner] = 1.f;
			Colours[Corner] = From.Colours[I];
			Places.Set(Corner, 0, From.Places[I]);
			Corners.Add(Corner);
		}
		for (int32 I = 0; I + 2 < From.Corners.Num(); I += 3)
		{
			const int32 A = From.Corners[I];
			int32 B = From.Corners[I + 1];
			int32 C = From.Corners[I + 2];
			if (A >= Count || B >= Count || C >= Count || A == B || B == C || A == C)
			{
				continue;
			}
			// Goes round whichever way Unreal needs it to, so that the outside is where the normals point.
			const FVector3f Way = FVector3f::CrossProduct(From.Points[C] - From.Points[A], From.Points[B] - From.Points[A]);
			if (FVector3f::DotProduct(Way, From.Normals[A] + From.Normals[B] + From.Normals[C]) < 0.f)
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
		UStaticMesh::FBuildMeshDescriptionsParams Params;
		Params.bMarkPackageDirty = false;
		Params.bCommitMeshDescription = false;
		Params.bFastBuild = true; // the only kind a packaged game can do
		Mesh->BuildFromMeshDescriptions({&Description}, Params);
		return Mesh;
	}

	/** Unreal keeps colours as bytes with the sRGB curve on, and turns them back into those same bytes for the material. */
	FVector4f Stored(const FColor& Bytes)
	{
		return FVector4f(FLinearColor(Bytes));
	}

	UStaticMesh* ReadModel(const FString& Name)
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Models") / Name + TEXT(".mesh");
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
		{
			UE_LOG(LogGateDrop, Error, TEXT("There is no model called %s"), *Name);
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
			UE_LOG(LogGateDrop, Error, TEXT("The model %s is damaged"), *Name);
			return nullptr;
		}
		TArray<FStoredVertex> Vertices;
		Vertices.SetNumUninitialized(static_cast<int32>(Counts[0]));
		FMemory::Memcpy(Vertices.GetData(), Bytes.GetData() + HeaderSize, static_cast<SIZE_T>(VertexBytes));
		TArray<uint16> Indexes;
		Indexes.SetNumUninitialized(static_cast<int32>(Counts[1] * 3));
		FMemory::Memcpy(Indexes.GetData(), Bytes.GetData() + HeaderSize + VertexBytes, static_cast<SIZE_T>(IndexBytes));

		FMotoShape Raw;
		for (const FStoredVertex& V : Vertices)
		{
			const FVector3f Normal = FVector3f(V.Normal[0], V.Normal[1], V.Normal[2]).GetSafeNormal();
			const FVector3f Side = FMath::Abs(Normal.Z) > 0.9f ? FVector3f(1.f, 0.f, 0.f) : FVector3f(0.f, 0.f, 1.f);
			Raw.Points.Add(FVector3f(V.Position[0], V.Position[1], V.Position[2]));
			Raw.Normals.Add(Normal);
			Raw.Tangents.Add(FVector3f::CrossProduct(Side, Normal).GetSafeNormal());
			Raw.Colours.Add(Stored(FColor(V.Colour[0], V.Colour[1], V.Colour[2], V.Colour[3])));
			Raw.Places.Add(FVector2f(V.Surface[0] / 255.f, V.Surface[1] / 255.f));
		}
		for (const uint16 Index : Indexes)
		{
			Raw.Corners.Add(Index);
		}
		return Assemble(Raw);
	}

	bool ReadPixels(const FString& Name, TArray<FColor>& Pixels, int32& Wide, int32& High)
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Textures") / Name + TEXT(".png");
		FImage Image;
		if (!FImageUtils::LoadImage(*Path, Image))
		{
			UE_LOG(LogGateDrop, Error, TEXT("Could not read the picture %s"), *Path);
			return false;
		}
		Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		Wide = Image.SizeX;
		High = Image.SizeY;
		Pixels = TArray<FColor>(Image.AsBGRA8());
		return true;
	}

	UTexture2D* MakePicture(TArray<FColor> Pixels, int32 Wide, int32 High, bool bColour)
	{
		UTexture2D* Picture = UTexture2D::CreateTransient(Wide, High, PF_B8G8R8A8);
		if (!Picture)
		{
			return nullptr;
		}
		Picture->SRGB = bColour;
		Picture->NeverStream = true;
		FTexturePlatformData* Data = Picture->GetPlatformData();
		// The full-size picture, then smaller and smaller copies, so it does not shimmer from far away.
		for (int32 Level = 0;; ++Level)
		{
			if (Level > 0)
			{
				Data->Mips.Add(new FTexture2DMipMap(Wide, High, 1));
			}
			FByteBulkData& Bulk = Data->Mips[Level].BulkData;
			Bulk.Lock(LOCK_READ_WRITE);
			void* Bytes = Bulk.Realloc(static_cast<int64>(Wide) * High * sizeof(FColor));
			FMemory::Memcpy(Bytes, Pixels.GetData(), static_cast<SIZE_T>(Wide) * High * sizeof(FColor));
			Bulk.Unlock();
			if (Wide % 2 != 0 || High % 2 != 0)
			{
				break;
			}
			TArray<FColor> Smaller;
			Smaller.SetNumUninitialized(Wide / 2 * (High / 2));
			for (int32 Y = 0; Y < High / 2; ++Y)
			{
				for (int32 X = 0; X < Wide / 2; ++X)
				{
					const FColor& A = Pixels[2 * Y * Wide + 2 * X];
					const FColor& B = Pixels[2 * Y * Wide + 2 * X + 1];
					const FColor& C = Pixels[(2 * Y + 1) * Wide + 2 * X];
					const FColor& D = Pixels[(2 * Y + 1) * Wide + 2 * X + 1];
					Smaller[Y * (Wide / 2) + X] = FColor(static_cast<uint8>((A.R + B.R + C.R + D.R) / 4),
						static_cast<uint8>((A.G + B.G + C.G + D.G) / 4), static_cast<uint8>((A.B + B.B + C.B + D.B) / 4),
						static_cast<uint8>((A.A + B.A + C.A + D.A) / 4));
				}
			}
			Pixels = MoveTemp(Smaller);
			Wide /= 2;
			High /= 2;
		}
		Picture->UpdateResource();
		return Picture;
	}
}

namespace MotoStyle
{
	FTransform ToTransform(const moto::Place& P, float Size)
	{
		const FMatrix Turn(ToWay(P.X), ToWay(P.Y), ToWay(P.Z), FVector::ZeroVector);
		return FTransform(FQuat(Turn), ToWorld(P.At), FVector(Size));
	}

	FString ToFString(const std::string& In)
	{
		return FString(UTF8_TO_TCHAR(In.c_str()));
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
			// Kept until the game closes.
			Mesh->AddToRoot();
			Loaded.Add(Name, Mesh);
		}
		return Mesh;
	}

	UStaticMesh* Build(const moto::Mesh& From)
	{
		FMotoShape Raw;
		const int32 Count = static_cast<int32>(From.Points.size());
		for (int32 I = 0; I < Count; ++I)
		{
			Raw.Points.Add(FVector3f(ToWorld(From.Points[I])));
			Raw.Normals.Add(FVector3f(ToWay(From.Normals[I])));
			Raw.Tangents.Add(FVector3f(ToWay(From.Tangents[I])));
			const moto::V3& C = From.Colours[I];
			Raw.Colours.Add(Stored(FLinearColor(C.X, C.Y, C.Z, From.Worn[I]).GetClamped().ToFColor(true)));
			Raw.Places.Add(FVector2f(From.U[I], From.V[I]));
		}
		for (const int Corner : From.Corners)
		{
			Raw.Corners.Add(Corner);
		}
		return Assemble(Raw);
	}

	UTexture2D* Picture(const FString& Name)
	{
		static TMap<FString, TWeakObjectPtr<UTexture2D>> Loaded;
		if (const TWeakObjectPtr<UTexture2D>* Known = Loaded.Find(Name); Known && Known->IsValid())
		{
			return Known->Get();
		}
		TArray<FColor> Pixels;
		int32 Wide = 0;
		int32 High = 0;
		if (!ReadPixels(Name, Pixels, Wide, High))
		{
			return nullptr;
		}
		UTexture2D* Made = MakePicture(MoveTemp(Pixels), Wide, High, !Name.EndsWith(TEXT("_N")));
		if (Made)
		{
			Made->AddToRoot();
			Loaded.Add(Name, Made);
		}
		return Made;
	}

	UTexture2D* Number(int32 Digits)
	{
		static TMap<int32, TWeakObjectPtr<UTexture2D>> Loaded;
		if (const TWeakObjectPtr<UTexture2D>* Known = Loaded.Find(Digits); Known && Known->IsValid())
		{
			return Known->Get();
		}
		static TArray<FColor> Sheet;
		static int32 SheetWide = 0;
		static int32 SheetHigh = 0;
		if (Sheet.IsEmpty() && !ReadPixels(TEXT("Digits"), Sheet, SheetWide, SheetHigh))
		{
			return nullptr;
		}
		// Ten digits across, in two rows.
		const int32 CellWide = SheetWide / 10;
		const int32 CellHigh = SheetHigh / 2;
		constexpr int32 Size = 128;
		const FString Text = FString::FromInt(Digits);
		const float Step = CellWide * 0.78f; // they lean, so they can stand closer than their squares
		const float Long = Step * (Text.Len() - 1) + CellWide;
		const float Scale = FMath::Min((Size - 6.f) / Long, (Size - 10.f) / CellHigh);
		TArray<FColor> Pixels;
		Pixels.Init(FColor(20, 24, 28, 0), Size * 2 * Size);
		for (int32 Row = 0; Row < 2; ++Row)
		{
			for (int32 Y = 0; Y < Size; ++Y)
			{
				for (int32 X = 0; X < Size; ++X)
				{
					const float Down = (Y - Size * 0.5f) / Scale + CellHigh * 0.5f;
					const float Along = (X - Size * 0.5f) / Scale + Long * 0.5f;
					FColor& To = Pixels[Y * Size * 2 + Row * Size + X];
					for (int32 I = 0; I < Text.Len(); ++I)
					{
						const int32 Sx = FMath::FloorToInt32(Along - Step * I);
						const int32 Sy = FMath::FloorToInt32(Down);
						if (Sx < 0 || Sy < 0 || Sx >= CellWide || Sy >= CellHigh)
						{
							continue;
						}
						const FColor& From = Sheet[(Row * CellHigh + Sy) * SheetWide + (Text[I] - TEXT('0')) * CellWide + Sx];
						if (From.A > To.A)
						{
							To = From;
						}
					}
				}
			}
		}
		UTexture2D* Made = MakePicture(MoveTemp(Pixels), Size * 2, Size, true);
		if (Made)
		{
			Made->AddToRoot();
			Loaded.Add(Digits, Made);
		}
		return Made;
	}

	static UMaterialInterface* Find(const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/M_%s.M_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	bool HasMaterial(const TCHAR* Name)
	{
		return Find(Name) != nullptr;
	}

	UMaterialInstanceDynamic* Material(UObject* Owner, const TCHAR* Name)
	{
		UMaterialInterface* Base = Find(Name);
		if (!Base)
		{
			UE_LOG(LogGateDrop, Warning, TEXT("There is no material called M_%s. Run Tools/PackageWindows.bat to make them."), Name);
			Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
		return Base ? UMaterialInstanceDynamic::Create(Base, Owner) : nullptr;
	}
}
