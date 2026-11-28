// AUX-N функции на сеялката (ISO 11783-6, Auxiliary Function Type 2) -> команди за логиката.
// Водачът задава на терминала кой бутон на джойстика коя функция управлява.
// Чист C++ – тества се на компютър.
#pragma once

#include "../logic/seeder_logic.hpp"

#include <cstdint>

namespace aux_functions
{
	/// Стойност 1 на AUX-N вход „Boolean momentary“: 0 = пуснат, 1 = натиснат, 2 = задържан
	constexpr std::uint16_t VALUE_RELEASED = 0;
	constexpr std::uint16_t VALUE_PRESSED = 1;
	constexpr std::uint16_t VALUE_HELD = 2;

	/// AUX-N функция (номер на обект от пула) -> команда. Command::None за непознат номер.
	seeder::Command command_for(std::uint16_t functionObjectId);

	/// Команда се дава само при натискане – задържане и пускане не правят нищо
	/// (поведението е като на бутоните на екрана).
	inline seeder::Command on_event(std::uint16_t functionObjectId, std::uint16_t value1)
	{
		return (VALUE_PRESSED == value1) ? command_for(functionObjectId) : seeder::Command::None;
	}
} // namespace aux_functions
