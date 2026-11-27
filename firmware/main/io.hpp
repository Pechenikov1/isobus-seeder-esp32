// Входове/изходи на платката: изходи към MOSFET-ите, филтрирани входове, обороти на вентилатора, светодиод.
#pragma once

#include "logic/seeder_logic.hpp"

#include <cstdint>

namespace io
{
	/// Конфигурира изводите. Всички изходи остават изключени.
	void init();

	/// Чете входовете (вика се на всеки цикъл, напр. 20 ms) и прилага филтър против трептене.
	/// pulsesPerRev – импулси на оборот на датчика на вентилатора.
	seeder::Inputs read_inputs(std::uint32_t nowMs, std::int32_t pulsesPerRev);

	/// Суров (филтриран) вход по индекс 0..9 – за диагностика.
	bool input_active(int index);

	/// Записва изходите към MOSFET-ите.
	void write_outputs(const seeder::Outputs &out);

	/// Изключва всички изходи веднага (авария / рестарт).
	void all_outputs_off();

	/// Отбелязва CAN кадър (вика се от CAN нишката) – светодиодът мига при трафик.
	void note_can_activity();

	/// Обновява светодиода: трафик = бързо премигване, без трафик = кратко примигване на 1 s,
	/// активна аларма = двойно примигване.
	void update_led(std::uint32_t nowMs, bool alarmActive);
} // namespace io
