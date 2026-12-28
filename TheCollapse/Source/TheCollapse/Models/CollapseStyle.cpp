#include "Models/CollapseStyle.h"

#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "TextureResource.h"

DEFINE_LOG_CATEGORY(LogCollapse);

namespace CollapseStyle
{
	FVector ToWorld(collapse::Vec P, float Height)
	{
		return FVector(P.X * Block, P.Y * Block, Height * Block);
	}

	collapse::Vec ToMap(const FVector& World)
	{
		return collapse::Vec{static_cast<float>(World.X) / Block, static_cast<float>(World.Y) / Block};
	}

	FString ToFString(const std::string& In)
	{
		return FString(UTF8_TO_TCHAR(In.c_str()));
	}

	FString Text(const collapse::Tuning& Tune, const char* Area, const char* Section, const char* Key)
	{
		return ToFString(Tune.Text(Area, Section, Key));
	}

	FLinearColor Colour(const collapse::Tuning& Tune, const char* Area, const char* Section, const char* Key)
	{
		return FLinearColor(FColor::FromHex(Text(Tune, Area, Section, Key)));
	}

	UStaticMesh* Shape(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
	}

	static UTexture2D* ReadPicture(const FString& Name)
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Textures") / Name + TEXT(".png");
		FImage Image;
		if (!FImageUtils::LoadImage(*Path, Image))
		{
			UE_LOG(LogCollapse, Error, TEXT("Could not read texture %s"), *Path);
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
		Picture->SRGB = true;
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

	UTexture2D* Picture(const FString& Name)
	{
		static TMap<FString, TWeakObjectPtr<UTexture2D>> Loaded;
		if (const TWeakObjectPtr<UTexture2D>* Known = Loaded.Find(Name); Known && Known->IsValid())
		{
			return Known->Get();
		}
		UTexture2D* Read = ReadPicture(Name);
		if (Read)
		{
			// Kept until the game closes, so nothing has to be read twice.
			Read->AddToRoot();
			Loaded.Add(Name, Read);
		}
		return Read;
	}

	UMaterialInstanceDynamic* Special(UObject* Owner, const collapse::Tuning& Tune, const char* Which)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *Text(Tune, "Models", "Material", Which), nullptr, LOAD_NoWarn | LOAD_Quiet);
		return Base ? UMaterialInstanceDynamic::Create(Base, Owner) : nullptr;
	}

	FLinearColor OfPlayer(const collapse::Tuning& Tune, int32 Player)
	{
		return Colour(Tune, "UI", "PlayerColours", std::to_string(Player + 1).c_str());
	}

	UMaterialInstanceDynamic* Sculpted(UObject* Owner, const collapse::Tuning& Tune, float Glow, const FLinearColor& Tint)
	{
		UMaterialInstanceDynamic* Material = Special(Owner, Tune, "Model");
		if (!Material)
		{
			// Playing from the editor before PackageWindows.bat has made the materials.
			return Paint(Owner, Tune, Tint * 0.3f);
		}
		Material->SetVectorParameterValue(TEXT("Color"), Tint);
		Material->SetScalarParameterValue(TEXT("Glow"), Glow);
		return Material;
	}

	UMaterialInstanceDynamic* Paint(UObject* Owner, const collapse::Tuning& Tune, const FLinearColor& Colour, float Glow)
	{
		const FString Path = Text(Tune, "Models", "Material", "Path");
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *Path);
		if (!Base)
		{
			Base = LoadObject<UMaterialInterface>(nullptr, *Text(Tune, "Models", "Material", "Fallback"));
		}
		if (!Base)
		{
			UE_LOG(LogCollapse, Error, TEXT("Material %s from Models.ini could not be loaded"), *Path);
			return nullptr;
		}
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, Owner);
		Material->SetVectorParameterValue(FName(*Text(Tune, "Models", "Material", "ColourParameter")), Colour);
		Material->SetScalarParameterValue(FName(*Text(Tune, "Models", "Material", "GlowParameter")), Glow);
		return Material;
	}
}
