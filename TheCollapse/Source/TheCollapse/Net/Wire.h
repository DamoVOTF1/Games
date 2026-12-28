// What the game needs from a network: a way to send somebody a small packet, which may or may not get there.
#pragma once

#include <cstdint>
#include <vector>

namespace collapse
{
	class Wire
	{
	public:
		virtual ~Wire() = default;
		/** To is a number from Receive, or 0 for the host. Never more than Most bytes. */
		virtual void Send(int To, const std::vector<uint8_t>& Bytes) = 0;
		/** The next packet that has come in, if there is one. From is the same number every time for the same person. */
		virtual bool Receive(int& From, std::vector<uint8_t>& Bytes) = 0;
		static constexpr size_t Most = 1150;
	};
}
