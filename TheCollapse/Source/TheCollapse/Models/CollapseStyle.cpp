#include "Models/CollapseStyle.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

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
