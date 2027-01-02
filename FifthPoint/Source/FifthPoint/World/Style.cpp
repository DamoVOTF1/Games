#include "World/Style.h"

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

DEFINE_LOG_CATEGORY(LogFifthPoint);

namespace
{
	/** One corner as Tools/models/shipkit.py writes it. */
	struct FStoredCorner
	{
		float Position[3];
		float Place[2];  // on the fine picture
		float Broad[2];  // on the one with the big stains
		int8 Normal[4];
		int8 Tangent[4];
		uint8 Colour[4]; // and how much it glows
		uint8 Made[4];   // metal, roughness, and how open to the sky it is
	};
	static_assert(sizeof(FStoredCorner) == 44, "Must match Ship.save in Tools/models/shipkit.py");

	constexpr int32 Channels = 4;

	struct FShape
	{
		TArray<FVector3f> Points;
		TArray<FVector3f> Normals;
		TArray<FVector3f> Tangents;
		TArray<FVector4f> Colours;
		TArray<FVector2f> Places[Channels];
		TArray<int32> Corners;

		int32 Add(const FVector3f& Point, const FVector3f& Normal, const FVector3f& Tangent, const FVector2f& Place)
		{
			Normals.Add(Normal);
			Tangents.Add(Tangent);
			Colours.Add(FVector4f(1.f, 1.f, 1.f, 1.f));
			for (TArray<FVector2f>& List : Places)
			{
				List.Add(Place);
			}
			return Points.Add(Point);
		}
	};

	UStaticMesh* Assemble(const FShape& From)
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
		Places.SetNumChannels(Channels);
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
			for (int32 Channel = 0; Channel < Channels; ++Channel)
			{
				Places.Set(Corner, Channel, From.Places[Channel][I]);
			}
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
		// Kept until the game closes.
		Mesh->AddToRoot();
		return Mesh;
	}

	UStaticMesh* ReadModel(const FString& Name)
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Models") / Name + TEXT(".ship");
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Path, FILEREAD_Silent))
		{
			UE_LOG(LogFifthPoint, Error, TEXT("There is no ship called %s"), *Name);
			return nullptr;
		}
		constexpr int64 HeaderSize = 12;
		uint32 Counts[2] = {0, 0};
		if (Bytes.Num() >= HeaderSize)
		{
			FMemory::Memcpy(Counts, Bytes.GetData() + 4, sizeof(Counts));
		}
		const int64 CornerBytes = static_cast<int64>(Counts[0]) * static_cast<int64>(sizeof(FStoredCorner));
		const int64 IndexBytes = static_cast<int64>(Counts[1]) * 3 * static_cast<int64>(sizeof(uint32));
		if (Counts[0] == 0 || Counts[1] == 0 || Bytes.Num() != HeaderSize + CornerBytes + IndexBytes || FMemory::Memcmp(Bytes.GetData(), "FPS3", 4) != 0)
		{
			UE_LOG(LogFifthPoint, Error, TEXT("The ship %s is damaged"), *Name);
			return nullptr;
		}
		TArray<FStoredCorner> Stored;
		Stored.SetNumUninitialized(static_cast<int32>(Counts[0]));
		// The first byte of every corner, then the second byte of every corner, and so on: like that it zips to half the size
		const int32 Many = static_cast<int32>(Counts[0]);
		constexpr int32 Each = static_cast<int32>(sizeof(FStoredCorner));
		uint8* const To = reinterpret_cast<uint8*>(Stored.GetData());
		for (int32 K = 0; K < Each; ++K)
		{
			const uint8* const From = Bytes.GetData() + HeaderSize + static_cast<int64>(K) * Many;
			for (int32 I = 0; I < Many; ++I)
			{
				To[static_cast<int64>(I) * Each + K] = From[I];
			}
		}

		FShape Raw;
		Raw.Corners.SetNumUninitialized(static_cast<int32>(Counts[1] * 3));
		FMemory::Memcpy(Raw.Corners.GetData(), Bytes.GetData() + HeaderSize + CornerBytes, static_cast<SIZE_T>(IndexBytes));
		// Each is how much further on it is than the one before
		uint32 Last = 0;
		for (int32 I = 0; I < Raw.Corners.Num(); ++I)
		{
			Last += static_cast<uint32>(Raw.Corners[I]);
			if (Last >= Counts[0])
			{
				UE_LOG(LogFifthPoint, Error, TEXT("The ship %s is damaged"), *Name);
				return nullptr;
			}
			Raw.Corners[I] = Last;
		}
		for (const FStoredCorner& V : Stored)
		{
			Raw.Points.Add(FVector3f(V.Position[0], V.Position[1], V.Position[2]) * static_cast<float>(Style::Metre));
			Raw.Normals.Add(FVector3f(V.Normal[0], V.Normal[1], V.Normal[2]).GetSafeNormal());
			Raw.Tangents.Add(FVector3f(V.Tangent[0], V.Tangent[1], V.Tangent[2]).GetSafeNormal());
			// Unreal keeps colours as bytes with the sRGB curve on, and turns them back into those same bytes for the material.
			Raw.Colours.Add(FVector4f(FLinearColor(FColor(V.Colour[0], V.Colour[1], V.Colour[2], V.Colour[3]))));
			Raw.Places[0].Add(FVector2f(V.Place[0], V.Place[1]));
			Raw.Places[1].Add(FVector2f(V.Broad[0], V.Broad[1]));
			Raw.Places[2].Add(FVector2f(V.Made[0] / 255.f, V.Made[1] / 255.f));
			Raw.Places[3].Add(FVector2f(V.Made[2] / 255.f, 0.f));
		}
		return Assemble(Raw);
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

namespace Style
{
	FQuat ToTurn(const fp::Place& P)
	{
		return FQuat(FMatrix(ToWay(P.X), ToWay(P.Y), ToWay(P.Z), FVector::ZeroVector));
	}

	FString ToFString(const std::string& In)
	{
		return FString(UTF8_TO_TCHAR(In.c_str()));
	}

	FVector Three(const fp::Tuning& Tune, const char* Area, const char* Section, const char* Key)
	{
		const std::vector<std::string> All = Tune.List(Area, Section, Key);
		const auto At = [&All](size_t I) { return I < All.size() ? FCString::Atod(*ToFString(All[I])) : 0.0; };
		return FVector(At(0), At(1), At(2));
	}

	std::string Text(const TCHAR* File)
	{
		FString All;
		if (!FFileHelper::LoadFileToString(All, *(FPaths::ProjectContentDir() / File)))
		{
			UE_LOG(LogFifthPoint, Error, TEXT("Could not read %s"), File);
		}
		return std::string(TCHAR_TO_UTF8(*All));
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
		static TWeakObjectPtr<UStaticMesh> Made;
		if (!Made.IsValid())
		{
			FShape Raw;
			const float H = static_cast<float>(Metre) * 0.5f;
			for (int32 I = 0; I < 4; ++I)
			{
				const float Right = I == 1 || I == 2 ? 1.f : 0.f;
				const float Down = I >= 2 ? 1.f : 0.f;
				// Seen from in front, its own left is on the right
				Raw.Add(FVector3f(0.f, H - Right * 2.f * H, H - Down * 2.f * H), FVector3f(1.f, 0.f, 0.f), FVector3f(0.f, -1.f, 0.f), FVector2f(Right, Down));
			}
			Raw.Corners = {0, 1, 2, 0, 2, 3};
			Made = Assemble(Raw);
		}
		return Made.Get();
	}

	UStaticMesh* Dome()
	{
		static TWeakObjectPtr<UStaticMesh> Made;
		if (!Made.IsValid())
		{
			constexpr int32 Round = 96;
			constexpr int32 Up = 48;
			FShape Raw;
			for (int32 J = 0; J <= Up; ++J)
			{
				for (int32 I = 0; I <= Round; ++I)
				{
					const float U = static_cast<float>(I) / Round;
					const float V = static_cast<float>(J) / Up;
					const float Lon = (U * 2.f - 1.f) * UE_PI;
					const float Lat = (0.5f - V) * UE_PI;
					const FVector3f Way(FMath::Cos(Lat) * FMath::Cos(Lon), FMath::Cos(Lat) * FMath::Sin(Lon), FMath::Sin(Lat));
					Raw.Add(Way * static_cast<float>(Metre), -Way, FVector3f(-FMath::Sin(Lon), FMath::Cos(Lon), 0.f), FVector2f(U, V));
				}
			}
			for (int32 J = 0; J < Up; ++J)
			{
				for (int32 I = 0; I < Round; ++I)
				{
					const int32 A = J * (Round + 1) + I;
					const int32 B = A + Round + 1;
					Raw.Corners.Append({A, A + 1, B + 1, A, B + 1, B});
				}
			}
			Made = Assemble(Raw);
		}
		return Made.Get();
	}

	std::shared_ptr<fp::Walls> Solid(const FString& Name)
	{
		static TMap<FString, std::shared_ptr<fp::Walls>> Loaded;
		if (const std::shared_ptr<fp::Walls>* Known = Loaded.Find(Name))
		{
			return *Known;
		}
		std::shared_ptr<fp::Walls> Made;
		TArray<uint8> Bytes;
		if (FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("Models") / Name + TEXT(".wall")), FILEREAD_Silent))
		{
			Made = std::make_shared<fp::Walls>();
			if (!Made->Read(Bytes.GetData(), static_cast<size_t>(Bytes.Num())))
			{
				UE_LOG(LogFifthPoint, Error, TEXT("The walls of %s are damaged"), *Name);
				Made.reset();
			}
		}
		Loaded.Add(Name, Made);
		return Made;
	}

	const fp::Jets& JetsOf(const FString& Name)
	{
		static TMap<FString, std::shared_ptr<fp::Jets>> Loaded;
		if (const std::shared_ptr<fp::Jets>* Known = Loaded.Find(Name))
		{
			return **Known;
		}
		const std::shared_ptr<fp::Jets> Made = std::make_shared<fp::Jets>();
		const FString File = TEXT("Models/") + Name + TEXT(".jets");
		if (FPaths::FileExists(FPaths::ProjectContentDir() / File))
		{
			Made->Read(Text(*File));
		}
		Loaded.Add(Name, Made);
		return *Made;
	}

	UTexture2D* Picture(const FString& Name)
	{
		static TMap<FString, TWeakObjectPtr<UTexture2D>> Loaded;
		if (const TWeakObjectPtr<UTexture2D>* Known = Loaded.Find(Name); Known && Known->IsValid())
		{
			return Known->Get();
		}
		// What has no edges to keep sharp is a .jpg, because there is a limit to how big the download may be
		const FString Stem = FPaths::ProjectContentDir() / TEXT("Textures") / Name;
		const FString Path = Stem + (FPaths::FileExists(Stem + TEXT(".jpg")) ? TEXT(".jpg") : TEXT(".png"));
		FImage Image;
		if (!FImageUtils::LoadImage(*Path, Image))
		{
			UE_LOG(LogFifthPoint, Error, TEXT("Could not read the picture %s"), *Path);
			return nullptr;
		}
		Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		const bool bColour = !Name.EndsWith(TEXT("_N")) && !Name.EndsWith(TEXT("_D"));
		TArray<FColor> Pixels(Image.AsBGRA8());
		// A .jpg cannot be seen through, so how much of it is there has a picture of its own
		const FString Clear = Stem + TEXT("_A.png");
		FImage Share;
		if (FPaths::FileExists(Clear) && FImageUtils::LoadImage(*Clear, Share) && Share.SizeX == Image.SizeX && Share.SizeY == Image.SizeY)
		{
			Share.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
			const auto There = Share.AsBGRA8();
			for (int32 I = 0; I < Pixels.Num(); ++I)
			{
				Pixels[I].A = There[I].R;
			}
		}
		UTexture2D* Made = MakePicture(MoveTemp(Pixels), Image.SizeX, Image.SizeY, bColour);
		if (Made)
		{
			Made->AddToRoot();
			Loaded.Add(Name, Made);
		}
		return Made;
	}

	const std::vector<int16_t>* Voice(const FString& Name, int32& PerSecond)
	{
		struct FSaid
		{
			std::vector<int16_t> Samples;
			int32 PerSecond = 24000;
		};
		// Never thrown away, because the sound thread may still be reading one.
		static TMap<FString, FSaid*> Loaded;
		FSaid*& Said = Loaded.FindOrAdd(Name);
		if (!Said)
		{
			Said = new FSaid();
			TArray<uint8> Bytes;
			uint32 Head[2] = {0, 0};
			if (FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("Voices") / Name + TEXT(".voice")), FILEREAD_Silent) && Bytes.Num() > 12)
			{
				FMemory::Memcpy(Head, Bytes.GetData() + 4, sizeof(Head));
				if (FMemory::Memcmp(Bytes.GetData(), "FPV1", 4) == 0 && static_cast<int64>(Head[1]) * 2 + 12 == Bytes.Num())
				{
					Said->PerSecond = static_cast<int32>(Head[0]);
					Said->Samples.resize(Head[1]);
					FMemory::Memcpy(Said->Samples.data(), Bytes.GetData() + 12, static_cast<SIZE_T>(Head[1]) * 2);
				}
			}
			if (Said->Samples.empty())
			{
				UE_LOG(LogFifthPoint, Warning, TEXT("Nobody has recorded the line %s"), *Name);
			}
		}
		PerSecond = Said->PerSecond;
		return Said->Samples.empty() ? nullptr : &Said->Samples;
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
			UE_LOG(LogFifthPoint, Warning, TEXT("There is no material called M_%s. Run Tools/PackageWindows.bat to make them."), Name);
			Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
		return Base ? UMaterialInstanceDynamic::Create(Base, Owner) : nullptr;
	}
}
