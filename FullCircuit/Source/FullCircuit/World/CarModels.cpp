#include "World/CarModels.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Look/Panels.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/Bridge.h"

ACarModels::ACarModels()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

UStaticMeshComponent* ACarModels::AddPart(const FString& Model, UMaterialInstanceDynamic* Skin, bool bShadow)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(RootComponent);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCastShadow(bShadow);
	Part->SetStaticMesh(Model.IsEmpty() ? Bridge::Sheet() : Bridge::Model(Model));
	Part->SetMaterial(0, Skin);
	Part->RegisterComponent();
	return Part;
}

void ACarModels::Clear()
{
	const auto Drop = [](const TObjectPtr<UStaticMeshComponent>& Part) {
		if (Part)
		{
			Part->DestroyComponent();
		}
	};
	for (const FCarParts& Old : Cars)
	{
		for (const TArray<TObjectPtr<UStaticMeshComponent>>* Some : {&Old.Shell, &Old.Panels, &Old.Wheels})
		{
			for (const TObjectPtr<UStaticMeshComponent>& Part : *Some)
			{
				Drop(Part);
			}
		}
		Drop(Old.Helmet);
		Drop(Old.Bare);
		Drop(Old.Driver);
		Drop(Old.Steering);
		Drop(Old.Light);
		Drop(Old.Shine);
	}
	Cars.Reset();
}

void ACarModels::Dress(const circuit::Race& Race)
{
	const int32 Many = static_cast<int32>(Race.Cars.size());
	const FString Wanted = Many > 0 ? Bridge::ToFString(Race.Cars[0].Machine.Made.Model) : FString();
	if (Cars.Num() != Many || !(Kind == Wanted))
	{
		Clear();
		Kind = Wanted;
		const bool bKart = Kind == TEXT("Kart");
		for (int32 I = 0; I < Many; ++I)
		{
			FCarParts New;
			New.Skin = Bridge::Material(this, TEXT("Car"));
			New.Glow = Bridge::Material(this, TEXT("Glow"));
			if (bKart)
			{
				New.Shell.Add(AddPart(TEXT("Kart_Frame"), New.Skin, true));
				New.Driver = AddPart(TEXT("Kart_Driver"), New.Skin, true);
				New.Steering = AddPart(TEXT("Kart_Steering"), New.Skin, true);
				// In the order of circuit::Zone, each with paint of its own to get scraped
				for (const TCHAR* Model : {TEXT("Kart_Nose"), TEXT("Kart_Rear"), TEXT("Kart_PodLeft"), TEXT("Kart_PodRight")})
				{
					UMaterialInstanceDynamic* Paint = Bridge::Material(this, TEXT("Car"));
					New.Paints.Add(Paint);
					New.Panels.Add(AddPart(Model, Paint, true));
				}
			}
			else
			{
				for (const TCHAR* Model : {TEXT("Car_Body"), TEXT("Car_FrontWing"), TEXT("Car_RearWing")})
				{
					New.Shell.Add(AddPart(Model, New.Skin, true));
				}
			}
			for (int32 K = 0; K < 4; ++K)
			{
				New.Wheels.Add(AddPart(Kind + (K < 2 ? TEXT("_WheelFront") : TEXT("_WheelRear")), New.Skin, true));
			}
			New.Helmet = AddPart(Kind + TEXT("_Helmet"), New.Skin, true);
			if (bKart && I == 0)
			{
				New.Bare = AddPart(TEXT("Kart_Head"), New.Skin, true);
			}
			New.Light = AddPart(Kind + TEXT("_Light"), New.Glow, false);
			New.ShineSkin = Bridge::Material(this, TEXT("Ring"));
			New.ShineSkin->SetTextureParameterValue(TEXT("Surface"), Bridge::Picture(TEXT("Puff")));
			New.ShineSkin->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.025f, 0.012f));
			New.Shine = AddPart(FString(), New.ShineSkin, false);
			New.Shine->SetTranslucentSortPriority(1);
			Cars.Add(New);
		}
	}
	for (int32 I = 0; I < Many; ++I)
	{
		Cars[I].Skin->SetVectorParameterValue(TEXT("Main"), Bridge::ToColour(Race.Cars[I].Body));
		Cars[I].Skin->SetVectorParameterValue(TEXT("Second"), Bridge::ToColour(Race.Cars[I].Wing));
	}
	if (!Ring)
	{
		RingSkin = Bridge::Material(this, TEXT("Ring"));
		RingSkin->SetTextureParameterValue(TEXT("Surface"), Bridge::Picture(TEXT("Ring")));
		Ring = AddPart(FString(), RingSkin, false);
		Ring->SetTranslucentSortPriority(2);
	}
}

void ACarModels::Show(const circuit::Tuning& Tune, const circuit::Race& Race, float DeltaSeconds, bool bMarkYours, bool bHelmetOff)
{
	Clock += DeltaSeconds;
	const double Lean = Tune.Number("Camera", "Cars", "Lean");
	const bool bKart = Kind == TEXT("Kart");
	const bool bShines = Bridge::HasMaterial(TEXT("Ring"));
	for (int32 I = 0; I < Cars.Num() && I < static_cast<int32>(Race.Cars.size()); ++I)
	{
		FCarParts& Parts = Cars[I];
		const circuit::Entrant& One = Race.Cars[I];
		const circuit::Car& Car = One.Machine;
		// Up on a jack while the crew are working
		Parts.Lifted = circuit::Ease(Parts.Lifted, One.PitLeft > 0.15f ? 0.16f : 0.f, 14.f, DeltaSeconds);
		const FQuat Hill = Bridge::Upright(Car.Slope);
		const FTransform Base(Hill * FRotator(0.0, Bridge::Degrees(Car.Yaw), 0.0).Quaternion(), Bridge::ToWorld(Car.Where, Car.Level + Parts.Lifted));

		// The body on its springs. Unreal's roll is right side down, like ours, but its pitch is nose up.
		const FRotator Tipped(-Bridge::Degrees(Car.Pitch) * Lean, 0.0, Bridge::Degrees(Car.Roll) * Lean);
		const FTransform Body = FTransform(Tipped, FVector(0.0, 0.0, Car.Heave * Bridge::Metre)) * Base;
		for (const TObjectPtr<UStaticMeshComponent>& Part : Parts.Shell)
		{
			Part->SetWorldTransform(Body);
		}

		// Brake lights come on at once and take a moment to go out.
		const float Braking = FMath::Clamp(Car.Braking * 2.5f, 0.f, 1.f);
		Parts.Lit = Braking > Parts.Lit ? Braking : circuit::Ease(Parts.Lit, Braking, 9.f, DeltaSeconds);
		Parts.Light->SetWorldTransform(Body);
		Parts.Glow->SetScalarParameterValue(TEXT("Glow"), 0.5f + 60.f * Parts.Lit);
		Parts.Shine->SetVisibility(bShines && Parts.Lit > 0.02f);
		if (Parts.Lit > 0.02f)
		{
			const double Across = Car.Made.Width * 1.9;
			Parts.Shine->SetWorldTransform(FTransform(FRotator::ZeroRotator, FVector(-Car.Made.Length * 0.62 * Bridge::Metre, 0.0, 5.0), FVector(Across, Across, 1.0)) * Base);
			Parts.ShineSkin->SetScalarParameterValue(TEXT("Strength"), 0.85f * Parts.Lit);
		}

		// The driver looks into the corner, and is pushed out of it.
		Parts.Head = circuit::Ease(Parts.Head, Car.Pull.Y, 9.f, DeltaSeconds);
		const double Turned = Bridge::Degrees(Car.Steered);
		if (bKart)
		{
			const FTransform Seat = FTransform(FRotator(0.0, 0.0, -6.5 * Parts.Head), FVector(-30.0, 0.0, 25.0)) * Body;
			Parts.Driver->SetWorldTransform(FTransform(FRotator::ZeroRotator, FVector(30.0, 0.0, -25.0)) * Seat);
			Parts.Helmet->SetWorldTransform(FTransform(FRotator(0.0, Turned * 0.9, -4.0 * Parts.Head), FVector(-10.0, 0.0, 65.0)) * Seat);
			if (Parts.Bare)
			{
				Parts.Bare->SetVisibility(bHelmetOff);
				Parts.Helmet->SetVisibility(!bHelmetOff);
				// Looking about him while he waits
				Parts.Bare->SetWorldTransform(FTransform(FRotator(2.0 * FMath::Sin(Clock * 0.5), 16.0 * FMath::Sin(Clock * 0.31) + 5.0 * FMath::Sin(Clock * 0.83), 0.0), FVector(-10.0, 0.0, 65.0)) * Seat);
			}
			Parts.Steering->SetWorldTransform(FTransform(FRotator(-31.5, 0.0, Turned * 2.2), FVector(25.0, 0.0, 62.0)) * Body);
			const std::array<circuit::Panel, static_cast<size_t>(circuit::Zone::Count)> Bent = circuit::Panels(Car, Clock);
			for (int32 K = 0; K < Parts.Panels.Num(); ++K)
			{
				const circuit::Panel& P = Bent[K];
				Parts.Panels[K]->SetVisibility(!P.bGone);
				const FTransform Hung(FRotator(Bridge::Degrees(P.Pitch), Bridge::Degrees(P.Yaw), Bridge::Degrees(P.Roll)), Bridge::ToWorld(P.Pivot) + Bridge::ToWorld(P.Move));
				Parts.Panels[K]->SetWorldTransform(FTransform(FRotator::ZeroRotator, Bridge::ToWorld(P.Pivot) * -1.0) * Hung * Body);
				const auto Scraped = [&P](const circuit::V3& C) { return Bridge::ToColour({C.X * P.Shade, C.Y * P.Shade, C.Z * P.Shade}); };
				Parts.Paints[K]->SetVectorParameterValue(TEXT("Main"), Scraped(One.Body));
				Parts.Paints[K]->SetVectorParameterValue(TEXT("Second"), Scraped(One.Wing));
			}
		}
		else
		{
			Parts.Helmet->SetWorldTransform(FTransform(FRotator(0.0, Turned * 0.8, -6.0 * Parts.Head), FVector(-6.0, -1.5 * Parts.Head, 60.0)) * Body);
		}

		for (int32 K = 0; K < 4; ++K)
		{
			const circuit::Wheel& W = Car.Wheels[K];
			const bool bFront = K < 2;
			const FVector Hub((bFront ? Car.Made.ToFront : -Car.Made.ToRear) * Bridge::Metre, (K % 2 == 0 ? -Car.Made.Side : Car.Made.Side) * Bridge::Metre, (Car.Made.WheelRadius + W.Rough) * Bridge::Metre);
			const FQuat Steer(FVector::UpVector, bFront ? Car.Steered : 0.0);
			const FQuat Spin(FVector::RightVector, FMath::Fmod(static_cast<double>(W.Turned), 2.0 * UE_DOUBLE_PI));
			Parts.Wheels[K]->SetWorldTransform(FTransform(Steer * Spin, Hub) * Base);
		}
	}
	if (Ring && !Race.Cars.empty())
	{
		const circuit::Car& Mine = Race.Cars[0].Machine;
		Ring->SetVisibility(bMarkYours && bShines);
		const double Size = Mine.Made.Length * 1.65 + 0.2 * FMath::Sin(Clock * 4.f);
		Ring->SetWorldTransform(FTransform(Bridge::Upright(Mine.Slope), Bridge::ToWorld(Mine.Where, Mine.Level + 0.045f), FVector(Size, Size, 1.0)));
		RingSkin->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.93f, 0.55f));
	}
}
