// Тестове на логиката на компютър (без ESP32):
//   cmake -S test/host -B build-host && cmake --build build-host && ./build-host/test_logic
#include "seeder_logic.hpp"

#include <cstdio>
#include <cstdlib>

using namespace seeder;

static int failures = 0;

#define CHECK(cond)                                                          \
	do                                                                       \
	{                                                                        \
		if (!(cond))                                                         \
		{                                                                    \
			std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
			failures++;                                                      \
		}                                                                    \
	} while (0)

/// Прост симулатор: хидравликата стига крайния изключвач след зададено време
static Params sim_params()
{
	Params p;
	p.set(ParamId::AutoHydraulics, 1);
	p.set(ParamId::LowerTimeMs, 3000); // = времето за спускане в симулатора
	return p;
}

struct Sim
{
	Params p = sim_params();
	SeederLogic logic{ p };
	Inputs in;
	TcInput tc;
	std::uint32_t now = 1000;
	std::uint32_t liftTravelMs = 3000;
	std::uint32_t wingsTravelMs = 5000;
	std::uint32_t liftRunMs = 0; // колко време е работил клапанът в текущата посока
	std::uint32_t lowerRunMs = 0;
	std::uint32_t wingsInRunMs = 0;
	std::uint32_t wingsOutRunMs = 0;
	bool hydraulicsStuck = false;
	bool everBothLiftLower = false;
	bool everBothWings = false;

	Sim()
	{
		in.lowered = true;
		in.wingsOut = true;
		in.speedKmh = 8.0f;
		in.speedValid = true;
		logic.update(now, in, tc);
	}

	void step(std::uint32_t ms = 20)
	{
		now += ms;
		const Outputs &o = logic.outputs();
		if (!hydraulicsStuck)
		{
			if (o.lift)
			{
				in.lowered = false;
				liftRunMs += ms;
				if (liftRunMs >= liftTravelMs)
				{
					in.raised = true;
				}
			}
			else
			{
				liftRunMs = 0;
			}
			if (o.lower)
			{
				in.raised = false;
				lowerRunMs += ms;
				if (lowerRunMs >= liftTravelMs)
				{
					in.lowered = true;
				}
			}
			else
			{
				lowerRunMs = 0;
			}
			if (o.wingsIn)
			{
				in.wingsOut = false;
				wingsInRunMs += ms;
				if (wingsInRunMs >= wingsTravelMs)
				{
					in.wingsIn = true;
				}
			}
			else
			{
				wingsInRunMs = 0;
			}
			if (o.wingsOut)
			{
				in.wingsIn = false;
				wingsOutRunMs += ms;
				if (wingsOutRunMs >= wingsTravelMs)
				{
					in.wingsOut = true;
				}
			}
			else
			{
				wingsOutRunMs = 0;
			}
		}
		logic.update(now, in, tc);
		const Outputs &o2 = logic.outputs();
		everBothLiftLower |= (o2.lift && o2.lower);
		everBothWings |= (o2.wingsIn && o2.wingsOut);
	}

	void run(std::uint32_t ms)
	{
		for (std::uint32_t t = 0; t < ms; t += 20)
		{
			step();
		}
	}

	/// Стъпки, докато условието стане вярно. Връща изминалото време (0 = не се е случило).
	template<typename Pred>
	std::uint32_t run_until(Pred pred, std::uint32_t maxMs)
	{
		for (std::uint32_t t = 20; t <= maxMs; t += 20)
		{
			step();
			if (pred())
			{
				return t;
			}
		}
		return 0;
	}

	void cmd(Command c)
	{
		logic.command(c);
		step();
	}
};

static void test_manual_lift_stops_at_limit()
{
	std::printf("manual lift stops at limit switch\n");
	Sim s;
	s.cmd(Command::Lift);
	CHECK(s.logic.outputs().lift);
	s.run(3500);
	CHECK(s.in.raised);
	CHECK(!s.logic.outputs().lift);
	CHECK(0 == s.logic.status().activeAlarms);
}

static void test_lift_timeout_raises_alarm()
{
	std::printf("lift timeout -> output off + latched alarm until ack\n");
	Sim s;
	s.hydraulicsStuck = true;
	s.cmd(Command::Lift);
	s.run(7900);
	CHECK(s.logic.outputs().lift);
	s.run(200);
	CHECK(!s.logic.outputs().lift);
	CHECK(s.logic.status().activeAlarms & alarm_bit(Alarm::LiftTimeout));
	CHECK(s.logic.status().unackedAlarms & alarm_bit(Alarm::LiftTimeout));
	s.cmd(Command::AckAlarms);
	CHECK(0 == (s.logic.status().activeAlarms & alarm_bit(Alarm::LiftTimeout)));
}

static void test_section_interlock()
{
	std::printf("section cannot be switched on unless fully lowered\n");
	Sim s;
	s.in.lowered = false;
	s.step();
	s.cmd(Command::ToggleSection1);
	CHECK(!s.logic.status().manualSection[0]);
	CHECK(Reject::NotLowered == s.logic.status().lastReject);
	s.in.lowered = true;
	s.step();
	s.cmd(Command::ToggleSection1);
	CHECK(s.logic.status().manualSection[0]);
	CHECK(!s.logic.outputs().clutch[0]); // закъснение Y
	s.run(400);
	CHECK(s.logic.outputs().clutch[0]);
	// вдигане -> съединителят пада веднага
	s.cmd(Command::Lift);
	s.run(100);
	CHECK(!s.logic.outputs().clutch[0]);
}

static void test_never_both_directions()
{
	std::printf("reversing direction never energises both valves\n");
	Sim s;
	s.cmd(Command::Lift);
	s.run(1000);
	s.cmd(Command::Lower);
	CHECK(!s.logic.outputs().lift);
	CHECK(!s.logic.outputs().lower); // пауза
	s.run(200);
	CHECK(s.logic.outputs().lower);
	CHECK(!s.everBothLiftLower);
}

static void test_wings_need_raised()
{
	std::printf("wings move only when raised (default)\n");
	Sim s;
	s.cmd(Command::WingsIn);
	CHECK(!s.logic.outputs().wingsIn);
	CHECK(Reject::WingsNeedRaised == s.logic.status().lastReject);
	s.cmd(Command::Lift);
	s.run(3500);
	s.cmd(Command::WingsIn);
	CHECK(s.logic.outputs().wingsIn);
	s.run(5500);
	CHECK(s.in.wingsIn);
	CHECK(!s.logic.outputs().wingsIn);
	CHECK(!s.everBothWings);
}

static void auto_start_working(Sim &s)
{
	s.cmd(Command::ToggleMode);
	CHECK(Mode::Auto == s.logic.status().mode);
	s.tc.connected = true;
	s.tc.section[0] = true;
	s.tc.section[1] = true;
	// Посред нивата: „ВКЛ“ идва L = 5 s по-рано, съединителят тръгва T_семе = 0.5 s преди линията
	s.run(4400);
	CHECK(SeqState::Working == s.logic.status().seq);
	CHECK(!s.logic.outputs().clutch[0]);
	s.run(200);
	CHECK(s.logic.outputs().clutch[0]);
	CHECK(s.logic.outputs().clutch[1]);
}

/// Изключва двете секции и връща колко ms след това е започнало вдигането (0 = не е започнало)
static std::uint32_t switch_off_and_time_lift(Sim &s, std::uint32_t maxMs = 10000)
{
	s.tc.section[0] = false;
	s.tc.section[1] = false;
	return s.run_until([&s]() { return s.logic.outputs().lift; }, maxMs);
}

static void test_auto_headland_cycle()
{
	std::printf("auto headland at 8 km/h: WaitLift -> Lifting -> Turning -> WaitLower -> Lowering -> Ready -> Working\n");
	Sim s;
	auto_start_working(s);

	s.tc.section[0] = false; // едната секция – НЕ се вдига
	s.run(2000);
	CHECK(SeqState::Working == s.logic.status().seq);
	CHECK(!s.logic.outputs().clutch[0]);
	CHECK(s.logic.outputs().clutch[1]);

	// И двете -> WaitLift. Таймер А = 0.5 s, X = 250 cm: при 8 km/h (2.22 cm/10ms) -> 1125 ms
	s.tc.section[1] = false;
	s.step();
	CHECK(SeqState::WaitLift == s.logic.status().seq);
	CHECK(!s.logic.outputs().clutch[1]);
	s.step();
	CHECK(s.logic.status().liftInCm > 240);
	const std::uint32_t liftAfter = 40 + s.run_until([&s]() { return s.logic.outputs().lift; }, 5000);
	std::printf("  lift after %u ms (expected ~1125)\n", static_cast<unsigned>(liftAfter));
	CHECK((liftAfter >= 1080) && (liftAfter <= 1180));
	CHECK(SeqState::Lifting == s.logic.status().seq);
	s.run(3100);
	CHECK(SeqState::Turning == s.logic.status().seq);
	CHECK(!s.logic.outputs().lift);
	s.run(8000);
	CHECK(SeqState::Turning == s.logic.status().seq); // без „ВКЛ“ от TC сеялката остава горе
	CHECK(!s.logic.outputs().lower);

	// Ранно „ВКЛ“: линията е на L*v = 1111 cm. Спускане при остатък Y + v*(T_спуск + T_закъсн + T_семе) =
	// 50 + 0.2222*(3000 + 300 + 500) = 894 cm -> след 217 cm = ~975 ms
	s.tc.section[0] = true;
	s.tc.section[1] = true;
	s.step();
	CHECK(SeqState::WaitLower == s.logic.status().seq);
	s.step();
	CHECK(s.logic.status().lowerInCm > 150);
	const std::uint32_t lowerAfter = 40 + s.run_until([&s]() { return s.logic.outputs().lower; }, 5000);
	std::printf("  lower after %u ms (expected ~975)\n", static_cast<unsigned>(lowerAfter));
	CHECK((lowerAfter >= 940) && (lowerAfter <= 1020));
	CHECK(SeqState::Lowering == s.logic.status().seq);
	CHECK(!s.logic.status().lateLowering);
	const std::uint32_t clutchAfter = lowerAfter + s.run_until([&s]() { return s.logic.outputs().clutch[0]; }, 6000);
	std::printf("  clutch after %u ms (expected ~4500)\n", static_cast<unsigned>(clutchAfter));
	CHECK((clutchAfter >= 4460) && (clutchAfter <= 4560));
	CHECK(SeqState::Working == s.logic.status().seq);
	CHECK(s.logic.outputs().clutch[1]);
	CHECK(!s.everBothLiftLower);
}

static void test_lowering_scales_with_speed()
{
	std::printf("lowering point follows speed: 12 km/h -> start ~1050 ms after TC ON\n");
	Sim s;
	auto_start_working(s);
	s.in.speedKmh = 12.0f;
	CHECK(0 != switch_off_and_time_lift(s));
	s.run(3100);
	CHECK(SeqState::Turning == s.logic.status().seq);
	s.tc.section[0] = true;
	const std::uint32_t lowerAfter = s.run_until([&s]() { return s.logic.outputs().lower; }, 5000);
	std::printf("  lower after %u ms (expected ~1050)\n", static_cast<unsigned>(lowerAfter));
	CHECK((lowerAfter >= 1010) && (lowerAfter <= 1090));
	// само лявата секция е включена – дясната остава изключена
	s.run(4500);
	CHECK(s.logic.outputs().clutch[0]);
	CHECK(!s.logic.outputs().clutch[1]);
}

static void test_lift_distance_scales_with_speed()
{
	std::printf("lift distance X: 4 km/h -> 2250 ms, timer A still respected at high speed\n");
	{
		Sim s;
		auto_start_working(s);
		s.in.speedKmh = 4.0f;
		const std::uint32_t after = switch_off_and_time_lift(s);
		std::printf("  4 km/h: lift after %u ms (expected ~2250)\n", static_cast<unsigned>(after));
		CHECK((after >= 2200) && (after <= 2300));
	}
	{
		Sim s;
		s.p.set(ParamId::LiftDistanceCm, 50);
		s.logic.set_params(s.p);
		auto_start_working(s);
		const std::uint32_t after = switch_off_and_time_lift(s);
		std::printf("  X = 50 cm: lift after %u ms (timer A = 500)\n", static_cast<unsigned>(after));
		CHECK((after >= 500) && (after <= 560));
	}
}

static void test_stop_pauses_and_resumes()
{
	std::printf("tractor stops while waiting -> no hydraulics, distance freezes, warning after 30 s, resumes\n");
	Sim s;
	auto_start_working(s);
	s.tc.section[0] = false;
	s.tc.section[1] = false;
	s.run(500); // ~111 cm изминати
	s.in.speedKmh = 0.0f;
	s.run(10000);
	CHECK(SeqState::WaitLift == s.logic.status().seq);
	CHECK(!s.logic.outputs().lift);
	CHECK(Pause::Stopped == s.logic.status().pause);
	CHECK(!s.logic.status().stoppedLong);
	const std::int32_t remaining = s.logic.status().liftInCm;
	CHECK((remaining > 120) && (remaining < 150));
	s.run(21000);
	CHECK(s.logic.status().stoppedLong);
	CHECK(!s.logic.outputs().lift);
	CHECK(0 == s.logic.status().activeAlarms); // не е аларма
	CHECK(s.logic.status().liftInCm == remaining);

	s.in.speedKmh = 8.0f;
	const std::uint32_t after = s.run_until([&s]() { return s.logic.outputs().lift; }, 3000);
	std::printf("  lift %u ms after moving again (expected ~600)\n", static_cast<unsigned>(after));
	CHECK((after >= 540) && (after <= 680));
	CHECK(Pause::None == s.logic.status().pause);
	CHECK(!s.logic.status().stoppedLong);
}

static void test_stop_does_not_interrupt_started_motion()
{
	std::printf("stopping during lifting -> lifting completes, lowering waits for movement\n");
	Sim s;
	auto_start_working(s);
	CHECK(0 != switch_off_and_time_lift(s));
	s.in.speedKmh = 0.0f;
	s.run(3100);
	CHECK(s.in.raised);
	CHECK(SeqState::Turning == s.logic.status().seq);
	s.tc.section[0] = true;
	s.run(10000);
	CHECK(SeqState::WaitLower == s.logic.status().seq);
	CHECK(!s.logic.outputs().lower);
	s.in.speedKmh = 8.0f;
	s.run(200);
	CHECK(s.logic.outputs().lower); // TC включи на място – линията е тук, спуска веднага
}

static void test_speed_missing()
{
	std::printf("no speed with auto hydraulics -> alarm after 2 s, no lift; without auto hydraulics -> no alarm\n");
	Sim s;
	auto_start_working(s);
	s.in.speedValid = false;
	s.run(1900);
	CHECK(0 == (s.logic.status().activeAlarms & alarm_bit(Alarm::SpeedMissing)));
	s.run(200);
	CHECK(s.logic.status().activeAlarms & alarm_bit(Alarm::SpeedMissing));
	CHECK(s.logic.outputs().clutch[0]); // секциите продължават по TC
	s.tc.section[0] = false;
	s.tc.section[1] = false;
	s.run(10000);
	CHECK(SeqState::WaitLift == s.logic.status().seq);
	CHECK(Pause::NoSpeed == s.logic.status().pause);
	CHECK(!s.logic.outputs().lift);
	s.cmd(Command::Lift); // ръчно вдигане е позволено винаги
	CHECK(s.logic.outputs().lift);
	s.in.speedValid = true;
	s.step();
	CHECK(0 == (s.logic.status().activeAlarms & alarm_bit(Alarm::SpeedMissing)));

	Sim s2;
	s2.p.set(ParamId::AutoHydraulics, 0);
	s2.logic.set_params(s2.p);
	s2.in.speedValid = false;
	s2.cmd(Command::ToggleMode);
	s2.tc.connected = true;
	s2.run(5000);
	CHECK(0 == (s2.logic.status().activeAlarms & alarm_bit(Alarm::SpeedMissing)));
}

static void test_reverse_does_not_count()
{
	std::printf("reversing while waiting -> no distance, no lift\n");
	Sim s;
	auto_start_working(s);
	s.tc.section[0] = false;
	s.tc.section[1] = false;
	s.in.reverse = true;
	s.in.speedKmh = 6.0f;
	s.run(5000);
	CHECK(SeqState::WaitLift == s.logic.status().seq);
	CHECK(!s.logic.outputs().lift);
	CHECK(s.logic.status().liftInCm >= 249);
	CHECK(Pause::Stopped == s.logic.status().pause);
	CHECK(!s.logic.status().stoppedLong); // при заден ход не предупреждаваме
	s.in.reverse = false;
	s.in.speedKmh = 8.0f;
	CHECK(0 != s.run_until([&s]() { return s.logic.outputs().lift; }, 1500));
}

static void test_auto_hydraulics_off()
{
	std::printf("auto hydraulics OFF -> TC controls only clutches, never lifts or lowers\n");
	Sim s;
	s.p.set(ParamId::AutoHydraulics, 0);
	s.logic.set_params(s.p);
	auto_start_working(s);
	CHECK(!s.logic.status().autoHydraulics);
	s.tc.section[0] = false;
	s.tc.section[1] = false;
	s.run(10000);
	CHECK(!s.logic.outputs().lift);
	CHECK(!s.logic.outputs().clutch[0]);
	CHECK(SeqState::Idle == s.logic.status().seq);
	s.cmd(Command::Lift); // водачът вдига ръчно
	s.run(3100);
	s.tc.section[0] = true;
	s.run(10000);
	CHECK(!s.logic.outputs().lower); // не спуска сама
	CHECK(!s.logic.outputs().clutch[0]); // и не сее във въздуха
	s.cmd(Command::Lower);
	s.run(3500);
	CHECK(s.logic.outputs().clutch[0]);
}

static void test_short_headland_on_while_lifting()
{
	std::printf("TC switches on while lifting (short headland) -> WaitLower right after reaching the top\n");
	Sim s;
	auto_start_working(s);
	CHECK(0 != switch_off_and_time_lift(s));
	s.run(1000);
	s.tc.section[0] = true;
	s.step();
	CHECK(SeqState::Lifting == s.logic.status().seq);
	CHECK(0 != s.run_until([&s]() { return s.in.raised; }, 2500));
	s.run(300);
	CHECK(SeqState::Lowering == s.logic.status().seq);
	CHECK(s.logic.outputs().lower); // линията е близо – спуска веднага (закъсняло)
	CHECK(s.logic.status().lateLowering);
	CHECK(!s.everBothLiftLower);
}

static void test_manual_lower_during_wait_lower()
{
	std::printf("manual Lower in WaitLower -> lowers at once, cycle continues\n");
	Sim s;
	auto_start_working(s);
	CHECK(0 != switch_off_and_time_lift(s));
	s.run(3100);
	s.tc.section[0] = true;
	s.tc.section[1] = true;
	s.step();
	CHECK(SeqState::WaitLower == s.logic.status().seq);
	s.cmd(Command::Lower);
	CHECK(SeqState::Lowering == s.logic.status().seq);
	CHECK(s.logic.outputs().lower);
	s.run(3100);
	s.run(1500);
	CHECK(SeqState::Working == s.logic.status().seq);
	CHECK(s.logic.outputs().clutch[0]);
}

static void test_manual_lift_skips_wait()
{
	std::printf("manual Lift during WaitLift starts lifting at once, cycle continues\n");
	Sim s;
	auto_start_working(s);
	s.tc.section[0] = false;
	s.tc.section[1] = false;
	s.step();
	CHECK(SeqState::WaitLift == s.logic.status().seq);
	s.cmd(Command::Lift);
	CHECK(SeqState::Lifting == s.logic.status().seq);
	CHECK(s.logic.outputs().lift);
	s.run(3200);
	CHECK(SeqState::Turning == s.logic.status().seq);
}

static void test_manual_command_aborts_sequence()
{
	std::printf("other manual command aborts the automatic cycle\n");
	Sim s;
	auto_start_working(s);
	CHECK(0 != switch_off_and_time_lift(s));
	CHECK(SeqState::Lifting == s.logic.status().seq);
	s.cmd(Command::Stop);
	CHECK(SeqState::Idle == s.logic.status().seq);
	CHECK(!s.logic.outputs().lift);
	s.tc.section[0] = true;
	s.run(20000);
	CHECK(!s.logic.outputs().lower); // не спуска сама
}

static void test_learns_lowering_time()
{
	std::printf("lowering time is learned from the limit switch\n");
	Sim s;
	s.liftTravelMs = 2000;
	auto_start_working(s);
	CHECK(0 != switch_off_and_time_lift(s));
	s.run(2100);
	s.tc.section[0] = true;
	s.run(6000);
	const std::uint32_t learned = s.logic.status().lowerTimeMs;
	std::printf("  learned %u ms (sim 2000)\n", static_cast<unsigned>(learned));
	CHECK((learned >= 1980) && (learned <= 2060));
}

static void test_no_speed_section_timing_fallback()
{
	std::printf("no speed -> clutch by time: L - T_seed = 4500 ms after TC ON\n");
	Sim s;
	s.p.set(ParamId::AutoHydraulics, 0);
	s.logic.set_params(s.p);
	s.in.speedValid = false;
	s.cmd(Command::ToggleMode);
	s.tc.connected = true;
	s.tc.section[0] = true;
	const std::uint32_t after = s.run_until([&s]() { return s.logic.outputs().clutch[0]; }, 8000);
	std::printf("  clutch after %u ms\n", static_cast<unsigned>(after));
	CHECK((after >= 4480) && (after <= 4540));
}

static void test_tc_lost_switches_sections_off()
{
	std::printf("TC connection lost -> clutches off, no automatic lift\n");
	Sim s;
	auto_start_working(s);
	s.tc.connected = false;
	s.step();
	CHECK(!s.logic.outputs().clutch[0]);
	CHECK(SeqState::Idle == s.logic.status().seq);
	s.run(5000);
	CHECK(!s.logic.outputs().lift);
}

static void test_fan_low_alarm()
{
	std::printf("fan low alarm only while sowing, after grace time\n");
	Sim s;
	s.in.fanRpm = 0.0f;
	s.run(10000);
	CHECK(0 == (s.logic.status().activeAlarms & alarm_bit(Alarm::FanLow)));
	auto_start_working(s);
	s.run(4000);
	CHECK(0 == (s.logic.status().activeAlarms & alarm_bit(Alarm::FanLow)));
	s.run(1500);
	CHECK(s.logic.status().activeAlarms & alarm_bit(Alarm::FanLow));
	s.in.fanRpm = 3000.0f;
	s.step();
	CHECK(0 == (s.logic.status().activeAlarms & alarm_bit(Alarm::FanLow)));
}

static void test_hopper_alarm_and_ack()
{
	std::printf("hopper empty alarm with delay, ack hides it until it re-appears\n");
	Sim s;
	s.in.hopperEmpty = true;
	s.run(2900);
	CHECK(0 == (s.logic.status().activeAlarms & alarm_bit(Alarm::HopperEmpty)));
	s.run(200);
	CHECK(s.logic.status().unackedAlarms & alarm_bit(Alarm::HopperEmpty));
	s.cmd(Command::AckAlarms);
	CHECK(s.logic.status().activeAlarms & alarm_bit(Alarm::HopperEmpty)); // още е празен (DM1)
	CHECK(0 == (s.logic.status().unackedAlarms & alarm_bit(Alarm::HopperEmpty)));
	s.in.hopperEmpty = false;
	s.step();
	s.in.hopperEmpty = true;
	s.run(3200);
	CHECK(s.logic.status().unackedAlarms & alarm_bit(Alarm::HopperEmpty));
}

static void test_sensor_conflict_blocks_motion()
{
	std::printf("raised + lowered at the same time -> alarm, no lift/lower, no clutches\n");
	Sim s;
	s.in.raised = true;
	s.in.lowered = true;
	s.step();
	CHECK(s.logic.status().activeAlarms & alarm_bit(Alarm::LiftSensorsConflict));
	s.cmd(Command::Lower);
	CHECK(!s.logic.outputs().lower);
	s.cmd(Command::ToggleSection1);
	s.run(500);
	CHECK(!s.logic.outputs().clutch[0]);
}

int main()
{
	test_manual_lift_stops_at_limit();
	test_lift_timeout_raises_alarm();
	test_section_interlock();
	test_never_both_directions();
	test_wings_need_raised();
	test_auto_headland_cycle();
	test_lowering_scales_with_speed();
	test_lift_distance_scales_with_speed();
	test_stop_pauses_and_resumes();
	test_stop_does_not_interrupt_started_motion();
	test_speed_missing();
	test_reverse_does_not_count();
	test_auto_hydraulics_off();
	test_short_headland_on_while_lifting();
	test_manual_lower_during_wait_lower();
	test_manual_lift_skips_wait();
	test_manual_command_aborts_sequence();
	test_learns_lowering_time();
	test_no_speed_section_timing_fallback();
	test_tc_lost_switches_sections_off();
	test_fan_low_alarm();
	test_hopper_alarm_and_ack();
	test_sensor_conflict_blocks_motion();

	if (0 == failures)
	{
		std::printf("ALL TESTS PASSED\n");
		return EXIT_SUCCESS;
	}
	std::printf("%d CHECK(S) FAILED\n", failures);
	return EXIT_FAILURE;
}
