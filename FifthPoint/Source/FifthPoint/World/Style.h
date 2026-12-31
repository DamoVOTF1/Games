// Bridges the plain C++ side and Unreal: units, ships, pictures, materials and recordings.
#pragma once

#include "CoreMinimal.h"
#include "Flight/Jets.h"
#include "Flight/Walls.h"
#include "Rules/Basics.h"
#include "Rules/Tuning.h"

#include <memory>
#include <vector>

class UMaterialInstanceDynamic;
class UStaticMesh;
class UTexture2D;

DECLARE_LOG_CATEGORY_EXTERN(LogFifthPoint, Log, All);

namespace Style
{
	/** Metres in, Unreal units out. */
	constexpr double Metre = 100.0;

	inline FVector ToWorld(const fp::V3& P) { return FVector(P.X * Metre, P.Y * Metre, P.Z * Metre); }
	inline FVector ToWay(const fp::V3& P) { return FVector(P.X, P.Y, P.Z); }
	FQuat ToTurn(const fp::Place& P);
	inline FTransform ToTransform(const fp::Place& P) { return FTransform(ToTurn(P), ToWorld(P.At)); }
	FString ToFString(const std::string& In);
	/** Three numbers between commas. */
	FVector Three(const fp::Tuning& Tune, const char* Area, const char* Section, const char* Key);

	/** A ship from Content/Models, by name. Loaded once and then kept. Null if there is no such file. */
	UStaticMesh* Model(const FString& Name);
	/** A flat square a metre across, looking along its own X. */
	UStaticMesh* Sheet();
	/** The inside of a ball a metre from the middle, for the sky. */
	UStaticMesh* Dome();
	/** Everything in one of the text files in Content, such as Stars/Sky.csv. */
	std::string Text(const TCHAR* File);
	/** What can be flown into. */
	std::shared_ptr<fp::Walls> Solid(const FString& Name);
	/** The small jets it turns and slides with, which may be none. */
	const fp::Jets& JetsOf(const FString& Name);
	/** A picture from Content/Textures. Loaded once and then kept. Names ending in _N or _D hold numbers, not colours. */
	UTexture2D* Picture(const FString& Name);
	/** Something said on the radio. Loaded once and kept until the game closes. Null if nobody has recorded it. */
	const std::vector<int16_t>* Voice(const FString& Name, int32& PerSecond);
	/** One of the materials Tools/make_material.py makes, by name without the M_, or something plain if it is missing. */
	UMaterialInstanceDynamic* Material(UObject* Owner, const TCHAR* Name);
	/** False when playing from the editor before the build script has made the materials. */
	bool HasMaterial(const TCHAR* Name);
}
