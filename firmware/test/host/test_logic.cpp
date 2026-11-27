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
struct Sim
{
	Params p;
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
	s.run(500);
	CHECK(SeqState::Working == s.logic.status().seq);
	CHECK(s.logic.outputs().clutch[0]);
	CHECK(s.logic.outputs().clutch[1]);
}

static void test_auto_headland_cycle()
{
	std::printf("auto headland: WaitA -> Lifting -> Turning -> Lowering -> Ready -> Working\n");
	Sim s;
	auto_start_working(s);

	s.tc.section[0] = false; // едната секция – НЕ се вдига
	s.run(2000);
	CHECK(SeqState::Working == s.logic.status().seq);
	CHECK(!s.logic.outputs().clutch[0]);
	CHECK(s.logic.outputs().clutch[1]);

	s.tc.section[1] = false; // и двете -> WaitA
	s.step();
	CHECK(SeqState::WaitA == s.logic.status().seq);
	CHECK(!s.logic.outputs().clutch[1]);
	s.run(400);
	CHECK(SeqState::WaitA == s.logic.status().seq);
	CHECK(!s.logic.outputs().lift);
	s.run(200);
	CHECK(SeqState::Lifting == s.logic.status().seq);
	CHECK(s.logic.outputs().lift);
	s.run(3100);
	CHECK(SeqState::Turning == s.logic.status().seq);
	CHECK(!s.logic.outputs().lift);
	s.run(7500);
	CHECK(SeqState::Turning == s.logic.status().seq);
	s.run(600);
	CHECK(SeqState::Lowering == s.logic.status().seq);
	CHECK(s.logic.outputs().lower);
	s.run(3100);
	CHECK(SeqState::Ready == s.logic.status().seq);
	CHECK(!s.logic.outputs().clutch[0]);
	s.tc.section[0] = true;
	s.tc.section[1] = true;
	s.step();
	CHECK(SeqState::Working == s.logic.status().seq);
	s.run(400);
	CHECK(s.logic.outputs().clutch[0]);
	CHECK(!s.everBothLiftLower);
}

static void test_tc_on_during_turning_lowers_immediately()
{
	std::printf("TC switches on during turning -> lower immediately\n");
	Sim s;
	auto_start_working(s);
	s.tc.section[0] = false;
	s.tc.section[1] = false;
	s.run(600);
	s.run(3200);
	CHECK(SeqState::Turning == s.logic.status().seq);
	s.run(1000);
	s.tc.section[0] = true;
	s.step();
	CHECK(SeqState::Lowering == s.logic.status().seq);
	CHECK(s.logic.outputs().lower);
}

static void test_manual_lift_skips_wait_a()
{
	std::printf("manual Lift during WaitA starts lifting at once, cycle continues\n");
	Sim s;
	auto_start_working(s);
	s.tc.section[0] = false;
	s.tc.section[1] = false;
	s.step();
	CHECK(SeqState::WaitA == s.logic.status().seq);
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
	s.tc.section[0] = false;
	s.tc.section[1] = false;
	s.run(600);
	CHECK(SeqState::Lifting == s.logic.status().seq);
	s.cmd(Command::Stop);
	CHECK(SeqState::Idle == s.logic.status().seq);
	CHECK(!s.logic.outputs().lift);
	s.run(20000);
	CHECK(!s.logic.outputs().lower); // не спуска сама
}

static void test_tc_on_while_lifting()
{
	std::printf("TC switches on while lifting -> lower right after reaching the top\n");
	Sim s;
	auto_start_working(s);
	s.tc.section[0] = false;
	s.tc.section[1] = false;
	s.run(600);
	CHECK(SeqState::Lifting == s.logic.status().seq);
	s.run(1000);
	s.tc.section[0] = true;
	s.run(2200);
	CHECK(SeqState::Lowering == s.logic.status().seq);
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
	test_tc_on_during_turning_lowers_immediately();
	test_manual_lift_skips_wait_a();
	test_manual_command_aborts_sequence();
	test_tc_on_while_lifting();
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
