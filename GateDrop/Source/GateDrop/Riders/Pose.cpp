#include "Riders/Pose.h"

namespace moto
{
	const char* PartModel(int Which)
	{
		static const char* const Names[PartCount] = {"Bike_Body", "Bike_Swing", "Bike_Front", "Bike_Fork", "Bike_WheelFront", "Bike_WheelRear",
			"Rider_Torso", "Rider_Head", "Rider_UpperArm", "Rider_UpperArm", "Rider_ForeArm", "Rider_ForeArm", "Rider_Thigh", "Rider_Thigh", "Rider_Shin", "Rider_Shin",
			"Sign_Small", "Sign_Small", "Sign_Small", "Sign_Back"};
		return Names[Which];
	}

	namespace
	{
		const V3 Pivot{-0.12f, 0.f, 0.42f};
		const V3 Clamp_{0.485f, 0.f, 0.935f};
		const V3 RearAxle{-0.70f, 0.f, 0.335f};
		const V3 FrontAxle{0.78f, 0.f, 0.355f};

		/** Bends a limb so that it reaches from Root to Goal, with the joint in the middle pointing towards Pole. */
		void Reach(const V3& Root, V3 Goal, float First, float Second, const V3& Pole, Place& Upper, Place& Lower)
		{
			V3 Way = Goal - Root;
			const float Far = Clamp(Way.Length(), 0.12f, (First + Second) * 0.998f);
			Way = Way.Unit();
			const float Along = (First * First - Second * Second + Far * Far) / (2.f * Far);
			const float Out = std::sqrt(std::max(0.f, First * First - Along * Along));
			const V3 Side = (Pole - Way * Dot(Pole, Way)).Unit();
			const V3 Joint = Root + Way * Along + Side * Out;
			Goal = Root + Way * Far;
			Upper = Facing(Root, Joint - Root, Pole);
			Lower = Facing(Joint, Goal - Joint, Pole);
		}

		/** Turned about an axis through At. */
		Place About(const V3& At, const V3& Axis, float Angle)
		{
			const float C = std::cos(Angle);
			const float S = std::sin(Angle);
			const auto Spin = [&](const V3& V) { return V * C + Cross(Axis, V) * S + Axis * (Dot(Axis, V) * (1.f - C)); };
			return {At, Spin({1.f, 0.f, 0.f}), Spin({0.f, 1.f, 0.f}), Spin({0.f, 0.f, 1.f})};
		}
	}

	Pose Arrange(const Rider& R, const Place& Bike, float Seconds)
	{
		Pose Out;
		std::array<Place, PartCount>& At = Out.At;

		// ---- The bike
		const float Sink = 0.075f - 0.24f * R.Squash;
		Place Body = Bike;
		Body.At = Bike.Point({0.f, 0.f, Sink});
		At[PartBody] = Body;
		const V3 Rear = RearAxle - V3{0.f, 0.f, Sink};
		const V3 Reach_ = Rear - Pivot;
		const V3 Usual = RearAxle - Pivot;
		At[PartSwing] = Body * Turned(0.f, std::atan2(Usual.Z, -Usual.X) - std::atan2(Reach_.Z, -Reach_.X), 0.f, Pivot);
		At[PartWheelRear] = Body * Turned(0.f, -std::fmod(R.Wheel, 2.f * Pi), 0.f, Rear);
		const V3 Rake = (Clamp_ - FrontAxle).Unit();
		const Place Steered = Body * About(Clamp_, Rake, R.Turning);
		At[PartFront] = Steered;
		const V3 Axle = FrontAxle - Clamp_ + Rake * (-Sink / Rake.Z);
		At[PartFork] = Steered * Turned(0.f, 0.f, 0.f, Axle);
		At[PartWheelFront] = Steered * Turned(0.f, -std::fmod(R.Wheel * 0.95f, 2.f * Pi), 0.f, Axle);

		// ---- The rider
		constexpr float Spine = 0.55f;
		constexpr float ArmA = 0.285f;
		constexpr float ArmB = 0.29f;
		constexpr float LegA = 0.43f;
		constexpr float LegB = 0.44f;
		if (R.IsDown())
		{
			// Arms and legs everywhere.
			const float Calm = 1.f - Smooth(0.5f, 1.3f, R.DownSince);
			const float T = R.ThrownSpin;
			Place Torso = Turned(R.Heading + 0.6f * std::sin(static_cast<float>(R.Id)), -T, 0.5f * std::sin(T * 0.7f), R.Thrown);
			Torso.At = R.Thrown - Torso.X * 0.25f;
			At[PartTorso] = Torso;
			At[PartHead] = Torso * Turned(0.f, 1.2f + 0.3f * std::sin(T), 0.f, {Spine, 0.f, 0.02f});
			for (int Side = 0; Side < 2; ++Side)
			{
				const float Y = Side ? 1.f : -1.f;
				const float W = std::sin(Seconds * 13.f + Y) * Calm;
				Reach(Torso.Point({0.43f, 0.185f * Y, 0.f}), Torso.Point({0.55f + 0.2f * W, 0.62f * Y, 0.2f * W}), ArmA, ArmB, Torso.Way({-0.5f, Y, 0.4f}), At[PartUpperArmL + Side], At[PartForeArmL + Side]);
				Reach(Torso.Point({0.f, 0.09f * Y, -0.01f}), Torso.Point({-0.66f, (0.28f + 0.1f * W) * Y, 0.25f + 0.25f * W * Y}), LegA, LegB, Torso.Way({0.f, 0.4f * Y, 1.f}), At[PartThighL + Side], At[PartShinL + Side]);
			}
		}
		else
		{
			const bool bWaiting = R.Speed < 2.2f && !R.InAir;
			const float Up = R.InAir ? Smooth(0.f, 0.22f, R.AirTime) : 0.f;
			const float Sit = bWaiting ? 1.f : Smooth(0.30f, 0.72f, std::fabs(R.Lean)) * (1.f - Up) * (R.InAir ? 0.f : 1.f);
			const float Gas = R.Doing_.Gas * (1.f - Up);
			const float Side = R.Lean >= 0.f ? 1.f : -1.f;
			V3 Hips = Lerp(V3{-0.25f - 0.05f * Gas + 0.07f * R.Doing_.Brake, 0.f, 1.19f - 0.17f * R.Crouched - 0.12f * std::max(0.f, R.Squash - 0.3f) + 0.05f * Up}, V3{-0.10f, 0.f, 1.03f}, Sit);
			V3 Back = Lerp(V3{0.80f, 0.f, 0.60f - 0.10f * R.Crouched}, V3{0.52f, 0.f, 0.85f}, Sit);
			// Stays more upright than the bike does.
			Hips.Y -= std::sin(R.Lean) * 0.12f;
			Back.Y -= R.Lean * 0.30f;
			V3 Hand[2] = {At[PartFront].Point({-0.105f, -0.34f, 0.175f}), At[PartFront].Point({-0.105f, 0.34f, 0.175f})};
			V3 Foot[2] = {{-0.10f, -0.215f, 0.445f}, {-0.10f, 0.215f, 0.445f}};
			V3 Knee[2] = {{1.f, -0.35f, 0.1f}, {1.f, 0.35f, 0.1f}};
			if (bWaiting)
			{
				Foot[0] = {-0.02f, -0.36f, 0.09f - Sink};
			}
			else if (Sit > 0.f)
			{
				// The inside leg comes off for a corner.
				const int In = Side > 0.f ? 1 : 0;
				const float Off = Smooth(0.25f, 0.9f, Sit);
				Foot[In] = Lerp(Foot[In], V3{0.34f, 0.44f * Side, 0.52f}, Off);
				Knee[In] = Lerp(Knee[In], V3{0.35f, 0.6f * Side, 1.f}, Off);
			}
			const float Show = R.TrickAmount * R.TrickAmount * (3.f - 2.f * R.TrickAmount);
			if (Show > 0.f)
			{
				switch (R.Doing)
				{
				case Trick::Superman:
					Hips = Lerp(Hips, V3{-0.52f, 0.f, 1.42f}, Show);
					Back = Lerp(Back, V3{1.f, 0.f, -0.06f}, Show);
					for (int I = 0; I < 2; ++I)
					{
						const float Y = I ? 1.f : -1.f;
						Foot[I] = Lerp(Foot[I], V3{-1.36f, 0.16f * Y, 1.52f + 0.04f * std::sin(Seconds * 9.f + Y)}, Show);
						Knee[I] = Lerp(Knee[I], V3{0.f, 0.3f * Y, -1.f}, Show);
					}
					break;
				case Trick::LegOver:
					Hips = Lerp(Hips, V3{-0.18f, -0.10f, 1.24f}, Show);
					Foot[1] = Lerp(Foot[1], V3{0.12f, -0.60f, 1.22f}, Show);
					Knee[1] = Lerp(Knee[1], V3{0.7f, 0.2f, 1.f}, Show);
					break;
				case Trick::NoHander:
					Back = Lerp(Back, V3{0.45f, 0.f, 0.89f}, Show);
					for (int I = 0; I < 2; ++I)
					{
						Hand[I] = Lerp(Hand[I], Body.Point({-0.15f, I ? 0.80f : -0.80f, 1.74f + 0.05f * std::sin(Seconds * 11.f)}), Show);
					}
					break;
				case Trick::Backflip:
					Hips = Lerp(Hips, V3{-0.16f, 0.f, 1.08f}, Show);
					Back = Lerp(Back, V3{0.62f, 0.f, 0.74f}, Show);
					break;
				default: break;
				}
			}
			// Along the back is its X and out of the chest its Z, which puts the rider's left at +Y.
			const Place Torso = Facing(Body.Point(Hips), Body.Way(Back), Body.Way({-Back.Z, 0.f, Back.X}) * -1.f);
			At[PartTorso] = Torso;
			// Looks where they are going, not at the sky.
			const float Look = R.InAir ? -0.75f * R.Pitch - 0.08f : -0.85f * R.Pitch - 0.04f;
			Place Neck = Body;
			Neck.At = Torso.Point({Spine, 0.f, 0.03f});
			At[PartHead] = Neck * Turned(R.Turning * 0.5f + R.Lean * 0.22f - R.Yaw * 0.7f, R.Doing == Trick::Backflip ? 0.35f * Show : Look, -R.Lean * 0.62f);
			for (int I = 0; I < 2; ++I)
			{
				const float Y = I ? 1.f : -1.f;
				Reach(Torso.Point({0.43f, -0.185f * Y, 0.f}), Hand[I], ArmA, ArmB, Body.Way({-0.35f, 1.f * Y, 0.45f}), At[PartUpperArmL + I], At[PartForeArmL + I]);
				Reach(Torso.Point({0.f, -0.095f * Y, -0.02f}), Body.Point(Foot[I]), LegA, LegB, Body.Way(Knee[I]), At[PartThighL + I], At[PartShinL + I]);
			}
		}

		// ---- Numbers. A sign's X comes out of it towards you, and Z is up.
		At[PartNumberFront] = At[PartFront] * Facing({0.158f, 0.f, 0.062f}, {0.914f, 0.f, 0.407f});
		At[PartNumberLeft] = Body * Facing({-0.33f, -0.138f, 0.80f}, {0.02f, -1.f, 0.10f});
		At[PartNumberRight] = Body * Facing({-0.33f, 0.138f, 0.80f}, {0.02f, 1.f, 0.10f});
		At[PartNumberBack] = At[PartTorso] * Facing({0.27f, 0.f, 0.f}, {0.f, 0.f, -1.f}, {1.f, 0.f, 0.f});
		return Out;
	}
}
