#include "Riders/MotoPack.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Riders/Pose.h"
#include "World/MotoStyle.h"

AMotoPack::AMotoPack()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

TArray<FString> AMotoPack::KitNames(const moto::Tuning& Tune)
{
	TArray<FString> Names;
	for (const std::string& Kit : Tune.List("Riders", "Kits", "List"))
	{
		// Two colours of six letters, and then the name
		Names.Add(MotoStyle::ToFString(Kit.size() > 14 ? Kit.substr(14) : Kit));
	}
	return Names;
}

void AMotoPack::Dress(const moto::Tuning& Tune, const moto::Race& Race, int32 Kit)
{
	const std::vector<std::string> Kits = Tune.List("Riders", "Kits", "List");
	const int32 Riders = static_cast<int32>(Race.Riders.size());
	const int32 Many = Riders * moto::PartCount;
	while (Parts.Num() > Many)
	{
		Parts.Pop()->DestroyComponent();
	}
	Mains.assign(static_cast<size_t>(Riders), moto::V3{1.f, 1.f, 1.f});
	for (int32 Rider = 0; Rider < Riders; ++Rider)
	{
		moto::V3 Main{0.8f, 0.8f, 0.8f};
		moto::V3 Second{0.1f, 0.1f, 0.1f};
		if (!Kits.empty())
		{
			const std::string& Which = Kits[static_cast<size_t>(Rider == 0 ? Kit : Rider) % Kits.size()];
			if (Which.size() >= 13)
			{
				Main = moto::Palette::Hex(Which.substr(0, 6));
				Second = moto::Palette::Hex(Which.substr(7, 6));
			}
			// The same kit the other way round for the next lot, so there are more of them.
			if (Rider != 0 && (Rider / static_cast<int32>(Kits.size())) % 2 == 1)
			{
				Swap(Main, Second);
			}
		}
		Mains[Rider] = Main;
		UMaterialInstanceDynamic* Paint = MotoStyle::Material(this, TEXT("Kit"));
		Paint->SetVectorParameterValue(TEXT("Main"), MotoStyle::ToColour(Main));
		Paint->SetVectorParameterValue(TEXT("Second"), MotoStyle::ToColour(Second));
		UMaterialInstanceDynamic* Dark = MotoStyle::Material(this, TEXT("Number"));
		UMaterialInstanceDynamic* Pale = MotoStyle::Material(this, TEXT("Number"));
		UTexture2D* Digits = MotoStyle::Number(Race.Riders[Rider].Number);
		Dark->SetTextureParameterValue(TEXT("Surface"), Digits);
		Pale->SetTextureParameterValue(TEXT("Surface"), Digits);
		Pale->SetScalarParameterValue(TEXT("Light"), 1.f);
		for (int32 Which = 0; Which < moto::PartCount; ++Which)
		{
			const int32 At = Rider * moto::PartCount + Which;
			const bool bNumber = Which >= moto::PartNumberFront;
			if (At >= Parts.Num())
			{
				UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
				Part->SetupAttachment(RootComponent);
				Part->SetMobility(EComponentMobility::Movable);
				Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Part->SetCastShadow(!bNumber);
				Part->SetStaticMesh(MotoStyle::Model(UTF8_TO_TCHAR(moto::PartModel(Which))));
				Part->RegisterComponent();
				Parts.Add(Part);
			}
			Parts[At]->SetMaterial(0, !bNumber ? Paint : Which == moto::PartNumberBack ? Pale : Dark);
			Parts[At]->SetVisibility(!bNumber || MotoStyle::HasMaterial(TEXT("Number")));
		}
	}
}

void AMotoPack::Show(const moto::Race& Race, float Seconds, const FVector& Eye, bool bInHelmet)
{
	for (int32 Rider = 0; Rider < static_cast<int32>(Race.Riders.size()) && (Rider + 1) * moto::PartCount <= Parts.Num(); ++Rider)
	{
		const moto::Rider& R = Race.Riders[Rider];
		const moto::Pose Pose = moto::Arrange(R, Race.BikeAt(R), Seconds);
		const double Away = FVector::Dist(Eye, MotoStyle::ToWorld(Pose.At[moto::PartBody].At));
		// Somebody who has just got back on flickers, because nobody can hit them yet.
		const bool bBlink = R.GhostFor > 0.f && FMath::Fmod(R.GhostFor, 0.24f) < 0.09f;
		for (int32 Which = 0; Which < moto::PartCount; ++Which)
		{
			UStaticMeshComponent* Part = Parts[Rider * moto::PartCount + Which];
			const bool bNumber = Which >= moto::PartNumberFront;
			const bool bMine = Rider == 0 && bInHelmet && (Which == moto::PartHead || Which == moto::PartTorso || Which == moto::PartNumberBack);
			const bool bSeen = !bMine && !bBlink && (!bNumber || (Away < 7000.0 && MotoStyle::HasMaterial(TEXT("Number"))));
			if (Part->IsVisible() != bSeen)
			{
				Part->SetVisibility(bSeen);
			}
			if (bSeen)
			{
				Part->SetWorldTransform(MotoStyle::ToTransform(Pose.At[Which]));
			}
		}
	}
}
