// Bridges the plain C++ side and Unreal: units, models, pictures and materials.
#pragma once

#include "CoreMinimal.h"
#include "Rules/Basics.h"
#include "Rules/Tuning.h"
#include "Scenery/Land.h"

class UMaterialInstanceDynamic;
class UStaticMesh;
class UTexture2D;

DECLARE_LOG_CATEGORY_EXTERN(LogGateDrop, Log, All);

namespace MotoStyle
{
	/** Metres in, Unreal units out. */
	constexpr float Metre = 100.f;

	inline FVector ToWorld(const moto::V3& P) { return FVector(P.X * Metre, P.Y * Metre, P.Z * Metre); }
	inline FVector ToWay(const moto::V3& P) { return FVector(P.X, P.Y, P.Z); }
	inline FLinearColor ToColour(const moto::V3& C) { return FLinearColor(C.X, C.Y, C.Z, 1.f); }
	FTransform ToTransform(const moto::Place& P, float Size = 1.f);
	FString ToFString(const std::string& In);

	/** A model from Content/Models, by name. Loaded once and then kept. Null if there is no such file. */
	UStaticMesh* Model(const FString& Name);
	/** A piece of ground. */
	UStaticMesh* Build(const moto::Mesh& From);
	/** A picture from Content/Textures. Loaded once and then kept. Names ending in _N hold bumps. */
	UTexture2D* Picture(const FString& Name);
	/** Somebody's number, dark in the left half and white in the right, made out of Digits.png. */
	UTexture2D* Number(int32 Digits);
	/** One of the materials Tools/make_material.py makes, by name without the M_, or something plain if it is missing. */
	UMaterialInstanceDynamic* Material(UObject* Owner, const TCHAR* Name);
	/** False when playing from the editor before the build script has made the materials. */
	bool HasMaterial(const TCHAR* Name);
}
