// Bridges the plain C++ rules and Unreal: units, colours and tuning lookups.
#pragma once

#include "CoreMinimal.h"
#include "Rules/Basics.h"
#include "Rules/Tuning.h"

class UMaterialInstanceDynamic;
class UStaticMesh;
class UTexture2D;

DECLARE_LOG_CATEGORY_EXTERN(LogCollapse, Log, All);

namespace CollapseStyle
{
	/** One map block in Unreal units. */
	constexpr float Block = 100.f;

	/** Map position (in blocks) to world position, Height blocks above the floor. */
	FVector ToWorld(collapse::Vec P, float Height = 0.f);
	/** World direction or position back to the map. */
	collapse::Vec ToMap(const FVector& World);

	FString Text(const collapse::Tuning& Tune, const char* Area, const char* Section, const char* Key);
	FLinearColor Colour(const collapse::Tuning& Tune, const char* Area, const char* Section, const char* Key);
	FString ToFString(const std::string& In);

	UStaticMesh* Shape(const TCHAR* Name); // Cube, Sphere, Cylinder or Cone
	/** A picture from Content/Textures, by name. Loaded once and then kept. Null if there is none. */
	UTexture2D* Picture(const FString& Name);
	/** Glow is how strongly the colour shines by itself. */
	UMaterialInstanceDynamic* Paint(UObject* Owner, const collapse::Tuning& Tune, const FLinearColor& Colour, float Glow = 0.f);
	/** One of the materials named in Models.ini: Model, Tile, Flow or Haze. Null if the build has not made it. */
	UMaterialInstanceDynamic* Special(UObject* Owner, const collapse::Tuning& Tune, const char* Which);
	/** The colour that goes with a player, from 0, when there is more than one of them. */
	FLinearColor OfPlayer(const collapse::Tuning& Tune, int32 Player);
	/** For the sculpted models, which bring their own colours. Tint is laid over them. */
	UMaterialInstanceDynamic* Sculpted(UObject* Owner, const collapse::Tuning& Tune, float Glow, const FLinearColor& Tint = FLinearColor::White);
}
