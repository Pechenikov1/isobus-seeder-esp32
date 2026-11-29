// Директен режим на джойстика: собствено CAN съобщение (J1939 Proprietary B, broadcast).
// Използва се, когато терминалът не поддържа AUX-N (напр. AgIsoVirtualTerminal).
// Общ файл за фърмуера на сеялката (firmware/) и на джойстика (AUX-N_joystick/).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace joystick_protocol
{
	/// PGN 0xFF4A – Proprietary B, разширение 0x4A ('J'), до всички (broadcast)
	constexpr std::uint32_t PGN = 0xFF4A;
	constexpr std::uint8_t MAGIC = 'J';
	constexpr std::uint8_t VERSION = 1;
	constexpr std::uint8_t MAX_BUTTONS = 16;

	constexpr std::uint32_t SEND_PERIOD_MS = 100; ///< джойстикът изпраща поне на 100 ms (и веднага при промяна)
	constexpr std::uint32_t TIMEOUT_MS = 350; ///< без съобщение толкова време = бутоните се смятат за пуснати

	struct State
	{
		std::uint16_t buttons = 0; ///< бит N = бутон N+1 е натиснат
		std::uint8_t count = 0; ///< брой свързани бутони
		std::uint8_t sequence = 0; ///< брояч, расте с всяко съобщение
	};

	/// Байтове: 0 'J', 1 версия, 2-3 бутони (little endian), 4 брояч, 5 брой бутони, 6-7 0xFF
	inline std::array<std::uint8_t, 8> encode(const State &s)
	{
		return { MAGIC,
			     VERSION,
			     static_cast<std::uint8_t>(s.buttons & 0xFF),
			     static_cast<std::uint8_t>(s.buttons >> 8),
			     s.sequence,
			     s.count,
			     0xFF,
			     0xFF };
	}

	inline bool decode(const std::uint8_t *data, std::size_t length, State &out)
	{
		if ((nullptr == data) || (length < 6) || (MAGIC != data[0]) || (VERSION != data[1]) || (data[5] > MAX_BUTTONS))
		{
			return false;
		}
		out.buttons = static_cast<std::uint16_t>(data[2] | (data[3] << 8));
		out.sequence = data[4];
		out.count = data[5];
		return true;
	}
} // namespace joystick_protocol
