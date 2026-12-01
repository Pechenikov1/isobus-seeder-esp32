// Тестове на VT екрана и текстовете (на компютър, без ESP-IDF и без терминал).
#include "ui/texts.hpp"
#include "ui/vt_screen.hpp"
#include "vt_ids.hpp"

#include <cstdio>
#include <map>
#include <vector>
#include <string>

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

	std::size_t utf8_length(const char *s)
	{
		std::size_t n = 0;
		for (; *s; s++)
		{
			if ((static_cast<unsigned char>(*s) & 0xC0) != 0x80)
			{
				n++;
			}
		}
		return n;
	}

	class FakeSink : public ui::Sink
	{
	public:
		bool change_string(std::uint16_t id, const std::string &v) override
		{
			strings[id] = v;
			sends++;
			return online;
		}
		bool change_number(std::uint16_t id, std::uint32_t v) override
		{
			numbers[id] = v;
			sends++;
			return online;
		}
		bool change_background(std::uint16_t id, std::uint8_t c) override
		{
			colours[id] = c;
			sends++;
			return online;
		}
		bool change_active_mask(std::uint16_t m) override
		{
			mask = m;
			sends++;
			return online;
		}
		bool change_fill_colour(std::uint16_t id, std::uint8_t c) override
		{
			fills[id] = c;
			sends++;
			return online;
		}
		bool change_line(std::uint16_t id, std::uint8_t c, std::uint8_t w) override
		{
			lines[id] = static_cast<std::uint16_t>((c << 8) | w);
			sends++;
			return online;
		}
		bool set_visible(std::uint16_t id, bool v) override
		{
			visible[id] = v;
			order.push_back(v ? id : static_cast<std::uint16_t>(0x8000 | id));
			sends++;
			return online;
		}
		bool move_child(std::uint16_t id, std::uint16_t parent, std::int16_t x, std::int16_t y) override
		{
			positions[id] = { parent, x, y };
			sends++;
			return online;
		}
		bool change_font_colour(std::uint16_t id, std::uint8_t colour, std::uint8_t size, std::uint8_t type) override
		{
			fontColours[id] = colour;
			fontSizes[id] = size;
			fontTypes[id] = type;
			sends++;
			return online;
		}
		std::map<std::uint16_t, std::uint8_t> fontColours;
		std::map<std::uint16_t, std::uint8_t> fontSizes;
		std::map<std::uint16_t, std::uint8_t> fontTypes;
		struct Position
		{
			std::uint16_t parent;
			std::int16_t x;
			std::int16_t y;
		};
		std::map<std::uint16_t, std::uint8_t> fills;
		std::map<std::uint16_t, bool> visible;
		std::map<std::uint16_t, std::uint16_t> lines;
		std::map<std::uint16_t, Position> positions;
		std::vector<std::uint16_t> order;
		std::map<std::uint16_t, std::string> strings;
		std::map<std::uint16_t, std::uint32_t> numbers;
		std::map<std::uint16_t, std::uint8_t> colours;
		std::uint16_t mask = 0;
		int sends = 0;
		bool online = true;
	};

	void test_text_lengths()
	{
		std::printf("text lengths\n");
		using texts::Id;
		struct Limit
		{
			Id first;
			Id last;
			std::size_t max;
		};
		const Limit limits[] = {
			{ Id::ModeAuto, Id::ModeManual, vt_ids::STR_MODE_LEN },
			{ Id::TcConnected, Id::TcNone, vt_ids::STR_TC_LEN },
			{ Id::PosRaised, Id::WingsUnfolding, vt_ids::STR_POSITION_LEN },
			{ Id::SeqManual, Id::SeqReady, vt_ids::STR_SEQUENCE_LEN },
			{ Id::Ok, Id::BlockedBoth, vt_ids::STR_HOPPER_LEN },
			{ Id::MoreAlarms, Id::MoreAlarms, vt_ids::STR_ALARM_MORE_LEN },
			{ Id::AppliesAfterRestart, Id::AuxAssignmentFailed, vt_ids::STR_MESSAGE_LEN },
			{ Id::SeqPausedStopped, Id::SeqSectionsOnly, vt_ids::STR_SEQUENCE_LEN },
			{ Id::SpeedNone, Id::SpeedNone, vt_ids::STR_SPEED_LEN },
			{ Id::StoppedLong, Id::LateLowering, vt_ids::STR_MESSAGE_LEN },
		};
		for (auto lang : { texts::Lang::Bg, texts::Lang::En })
		{
			for (const auto &l : limits)
			{
				for (int i = static_cast<int>(l.first); i <= static_cast<int>(l.last); i++)
				{
					const char *t = texts::get(lang, static_cast<Id>(i));
					if (utf8_length(t) > l.max)
					{
						std::printf("  too long (%zu > %zu): %s\n", utf8_length(t), l.max, t);
						failures++;
					}
				}
			}
			// секция: "ДЯСНА ИЗКЛ"
			for (auto name : { Id::Section1, Id::Section2 })
			{
				for (auto state : { Id::SectionOn, Id::SectionOff })
				{
					CHECK(utf8_length(texts::get(lang, name)) + 1 + utf8_length(texts::get(lang, state)) <= vt_ids::STR_SECTION1_LEN);
				}
			}
			for (int a = 0; a < static_cast<int>(seeder::Alarm::Count); a++)
			{
				const char *t = texts::alarm(lang, static_cast<seeder::Alarm>(a));
				CHECK(utf8_length(t) <= vt_ids::STR_ALARM_TEXT_LEN);
				CHECK(utf8_length(t) + 2 <= vt_ids::STR_MESSAGE_LEN);
			}
			// „СПУСКАНЕ СЛЕД 99.9м“ трябва да се побере
			for (auto prefix : { Id::SeqLiftIn, Id::SeqLowerIn })
			{
				CHECK(utf8_length(texts::get(lang, prefix)) + 5 + utf8_length(texts::get(lang, Id::Metre)) <= vt_ids::STR_SEQUENCE_LEN);
			}
			// „12.5 км/ч 65256“
			CHECK(5 + utf8_length(texts::get(lang, Id::KmH)) + 1 + 5 <= vt_ids::STR_SPEED_LEN);
			for (int r = 0; r <= static_cast<int>(seeder::Reject::SensorConflict); r++)
			{
				CHECK(utf8_length(texts::reject(lang, static_cast<seeder::Reject>(r))) <= vt_ids::STR_MESSAGE_LEN);
			}
		}
	}

	void test_encoding()
	{
		std::printf("encoding\n");
		const std::string a = texts::to_vt(texts::Lang::Bg, "АБВ аяЁё№", 12);
		CHECK(a.size() == 12);
		CHECK(static_cast<unsigned char>(a[0]) == 0xB0); // А
		CHECK(static_cast<unsigned char>(a[1]) == 0xB1); // Б
		CHECK(static_cast<unsigned char>(a[2]) == 0xB2); // В
		CHECK(a[3] == ' ');
		CHECK(static_cast<unsigned char>(a[4]) == 0xD0); // а
		CHECK(static_cast<unsigned char>(a[5]) == 0xEF); // я
		CHECK(static_cast<unsigned char>(a[6]) == 0xA1); // Ё
		CHECK(static_cast<unsigned char>(a[7]) == 0xF1); // ё
		CHECK(static_cast<unsigned char>(a[8]) == 0xF0); // №
		CHECK(a.substr(9) == "   ");
		CHECK(texts::to_vt(texts::Lang::En, "LONG TEXT", 4) == "LONG");
		CHECK(texts::to_vt(texts::Lang::Bg, "Ъ", 1) == std::string(1, static_cast<char>(0xCA)));
	}

	ui::ScreenInput base_input()
	{
		ui::ScreenInput in;
		in.nowMs = 10000;
		in.inputs.lowered = true;
		in.inputs.wingsOut = true;
		in.inputs.fanRpm = 3200.4f;
		return in;
	}

	void test_refresh_and_cache()
	{
		std::printf("refresh / cache\n");
		ui::VtScreen screen(texts::Lang::Bg);
		FakeSink sink;
		screen.on_connected();
		auto in = base_input();
		screen.refresh(in, sink);
		CHECK(sink.mask == vt_ids::MASK_MAIN);
		CHECK(sink.strings[vt_ids::STR_POSITION] == texts::to_vt(texts::Lang::Bg, "ДОЛУ", vt_ids::STR_POSITION_LEN));
		CHECK(sink.strings[vt_ids::STR_MODE] == texts::to_vt(texts::Lang::Bg, "РЪЧЕН", vt_ids::STR_MODE_LEN));
		CHECK(sink.numbers[vt_ids::NUM_FAN_RPM] == 3200);
		CHECK(sink.numbers[vt_ids::IN_OffsetXMm] == static_cast<std::uint32_t>(-1500 + 20000));
		CHECK(sink.numbers[vt_ids::IN_LiftDistanceCm] == 250);
		CHECK(sink.numbers[vt_ids::IN_AutoHydraulics] == 0);
		CHECK(sink.colours[vt_ids::STR_SECTION1] == ui::COLOUR_SILVER);

		const int before = sink.sends;
		screen.refresh(in, sink);
		CHECK(sink.sends == before); // нищо не е променено – нищо не се изпраща

		in.outputs.clutch[0] = true;
		screen.refresh(in, sink);
		CHECK(sink.colours[vt_ids::STR_SECTION1] == ui::COLOUR_LIME);
		CHECK(sink.strings[vt_ids::STR_SECTION1] == texts::to_vt(texts::Lang::Bg, "ЛЯВА ВКЛ", vt_ids::STR_SECTION1_LEN));
		CHECK(sink.sends == before + 3); // надпис + фон + цвят на апарата

		// след повторно свързване се изпраща всичко
		screen.on_connected();
		const int beforeReconnect = sink.sends;
		screen.refresh(in, sink);
		CHECK(sink.sends > beforeReconnect + 20);
	}

	void test_offline_retry()
	{
		std::printf("offline retry\n");
		ui::VtScreen screen(texts::Lang::En);
		FakeSink sink;
		sink.online = false;
		screen.on_connected();
		auto in = base_input();
		screen.refresh(in, sink);
		const int first = sink.sends;
		screen.refresh(in, sink);
		CHECK(sink.sends == 2 * first); // неуспешните се опитват отново
		sink.online = true;
		screen.refresh(in, sink);
		const int ok = sink.sends;
		screen.refresh(in, sink);
		CHECK(sink.sends == ok);
	}

	void test_keys_and_masks()
	{
		std::printf("keys / masks\n");
		ui::VtScreen screen(texts::Lang::Bg);
		FakeSink sink;
		screen.on_connected();
		auto in = base_input();
		screen.refresh(in, sink);
		CHECK(screen.on_soft_key(vt_ids::KEY_LIFT, sink) == seeder::Command::Lift);
		CHECK(screen.on_soft_key(vt_ids::KEY_STOP, sink) == seeder::Command::Stop);
		CHECK(screen.on_soft_key(vt_ids::KEY_SECTION2, sink) == seeder::Command::ToggleSection2);
		CHECK(screen.on_soft_key(vt_ids::KEY_SETTINGS, sink) == seeder::Command::None);
		CHECK(sink.mask == vt_ids::MASK_SETTINGS);
		screen.refresh(in, sink);
		CHECK(sink.mask == vt_ids::MASK_SETTINGS); // остава в настройките

		// аларма отваря алармения екран
		in.status.activeAlarms = seeder::alarm_bit(seeder::Alarm::HopperEmpty) | seeder::alarm_bit(seeder::Alarm::FanLow);
		in.status.unackedAlarms = in.status.activeAlarms;
		screen.refresh(in, sink);
		CHECK(sink.mask == vt_ids::MASK_ALARM);
		CHECK(sink.strings[vt_ids::STR_ALARM_TEXT] == texts::to_vt(texts::Lang::Bg, "Празен бункер", vt_ids::STR_ALARM_TEXT_LEN));
		CHECK(sink.strings[vt_ids::STR_ALARM_MORE] == texts::to_vt(texts::Lang::Bg, "+ още аларми", vt_ids::STR_ALARM_MORE_LEN));
		CHECK(screen.on_soft_key(vt_ids::KEY_ACK, sink) == seeder::Command::AckAlarms);
		in.status.unackedAlarms = 0;
		screen.refresh(in, sink);
		CHECK(sink.mask == vt_ids::MASK_SETTINGS); // връща се където е бил
		CHECK(sink.strings[vt_ids::STR_MESSAGE] == texts::to_vt(texts::Lang::Bg, "! Празен бункер", vt_ids::STR_MESSAGE_LEN));

		screen.on_soft_key(vt_ids::KEY_BACK, sink);
		CHECK(sink.mask == vt_ids::MASK_MAIN);
	}

	void test_alarm_levels()
	{
		std::printf("alarm levels\n");
		ui::VtScreen screen(texts::Lang::Bg);
		FakeSink sink;
		screen.on_connected();
		auto in = base_input();
		// всички аларми отварят един и същ екран „АЛАРМА“
		in.status.activeAlarms = seeder::alarm_bit(seeder::Alarm::FanLow);
		in.status.unackedAlarms = in.status.activeAlarms;
		screen.refresh(in, sink);
		CHECK(sink.mask == vt_ids::MASK_ALARM);
		// идва сериозна аларма – тя се изписва първа
		in.status.activeAlarms |= seeder::alarm_bit(seeder::Alarm::BlockedRight);
		in.status.unackedAlarms = in.status.activeAlarms;
		screen.refresh(in, sink);
		CHECK(sink.mask == vt_ids::MASK_ALARM);
		CHECK(sink.strings[vt_ids::STR_ALARM_TEXT] == texts::to_vt(texts::Lang::Bg, "Задръстен ботуш ДЯСНО", vt_ids::STR_ALARM_TEXT_LEN));
		CHECK(sink.strings[vt_ids::STR_ALARM_MORE] == texts::to_vt(texts::Lang::Bg, "+ още аларми", vt_ids::STR_ALARM_MORE_LEN));
		// сериозната е потвърдена, другата още не – екранът остава, с нейния текст
		in.status.unackedAlarms = seeder::alarm_bit(seeder::Alarm::FanLow);
		screen.refresh(in, sink);
		CHECK(sink.mask == vt_ids::MASK_ALARM);
		CHECK(sink.strings[vt_ids::STR_ALARM_TEXT] == texts::to_vt(texts::Lang::Bg, "Ниски обороти вентилатор", vt_ids::STR_ALARM_TEXT_LEN));
		// всяка аларма поотделно – един и същ екран
		for (auto a : { seeder::Alarm::LiftTimeout, seeder::Alarm::LowerTimeout, seeder::Alarm::WingsInTimeout, seeder::Alarm::WingsOutTimeout,
		                seeder::Alarm::BlockedLeft, seeder::Alarm::LiftSensorsConflict, seeder::Alarm::WingSensorsConflict })
		{
			in.status.unackedAlarms = seeder::alarm_bit(a);
			screen.refresh(in, sink);
			CHECK(sink.mask == vt_ids::MASK_ALARM);
		}
		in.status.unackedAlarms = seeder::alarm_bit(seeder::Alarm::HopperEmpty);
		screen.refresh(in, sink);
		CHECK(sink.mask == vt_ids::MASK_ALARM);
		in.status.unackedAlarms = 0;
		screen.refresh(in, sink);
		CHECK(sink.mask == vt_ids::MASK_MAIN);
	}

	void test_numeric_input()
	{
		std::printf("numeric input\n");
		ui::VtScreen screen(texts::Lang::Bg);
		FakeSink sink;
		auto change = screen.on_numeric_change(vt_ids::IN_OffsetXMm, 20000 - 2500);
		CHECK(change.valid);
		CHECK(change.id == seeder::ParamId::OffsetXMm);
		CHECK(change.value == -2500);
		change = screen.on_numeric_change(vt_ids::IN_WaitAMs, 1200);
		CHECK(change.valid && change.id == seeder::ParamId::WaitAMs && change.value == 1200);
		change = screen.on_numeric_change(vt_ids::NUM_FAN_RPM, 5);
		CHECK(!change.valid);

		// стойност извън границите се коригира и изпраща обратно
		screen.on_connected();
		seeder::Params params;
		change = screen.on_numeric_change(vt_ids::IN_LiftMaxMs, 500); // минимумът е 1000
		params.set(change.id, change.value);
		auto in = base_input();
		in.params = params;
		screen.refresh(in, sink);
		CHECK(sink.numbers[vt_ids::IN_LiftMaxMs] == 1000);
	}

	void test_graphics()
	{
		std::printf("graphics\n");
		ui::VtScreen screen(texts::Lang::Bg);
		FakeSink sink;
		screen.on_connected();
		auto in = base_input(); // долу, крилата разгънати, вентилатор 3200
		screen.refresh(in, sink);
		CHECK(sink.positions[vt_ids::GFX_MACHINE].parent == vt_ids::MASK_MAIN);
		CHECK(sink.positions[vt_ids::GFX_MACHINE].x == vt_ids::MACHINE_X);
		CHECK(sink.positions[vt_ids::GFX_MACHINE].y == vt_ids::MACHINE_Y_LOWERED);
		CHECK(sink.visible[vt_ids::GFX_WINGS_OUT] && !sink.visible[vt_ids::GFX_WINGS_IN] && !sink.visible[vt_ids::GFX_WINGS_MID]);
		CHECK(sink.fills[vt_ids::FILL_HOPPER] == vt_ids::COLOUR_HOPPER);
		CHECK(sink.lines[vt_ids::LINE_HOPPER] == ((ui::COLOUR_WHITE << 8) | 1));
		CHECK(!sink.visible[vt_ids::GFX_HOPPER_EMPTY]);
		CHECK(sink.visible[vt_ids::GFX_BOOTS] && sink.visible[vt_ids::GFX_BOOTS_WINGS_OUT] && sink.visible[vt_ids::GFX_BOOTS_WINGS_IN]);
		CHECK(sink.fills[vt_ids::FILL_FAN] == ui::COLOUR_LIME);
		CHECK(sink.fills[vt_ids::FILL_METER1] == ui::COLOUR_SILVER);

		// лявата секция работи, дясната е поискана, но блокирана
		in.status.mode = seeder::Mode::Manual;
		in.outputs.clutch[0] = true;
		in.status.manualSection[1] = true;
		screen.refresh(in, sink);
		CHECK(sink.fills[vt_ids::FILL_METER1] == ui::COLOUR_LIME);
		CHECK(sink.fills[vt_ids::FILL_METER2] == ui::COLOUR_YELLOW);

		// вдигната, крилата прибрани: първо се скрива старото, после се показва новото
		in.inputs.lowered = false;
		in.inputs.raised = true;
		in.inputs.wingsOut = false;
		in.inputs.wingsIn = true;
		sink.order.clear();
		screen.refresh(in, sink);
		CHECK(sink.positions[vt_ids::GFX_MACHINE].y == vt_ids::MACHINE_Y_RAISED);
		CHECK(sink.visible[vt_ids::GFX_WINGS_IN] && !sink.visible[vt_ids::GFX_WINGS_OUT]);
		CHECK(!sink.visible[vt_ids::GFX_BOOTS] && !sink.visible[vt_ids::GFX_BOOTS_WINGS_OUT] && !sink.visible[vt_ids::GFX_BOOTS_WINGS_IN]);
		bool wingsInShownAfterHide = false;
		for (std::size_t k = 0; k < sink.order.size(); k++)
		{
			if (sink.order[k] == vt_ids::GFX_WINGS_IN)
			{
				wingsInShownAfterHide = (k > 0) && (sink.order[k - 1] == (0x8000 | vt_ids::GFX_WINGS_OUT));
			}
		}
		CHECK(wingsInShownAfterHide);

		// крилата между двата датчика и машината по средата
		in.inputs.wingsIn = false;
		in.inputs.raised = false;
		screen.refresh(in, sink);
		CHECK(sink.visible[vt_ids::GFX_WINGS_MID] && !sink.visible[vt_ids::GFX_WINGS_IN]);
		CHECK(sink.positions[vt_ids::GFX_MACHINE].y == vt_ids::MACHINE_Y_MIDDLE);
		CHECK(sink.visible[vt_ids::GFX_BOOTS]); // не е вдигната докрай – ботушите се виждат

		// датчикът за празен бункер е активен, но алармата още изчаква – графиката не се сменя
		in.inputs.hopperEmpty = true;
		in.inputs.fanRpm = 0.0f;
		screen.refresh(in, sink);
		CHECK(sink.fills[vt_ids::FILL_HOPPER] == vt_ids::COLOUR_HOPPER);
		CHECK(!sink.visible[vt_ids::GFX_HOPPER_EMPTY]);
		CHECK(sink.fills[vt_ids::FILL_FAN] == ui::COLOUR_SILVER);

		// алармата за празен бункер: тъмен бункер, червен дебел контур, надпис „ПРАЗЕН“
		in.status.activeAlarms = seeder::alarm_bit(seeder::Alarm::HopperEmpty);
		screen.refresh(in, sink);
		CHECK(sink.fills[vt_ids::FILL_HOPPER] == ui::COLOUR_BLACK);
		CHECK(sink.lines[vt_ids::LINE_HOPPER] == ((ui::COLOUR_RED << 8) | 3));
		CHECK(sink.visible[vt_ids::GFX_HOPPER_EMPTY]);
		CHECK(sink.strings[vt_ids::STR_HOPPER] == texts::to_vt(texts::Lang::Bg, "ПРАЗЕН!", vt_ids::STR_HOPPER_LEN));

		in.status.activeAlarms |= seeder::alarm_bit(seeder::Alarm::FanLow);
		screen.refresh(in, sink);
		CHECK(sink.fills[vt_ids::FILL_FAN] == ui::COLOUR_RED);

		// без промяна – нищо не се изпраща
		const int before = sink.sends;
		screen.refresh(in, sink);
		CHECK(sink.sends == before);
	}

	void test_reject_message()
	{
		std::printf("reject message\n");
		ui::VtScreen screen(texts::Lang::En);
		FakeSink sink;
		screen.on_connected();
		auto in = base_input();
		in.status.lastReject = seeder::Reject::NotLowered;
		in.status.lastRejectMs = in.nowMs - 100;
		screen.refresh(in, sink);
		CHECK(sink.strings[vt_ids::STR_MESSAGE] == texts::to_vt(texts::Lang::En, "Sections: seeder is not lowered", vt_ids::STR_MESSAGE_LEN));
		in.nowMs += 5000;
		screen.refresh(in, sink);
		CHECK(sink.strings[vt_ids::STR_MESSAGE] == std::string(vt_ids::STR_MESSAGE_LEN, ' '));
	}
	void test_headland_screen()
	{
		std::printf("headland: speed, distances, pause, auto hydraulics key, settings pages\n");
		const auto L = texts::Lang::Bg;
		ui::VtScreen screen(L);
		FakeSink sink;
		screen.on_connected();
		auto in = base_input();
		screen.refresh(in, sink);
		CHECK(sink.strings[vt_ids::STR_SPEED] == texts::to_vt(L, "--- км/ч", vt_ids::STR_SPEED_LEN));
		CHECK(sink.colours[vt_ids::KEY_AUTOHYD] == ui::COLOUR_GREY);
		CHECK(sink.fontColours[vt_ids::FONT_KEY_AUTOHYD] == ui::COLOUR_WHITE);
		CHECK(sink.fontSizes[vt_ids::FONT_KEY_AUTOHYD] == vt_ids::FONT_SIZE_KEY);
		CHECK(sink.fontTypes[vt_ids::FONT_KEY_AUTOHYD] == 5); // кирилица

		in.status.mode = seeder::Mode::Auto;
		in.status.autoHydraulics = true;
		in.status.speedValid = true;
		in.status.speedKmh = 8.46f;
		in.status.speedSource = seeder::SpeedSource::Mss;
		in.status.seq = seeder::SeqState::WaitLift;
		in.status.liftInCm = 183;
		screen.refresh(in, sink);
		CHECK(sink.strings[vt_ids::STR_SPEED] == texts::to_vt(L, "8.5 км/ч MSS", vt_ids::STR_SPEED_LEN));
		CHECK(sink.colours[vt_ids::KEY_AUTOHYD] == ui::COLOUR_LIME);
		CHECK(sink.fontColours[vt_ids::FONT_KEY_AUTOHYD] == ui::COLOUR_BLACK); // черен надпис върху светлия фон
		CHECK(sink.strings[vt_ids::STR_SEQUENCE] == texts::to_vt(L, "ВДИГАНЕ СЛЕД 1.8м", vt_ids::STR_SEQUENCE_LEN));

		in.status.liftInCm = 0; // разстоянието е изминато, чака Таймер А
		screen.refresh(in, sink);
		CHECK(sink.strings[vt_ids::STR_SEQUENCE] == texts::to_vt(L, "ИЗЧАКВАНЕ А", vt_ids::STR_SEQUENCE_LEN));

		in.status.seq = seeder::SeqState::WaitLower;
		in.status.lowerInCm = 1234;
		screen.refresh(in, sink);
		CHECK(sink.strings[vt_ids::STR_SEQUENCE] == texts::to_vt(L, "СПУСКАНЕ СЛЕД 12.3м", vt_ids::STR_SEQUENCE_LEN));

		in.status.pause = seeder::Pause::Stopped;
		screen.refresh(in, sink);
		CHECK(sink.strings[vt_ids::STR_SEQUENCE] == texts::to_vt(L, "ПАУЗА: СПРЯН", vt_ids::STR_SEQUENCE_LEN));
		CHECK(sink.strings[vt_ids::STR_MESSAGE] == std::string(vt_ids::STR_MESSAGE_LEN, ' '));
		in.status.stoppedLong = true;
		screen.refresh(in, sink);
		CHECK(sink.strings[vt_ids::STR_MESSAGE] == texts::to_vt(L, "Тракторът е спрян - автоматиката чака", vt_ids::STR_MESSAGE_LEN));
		CHECK(sink.mask == vt_ids::MASK_MAIN); // не е аларма

		in.status.pause = seeder::Pause::NoSpeed;
		in.status.stoppedLong = false;
		in.status.speedValid = false;
		screen.refresh(in, sink);
		CHECK(sink.strings[vt_ids::STR_SEQUENCE] == texts::to_vt(L, "НЯМА СКОРОСТ", vt_ids::STR_SEQUENCE_LEN));
		CHECK(sink.strings[vt_ids::STR_SPEED] == texts::to_vt(L, "--- км/ч", vt_ids::STR_SPEED_LEN));

		in.status.autoHydraulics = false;
		screen.refresh(in, sink);
		CHECK(sink.strings[vt_ids::STR_SEQUENCE] == texts::to_vt(L, "САМО СЕКЦИИ", vt_ids::STR_SEQUENCE_LEN));
		CHECK(sink.colours[vt_ids::KEY_AUTOHYD] == ui::COLOUR_GREY);
		CHECK(sink.fontColours[vt_ids::FONT_KEY_AUTOHYD] == ui::COLOUR_WHITE);

		// бутонът и отметката
		CHECK(screen.on_soft_key(vt_ids::KEY_AUTOHYD, sink) == seeder::Command::ToggleAutoHydraulics);
		auto change = screen.on_numeric_change(vt_ids::IN_AutoHydraulics, 1);
		CHECK(change.valid && (change.id == seeder::ParamId::AutoHydraulics) && (change.value == 1));
		change = screen.on_numeric_change(vt_ids::IN_LiftDistanceCm, 300);
		CHECK(change.valid && (change.id == seeder::ParamId::LiftDistanceCm) && (change.value == 300));

		// страници на настройките
		screen.on_soft_key(vt_ids::KEY_SETTINGS, sink);
		CHECK(sink.mask == vt_ids::MASK_SETTINGS);
		screen.on_soft_key(vt_ids::KEY_PAGE2, sink);
		CHECK(sink.mask == vt_ids::MASK_SETTINGS2);
		in.status.mode = seeder::Mode::Manual;
		screen.refresh(in, sink);
		CHECK(sink.mask == vt_ids::MASK_SETTINGS2);
		screen.on_soft_key(vt_ids::KEY_PAGE1, sink);
		CHECK(sink.mask == vt_ids::MASK_SETTINGS);
		screen.on_soft_key(vt_ids::KEY_PAGE2, sink);
		screen.on_soft_key(vt_ids::KEY_BACK, sink);
		CHECK(sink.mask == vt_ids::MASK_MAIN);
	}
} // namespace

int main()
{
	test_text_lengths();
	test_encoding();
	test_refresh_and_cache();
	test_offline_retry();
	test_keys_and_masks();
	test_alarm_levels();
	test_numeric_input();
	test_graphics();
	test_reject_message();
	test_headland_screen();
	if (0 == failures)
	{
		std::printf("ALL UI TESTS PASSED\n");
		return 0;
	}
	std::printf("%d FAILURE(S)\n", failures);
	return 1;
}
