// Тест на бутоните: филтър и стойности за AUX-N.
#include "buttons.hpp"
#include "status_led.hpp"

#include <cstdio>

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
	using buttons::Button;

	std::printf("short glitch is ignored\n");
	{
		Button b;
		std::uint32_t t = 0;
		for (; t < 100; t += 4)
		{
			CHECK(!b.update(false, t).changed);
		}
		for (int k = 0; k < 5; k++, t += 4) // 20 ms смущение
		{
			CHECK(!b.update(true, t).changed);
		}
		for (; t < 300; t += 4)
		{
			CHECK(!b.update(false, t).changed);
		}
		CHECK(!b.pressed());
	}

	std::printf("press -> 1, held -> 2, release -> 0, counter\n");
	{
		Button b;
		std::uint32_t t = 0;
		int changes = 0;
		std::uint16_t last1 = 0;
		std::uint16_t last2 = 0;
		std::uint32_t pressedAt = 0;
		std::uint32_t heldAt = 0;
		for (; t < 1000; t += 4)
		{
			auto r = b.update(t >= 100, t);
			if (r.changed)
			{
				changes++;
				if (1 == r.value1)
				{
					pressedAt = t;
				}
				if (2 == r.value1)
				{
					heldAt = t;
				}
				last1 = r.value1;
				last2 = r.value2;
			}
		}
		CHECK(changes == 2);
		CHECK(pressedAt >= 130 && pressedAt <= 136);
		CHECK(heldAt >= pressedAt + 300 && heldAt <= pressedAt + 304);
		CHECK(last1 == 2 && last2 == 1);
		CHECK(b.pressed());
		bool released = false;
		for (; t < 1200; t += 4)
		{
			auto r = b.update(false, t);
			if (r.changed)
			{
				released = true;
				CHECK(r.value1 == 0 && r.value2 == 1);
			}
		}
		CHECK(released && !b.pressed());
		// второ кратко натискане – брояч 2, без „задържан“
		for (; t < 1300; t += 4)
		{
			b.update(true, t);
		}
		std::uint16_t v1 = 0;
		std::uint16_t v2 = 0;
		for (; t < 1400; t += 4)
		{
			auto r = b.update(false, t);
			if (r.changed)
			{
				v1 = r.value1;
				v2 = r.value2;
			}
		}
		CHECK(v1 == 0 && v2 == 2);
	}

	std::printf("status LED: fault fast, searching slow, connected steady\n");
	{
		using status_led::State;
		CHECK(status_led::state(false, true) == State::CanFault);
		CHECK(status_led::state(true, false) == State::Searching);
		CHECK(status_led::state(true, true) == State::Connected);
		int fast = 0;
		int slow = 0;
		for (std::uint32_t t = 50; t < 2000; t += 50) // както основният цикъл
		{
			CHECK(status_led::is_on(State::Connected, t));
			fast += status_led::is_on(State::CanFault, t) != status_led::is_on(State::CanFault, t - 50);
			slow += status_led::is_on(State::Searching, t) != status_led::is_on(State::Searching, t - 50);
		}
		CHECK(fast == 19);
		CHECK(slow == 3);
	}

	if (0 == failures)
	{
		std::printf("ALL BUTTON TESTS PASSED\n");
		return 0;
	}
	std::printf("%d FAILURE(S)\n", failures);
	return 1;
}
