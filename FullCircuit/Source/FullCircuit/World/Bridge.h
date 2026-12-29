// Between the plain C++ side and Unreal: units, models, pictures and materials.
#pragma once

#include "CoreMinimal.h"
#include "Look/Bridges.h"
#include "Rules/Maths.h"
#include "Rules/Tuning.h"
#include "Track/Land.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UTexture2D;

DECLARE_LOG_CATEGORY_EXTERN(LogFullCircuit, Log, All);

namespace Bridge
{
	/** Metres in, Unreal units out. */
	constexpr double Metre = 100.0;

	inline FVector ToWorld(const circuit::V2& P, float Up = 0.f) { return FVector(P.X * Metre, P.Y * Metre, Up * Metre); }
	inline FVector ToWorld(const circuit::V3& P) { return FVector(P.X * Metre, P.Y * Metre, P.Z * Metre); }
	/** A colour as it looks on a screen, for the lights to work with. */
	FLinearColor ToColour(const circuit::V3& C);
	FString ToFString(const std::string& In);
	double Degrees(float Radians);

	/** A model from Content/Models, by name. Loaded once and then kept. Null if there is no such file. */
	UStaticMesh* Model(const FString& Name);
	/** A flat square a metre across, facing up. */
	UStaticMesh* Sheet();
	/** Turns something that stands up straight so that it stands on a slope. */
	FQuat Upright(const circuit::V2& Slope);
	/** The ground, hills and all, with holes in it. Each hole is X and Y from, then X and Y to, in metres. */
	UStaticMesh* Ground(const TArray<FVector4>& Holes, const circuit::Land& Hills);
	/** Whatever is made of flat pieces, all in one. */
	UStaticMesh* Slabs(const std::vector<circuit::Slab>& From);
	/** The walls down the sides of the holes. */
	UStaticMesh* Quay(const TArray<FVector4>& Holes);
	/** A picture from Content/Textures. Loaded once and then kept. Names ending in _N hold numbers and not colours. */
	UTexture2D* Picture(const FString& Name);
	/** One of the materials Tools/make_materials.py makes, by name without the M_, or something plain if it is missing. */
	UMaterialInstanceDynamic* Material(UObject* Owner, const TCHAR* Name);
	/** False when playing from the editor before the build script has made the materials. */
	bool HasMaterial(const TCHAR* Name);
}
