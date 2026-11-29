// Директен режим на джойстика (собствено CAN съобщение) – за терминали без AUX-N задаване,
// напр. AgIsoVirtualTerminal. Фиксирано разпределение на бутоните. Чист C++ – тества се на компютър.
#pragma once

#include "../logic/seeder_logic.hpp"
#include "joystick_protocol.hpp"

#include <array>
#include <cstdint>

namespace direct_joystick
{
	/// Разпределение: бутон 1..10 -> команда
	constexpr std::array<seeder::Command, 10> BUTTON_MAP = { {
	  seeder::Command::Lift, // 1
	  seeder::Command::Lower, // 2
	  seeder::Command::Stop, // 3 (задържан 2 s = потвърди аларма)
	  seeder::Command::ToggleSection1, // 4
	  seeder::Command::ToggleSection2, // 5
	  seeder::Command::ToggleMode, // 6
	  seeder::Command::WingsIn, // 7
	  seeder::Command::WingsOut, // 8
	  seeder::Command::AckAlarms, // 9
	  seeder::Command::None, // 10
	} };

	constexpr std::uint32_t STOP_HOLD_ACK_MS = 2000;

	/// Следи състоянието на бутоните и дава команда при натискане (преден фронт).
	class DirectJoystick
	{
	public:
		/// Получено съобщение от джойстика
		void on_state(std::uint32_t nowMs, const joystick_protocol::State &state);

		/// Вика се на всеки цикъл. Записва до maxCommands команди в out и връща броя им.
		/// Ако командите са повече, останалите се дават при следващото извикване.
		int update(std::uint32_t nowMs, seeder::Command *out, int maxCommands);

		bool connected() const
		{
			return online;
		}

		/// Прекъсва връзката (напр. при смяна на режима) – задържаните бутони не дават команда.
		void reset();

	private:
		bool online = false;
		std::uint16_t current = 0;
		std::uint16_t handled = 0; ///< бутони, чието натискане вече е обработено
		std::uint32_t lastMessageMs = 0;
		std::uint32_t stopPressedSinceMs = 0;
		bool stopAckSent = false;
	};
} // namespace direct_joystick
