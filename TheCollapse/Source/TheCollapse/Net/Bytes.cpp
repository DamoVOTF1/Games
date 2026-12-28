#include "Net/Bytes.h"

namespace collapse
{
	namespace
	{
		constexpr float Fine = 200.f;  // steps in a block, for where the mouse is
		constexpr float Stick = 100.f; // and in a whole push, for which way they are going

		int16_t Squeeze(float What, float Steps)
		{
			const float Whole = std::floor(What * Steps + 0.5f);
			return static_cast<int16_t>(Whole > 32000.f ? 32000.f : Whole < -32000.f ? -32000.f : Whole == Whole ? Whole : 0.f);
		}
	}

	void BytesOut::Input(const PlayerInput& In)
	{
		const bool Wants = In.Wants.What != Order::None;
		const bool Moves = In.Move.Length() > 0.001f;
		const int Bits = (In.Stand ? 1 : 0) | (In.Dig ? 2 : 0) | (In.Attack ? 4 : 0) | (In.Sprint ? 8 : 0) | (In.Jump ? 16 : 0) | (In.Potion ? 32 : 0) | (In.ManaPotion ? 64 : 0) |
			(In.Use ? 128 : 0) | (In.Skip ? 256 : 0) | (Wants ? 512 : 0) | (Moves ? 1024 : 0) | (In.Weapon >= 0 ? 2048 : 0) | (In.Spell >= 0 ? 4096 : 0);
		Put(static_cast<uint16_t>(Bits));
		Put(Squeeze(In.Aim.X, Fine));
		Put(Squeeze(In.Aim.Y, Fine));
		if (Moves)
		{
			// Cut down only if it is still too long once it has been rounded, or going through here twice would not be the same as once.
			Vec Way = In.Move.Length() > 1.2f ? In.Move.Unit() : In.Move;
			const float X = Squeeze(Way.X, Stick), Y = Squeeze(Way.Y, Stick);
			Way = X * X + Y * Y > 103.f * 103.f ? Way.Unit() : Way;
			Put(static_cast<int8_t>(Squeeze(Way.X, Stick)));
			Put(static_cast<int8_t>(Squeeze(Way.Y, Stick)));
		}
		if (In.Weapon >= 0)
		{
			Put(static_cast<uint8_t>(In.Weapon));
		}
		if (In.Spell >= 0)
		{
			Put(static_cast<uint8_t>(In.Spell));
		}
		if (Wants)
		{
			Put(static_cast<uint8_t>(In.Wants.What));
			Put(In.Wants.A);
			Put(In.Wants.B);
			Put(In.Wants.C);
			Put(In.Wants.D);
		}
	}

	PlayerInput BytesIn::Input()
	{
		PlayerInput In;
		const int Bits = Get<uint16_t>();
		In.Stand = (Bits & 1) != 0;
		In.Dig = (Bits & 2) != 0;
		In.Attack = (Bits & 4) != 0;
		In.Sprint = (Bits & 8) != 0;
		In.Jump = (Bits & 16) != 0;
		In.Potion = (Bits & 32) != 0;
		In.ManaPotion = (Bits & 64) != 0;
		In.Use = (Bits & 128) != 0;
		In.Skip = (Bits & 256) != 0;
		In.Aim.X = static_cast<float>(Get<int16_t>()) / Fine;
		In.Aim.Y = static_cast<float>(Get<int16_t>()) / Fine;
		if ((Bits & 1024) != 0)
		{
			In.Move.X = static_cast<float>(Get<int8_t>()) / Stick;
			In.Move.Y = static_cast<float>(Get<int8_t>()) / Stick;
		}
		In.Weapon = (Bits & 2048) != 0 ? Get<uint8_t>() : -1;
		In.Spell = (Bits & 4096) != 0 ? Get<uint8_t>() : -1;
		if ((Bits & 512) != 0)
		{
			In.Wants.What = static_cast<Order>(Get<uint8_t>());
			In.Wants.A = Get<int16_t>();
			In.Wants.B = Get<int16_t>();
			In.Wants.C = Get<int16_t>();
			In.Wants.D = Get<int16_t>();
		}
		return In;
	}

	PlayerInput Rounded(const PlayerInput& In)
	{
		BytesOut Out;
		Out.Input(In);
		BytesIn Back{Out.All};
		return Back.Input();
	}
}
