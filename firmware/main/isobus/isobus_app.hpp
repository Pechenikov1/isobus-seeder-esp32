// ISOBUS част: CAN драйвер, адрес (NAME), Virtual Terminal, Task Controller и DM1.
#pragma once

#include "../logic/params.hpp"
#include "../ui/texts.hpp"
#include "../ui/vt_screen.hpp"
#include "dm1.hpp"
#include "tc_link.hpp"

namespace isobus_app
{
	/// Стартира CAN и всички ISOBUS клиенти. Връща false, ако CAN драйверът не тръгне.
	bool start(const seeder::Params &params, texts::Lang lang, const char *softwareVersion);

	/// Изпращане към терминала (VT)
	ui::Sink &vt_sink();
	bool vt_connected();

	tc_link::TcLink &tc();
	dm1::Dm1 &diagnostics();

	/// Проверява за „bus-off“ и възстановява CAN контролера (вика се ~1 път в секунда).
	void check_can_bus();

	/// Записва в лога състоянието на CAN шината и кои адреси се чуват (за диагностика).
	void log_bus_diagnostics();
} // namespace isobus_app
