// Тестове на прекия режим на джойстика: протокол и команди при натискане.
#include "joystick_protocol.hpp"
#include "ui/direct_joystick.hpp"

#include <cstdio>
#include <vector>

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

	using seeder::Command;

	std::vector<Command> run(direct_joystick::DirectJoystick &j, std::uint32_t now)
	{
		Command out[8];
		const int n = j.update(now, out, 8);
		return std::vector<Command>(out, out + n);
	}

	joystick_protocol::State state(std::uint16_t buttons, std::uint8_t count = 9)
	{
		joystick_protocol::State s;
		s.buttons = buttons;
		s.count = count;
		return s;
	}
} // namespace

int main()
{
	std::printf("protocol encode/decode\n");
	{
		joystick_protocol::State s;
		s.buttons = 0x0105;
		s.count = 9;
		s.sequence = 77;
		const auto bytes = joystick_protocol::encode(s);
		joystick_protocol::State d;
		CHECK(joystick_protocol::decode(bytes.data(), bytes.size(), d));
		CHECK(d.buttons == 0x0105 && d.count == 9 && d.sequence == 77);
		auto bad = bytes;
		bad[0] = 'X';
		CHECK(!joystick_protocol::decode(bad.data(), bad.size(), d));
		CHECK(!joystick_protocol::decode(bytes.data(), 4, d));
		CHECK((joystick_protocol::PGN & 0xFF00) == 0xFF00); // Proprietary B
	}

	std::printf("press gives one command on the rising edge\n");
	{
		direct_joystick::DirectJoystick j;
		j.on_state(1000, state(0));
		CHECK(run(j, 1000).empty());
		j.on_state(1100, state(0x0001)); // бутон 1 = вдигни
		auto c = run(j, 1100);
		CHECK(c.size() == 1 && c[0] == Command::Lift);
		j.on_state(1200, state(0x0001)); // още е натиснат
		CHECK(run(j, 1200).empty());
		j.on_state(1300, state(0)); // пуснат
		CHECK(run(j, 1300).empty());
		j.on_state(1400, state(0x0001));
		c = run(j, 1400);
		CHECK(c.size() == 1 && c[0] == Command::Lift);
	}

	std::printf("button held at (re)connection is ignored\n");
	{
		direct_joystick::DirectJoystick j;
		j.on_state(500, state(0x0002)); // „спусни“ вече е задържан
		CHECK(run(j, 500).empty());
		j.on_state(600, state(0x0002));
		CHECK(run(j, 600).empty());
		CHECK(j.connected());
		// загуба на връзка
		CHECK(run(j, 600 + joystick_protocol::TIMEOUT_MS + 1).empty());
		CHECK(!j.connected());
		j.on_state(2000, state(0x0002)); // връща се със задържан бутон – без команда
		CHECK(run(j, 2000).empty());
	}

	std::printf("all mapped buttons\n");
	{
		const Command expected[9] = { Command::Lift, Command::Lower, Command::Stop, Command::ToggleSection1, Command::ToggleSection2,
			                          Command::ToggleMode, Command::WingsIn, Command::WingsOut, Command::AckAlarms };
		for (int b = 0; b < 9; b++)
		{
			direct_joystick::DirectJoystick j;
			j.on_state(0, state(0));
			run(j, 0);
			j.on_state(100, state(static_cast<std::uint16_t>(1u << b)));
			auto c = run(j, 100);
			CHECK(c.size() == 1 && c[0] == expected[b]);
		}
		// бутон 10 няма функция
		direct_joystick::DirectJoystick j;
		j.on_state(0, state(0, 10));
		run(j, 0);
		j.on_state(100, state(1u << 9, 10));
		CHECK(run(j, 100).empty());
	}

	std::printf("buttons above count are ignored\n");
	{
		direct_joystick::DirectJoystick j;
		j.on_state(0, state(0, 7));
		run(j, 0);
		j.on_state(100, state(0x0080, 7)); // бутон 8, а джойстикът има 7
		CHECK(run(j, 100).empty());
	}

	std::printf("two buttons at once\n");
	{
		direct_joystick::DirectJoystick j;
		j.on_state(0, state(0));
		run(j, 0);
		j.on_state(100, state(0x0018)); // секция Л + Д
		auto c = run(j, 100);
		CHECK(c.size() == 2 && c[0] == Command::ToggleSection1 && c[1] == Command::ToggleSection2);
	}

	std::printf("stop held 2 s acknowledges alarms once\n");
	{
		direct_joystick::DirectJoystick j;
		j.on_state(0, state(0));
		run(j, 0);
		j.on_state(100, state(0x0004));
		auto c = run(j, 100);
		CHECK(c.size() == 1 && c[0] == Command::Stop);
		std::uint32_t t = 100;
		int acks = 0;
		for (int k = 0; k < 40; k++) // 4 s задържане, съобщения на 100 ms
		{
			t += 100;
			j.on_state(t, state(0x0004));
			for (auto cmd : run(j, t))
			{
				CHECK(cmd == Command::AckAlarms);
				acks++;
				CHECK(t >= 2100);
			}
		}
		CHECK(acks == 1);
		j.on_state(t + 100, state(0));
		CHECK(run(j, t + 100).empty());
	}

	std::printf("more presses than slots: the rest comes next cycle\n");
	{
		direct_joystick::DirectJoystick j;
		j.on_state(0, state(0));
		run(j, 0);
		j.on_state(100, state(0x0007)); // бутони 1, 2, 3 наведнъж
		Command out[2];
		int n = j.update(100, out, 2);
		CHECK(n == 2 && out[0] == Command::Lift && out[1] == Command::Lower);
		n = j.update(120, out, 2);
		CHECK(n == 1 && out[0] == Command::Stop);
		n = j.update(140, out, 2);
		CHECK(n == 0);
	}

	std::printf("reset (mode switched off) forgets held buttons\n");
	{
		direct_joystick::DirectJoystick j;
		j.on_state(0, state(0));
		run(j, 0);
		j.on_state(100, state(0x0001));
		CHECK(run(j, 100).size() == 1);
		j.reset();
		CHECK(!j.connected());
		CHECK(run(j, 150).empty());
		j.on_state(200, state(0x0001)); // още е задържан след връщане на режима
		CHECK(run(j, 200).empty());
	}

	if (0 == failures)
	{
		std::printf("ALL DIRECT JOYSTICK TESTS PASSED\n");
		return 0;
	}
	std::printf("%d FAILURE(S)\n", failures);
	return 1;
}
