// Тест на AUX-N функциите на сеялката: номер на обект -> команда, само при натискане.
#include "ui/aux_functions.hpp"
#include "vt_ids.hpp"

#include <cstdio>
#include <set>

namespace
{
	int failures = 0;

#define CHECK(cond)                                                       \
	do                                                                    \
	{                                                                     \
		if (!(cond))                                                      \
		{                                                                 \
			std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++;                                                   \
		}                                                                 \
	} while (0)
} // namespace

int main()
{
	using seeder::Command;
	struct Case
	{
		std::uint16_t id;
		Command cmd;
	};
	const Case cases[] = {
		{ vt_ids::AUX_LIFT, Command::Lift },
		{ vt_ids::AUX_LOWER, Command::Lower },
		{ vt_ids::AUX_STOP, Command::Stop },
		{ vt_ids::AUX_SECTION1, Command::ToggleSection1 },
		{ vt_ids::AUX_SECTION2, Command::ToggleSection2 },
		{ vt_ids::AUX_MODE, Command::ToggleMode },
		{ vt_ids::AUX_WINGS_IN, Command::WingsIn },
		{ vt_ids::AUX_WINGS_OUT, Command::WingsOut },
		{ vt_ids::AUX_ACK, Command::AckAlarms },
	};

	std::printf("every AUX function maps to its own command\n");
	std::set<int> seen;
	for (const auto &c : cases)
	{
		CHECK(aux_functions::command_for(c.id) == c.cmd);
		seen.insert(static_cast<int>(c.cmd));
	}
	CHECK(seen.size() == 9);

	std::printf("command only on press (not held, not released)\n");
	for (const auto &c : cases)
	{
		CHECK(aux_functions::on_event(c.id, aux_functions::VALUE_PRESSED) == c.cmd);
		CHECK(aux_functions::on_event(c.id, aux_functions::VALUE_HELD) == Command::None);
		CHECK(aux_functions::on_event(c.id, aux_functions::VALUE_RELEASED) == Command::None);
	}

	std::printf("unknown objects give no command\n");
	CHECK(aux_functions::command_for(vt_ids::KEY_LIFT) == Command::None);
	CHECK(aux_functions::command_for(0xFFFF) == Command::None);

	if (0 == failures)
	{
		std::printf("ALL AUX TESTS PASSED\n");
		return 0;
	}
	std::printf("%d FAILURE(S)\n", failures);
	return 1;
}
