// ISOBUS контролер за пневматична сеялка – ESP32-S3 (ESP-IDF 5.x)
// Управляващата задача работи на 20 ms: входове -> логика -> изходи -> TC/VT/DM1.

#include "app_events.hpp"
#include "bench.hpp"
#include "io.hpp"
#include "isobus/isobus_app.hpp"
#include "isobus/speed_source.hpp"
#include "logic/seeder_logic.hpp"
#include "settings.hpp"
#include "ui/aux_functions.hpp"
#include "ui/direct_joystick.hpp"
#include "ui/texts.hpp"
#include "ui/vt_screen.hpp"

#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

namespace
{
	constexpr const char *TAG = "main";
	constexpr std::uint32_t CONTROL_PERIOD_MS = 20;
	constexpr std::uint32_t VT_REFRESH_MS = 100;
	constexpr std::uint32_t CAN_CHECK_MS = 1000;
	constexpr std::uint32_t STATUS_LOG_MS = 5000;
	constexpr int MAX_COMMANDS_PER_CYCLE = 2; ///< логиката приема до 2 команди на цикъл

	seeder::Params params;
	texts::Lang language = texts::Lang::Bg;

	std::uint32_t now_ms()
	{
		return static_cast<std::uint32_t>(esp_timer_get_time() / 1000);
	}

	bool needs_restart(seeder::ParamId id)
	{
		// Език (пулът), ширина/отместване и изпреварване на TC (описанието на машината към TC – DDOP)
		return (seeder::ParamId::Language == id) || (seeder::ParamId::WidthMm == id) || (seeder::ParamId::OffsetXMm == id) ||
		  (seeder::ParamId::TcLeadMs == id) || (seeder::ParamId::TcOffMs == id);
	}

	void control_task(void *)
	{
		seeder::SeederLogic logic(params);
		ui::VtScreen screen(language);
		ui::Sink &vt = isobus_app::vt_sink();
		direct_joystick::DirectJoystick directJoystick;
		bool directWasConnected = false;
		bool vtWasConnected = false;
		std::uint32_t lastVtRefreshMs = 0;
		std::uint32_t lastCanCheckMs = 0;
		std::uint32_t lastStatusLogMs = 0;
		seeder::SeqState lastSeq = seeder::SeqState::Idle;
		seeder::Pause lastPause = seeder::Pause::None;
		bool lastLateLowering = false;
		seeder::Outputs lastOutputs{};
		TickType_t wake = xTaskGetTickCount();

		// Записва нова стойност на параметър (от менюто или от бутон) и я подава на логиката
		auto apply_param = [&](seeder::ParamId id, std::int32_t value, std::uint32_t now) {
			const std::int32_t stored = params.set(id, value);
			settings::save(id, stored);
			logic.set_params(params);
			if (needs_restart(id))
			{
				screen.show_message(texts::get(language, texts::Id::AppliesAfterRestart), now);
			}
			ESP_LOGI(TAG, "Параметър %s = %ld", seeder::PARAM_DEFS[static_cast<std::size_t>(id)].nvsKey, static_cast<long>(stored));
		};

		while (true)
		{
			const std::uint32_t now = now_ms();
			seeder::Inputs inputs = io::read_inputs(now, params.get(seeder::ParamId::FanPulsesPerRev));
			const speed::Result speedNow = speed_source::read(now, params.get(seeder::ParamId::SpeedSource));
			inputs.speedKmh = speedNow.kmh;
			inputs.speedValid = speedNow.valid;
			inputs.reverse = speedNow.reverse;
			inputs.speedSource = speedNow.source;
			seeder::TcInput tcInput = isobus_app::tc().input();
			bench::apply(now, inputs, tcInput, logic.outputs()); // стенд-режим (само ако е включен от серийния порт)
			const bool joystickDirect = (1 == params.get(seeder::ParamId::JoystickMode)); // 0 = AUX-N, 1 = пряк
			int commands = 0;

			// TC превключи автоматичния контрол на секциите от своя екран
			const int tcRequest = isobus_app::tc().take_section_control_request();
			if (tcRequest >= 0)
			{
				const bool isAuto = (seeder::Mode::Auto == logic.status().mode);
				if ((1 == tcRequest) != isAuto)
				{
					logic.command(seeder::Command::ToggleMode);
					commands++;
				}
			}

			// Стенд-режим: команди от серийния порт
			const seeder::Command benchCommand = bench::poll();
			if (seeder::Command::None != benchCommand)
			{
				logic.command(benchCommand);
				commands++;
			}

			// Събития от терминала
			app_events::Event event;
			while ((commands < MAX_COMMANDS_PER_CYCLE) && app_events::receive(event))
			{
				if (app_events::Type::SoftKey == event.type)
				{
					const seeder::Command cmd = screen.on_soft_key(event.objectId, vt);
					if (seeder::Command::ToggleAutoHydraulics == cmd)
					{
						// Бутонът „АВТО ХИДРАВЛИКА“ сменя настройката (запазва се и след рестарт)
						apply_param(seeder::ParamId::AutoHydraulics, (0 != params.get(seeder::ParamId::AutoHydraulics)) ? 0 : 1, now);
					}
					else if (seeder::Command::None != cmd)
					{
						logic.command(cmd);
						commands++;
					}
				}
				else if (app_events::Type::JoystickState == event.type)
				{
					// Пряк режим: само ако е избран в настройките, иначе кадрите се игнорират
					if (joystickDirect)
					{
						joystick_protocol::State state;
						state.buttons = static_cast<std::uint16_t>(event.value & 0xFFFF);
						state.count = static_cast<std::uint8_t>((event.value >> 16) & 0xFF);
						directJoystick.on_state(now, state);
					}
				}
				else if ((app_events::Type::AuxFunction == event.type) && !joystickDirect)
				{
					// AUX-N бутон от джойстика: същата команда като бутона на екрана
					const seeder::Command cmd = aux_functions::on_event(event.objectId, static_cast<std::uint16_t>(event.value));
					if (seeder::Command::None != cmd)
					{
						logic.command(cmd);
						commands++;
					}
				}
				else if (app_events::Type::AuxAssignmentFailed == event.type)
				{
					screen.show_message(texts::get(language, texts::Id::AuxAssignmentFailed), now, 10000);
				}
				else if (app_events::Type::NumericChange == event.type)
				{
					const ui::ParamChange change = screen.on_numeric_change(event.objectId, event.value);
					if (change.valid)
					{
						apply_param(change.id, change.value, now);
					}
				}
			}

			// Пряк режим: команди при натискане на бутон (каквото не се побере, остава за следващия цикъл)
			if (!joystickDirect && directJoystick.connected())
			{
				directJoystick.reset();
			}
			if (commands < MAX_COMMANDS_PER_CYCLE)
			{
				seeder::Command joystickCommands[MAX_COMMANDS_PER_CYCLE];
				const int n = directJoystick.update(now, joystickCommands, MAX_COMMANDS_PER_CYCLE - commands);
				for (int i = 0; i < n; i++)
				{
					logic.command(joystickCommands[i]);
					commands++;
				}
			}
			if (directJoystick.connected() != directWasConnected)
			{
				directWasConnected = directJoystick.connected();
				if (directWasConnected)
				{
					ESP_LOGI(TAG, "Джойстик (пряк режим) свързан");
				}
				else
				{
					ESP_LOGW(TAG, "Джойстик (пряк режим) прекъснат");
				}
			}

			logic.update(now, inputs, tcInput);
			const seeder::Outputs &outputs = logic.outputs();
			const seeder::Status &status = logic.status();
			io::write_outputs(outputs);
			if (!(outputs == lastOutputs))
			{
				ESP_LOGI(TAG,
				         "Изходи: съединители=%d%d вдигане=%d спускане=%d крила=%d%d",
				         outputs.clutch[0] ? 1 : 0,
				         outputs.clutch[1] ? 1 : 0,
				         outputs.lift ? 1 : 0,
				         outputs.lower ? 1 : 0,
				         outputs.wingsIn ? 1 : 0,
				         outputs.wingsOut ? 1 : 0);
				lastOutputs = outputs;
			}

			isobus_app::tc().publish(outputs, status.mode);
			isobus_app::diagnostics().set_alarms(status.activeAlarms, (seeder::Mode::Auto == status.mode) && status.stoppedLong);

			// Лог на края на нивата (за проверка на стенд и на полето)
			if (status.seq != lastSeq)
			{
				ESP_LOGI(TAG,
				         "Цикъл: %s -> %s (%.1f km/h)",
				         seeder::seq_state_name(lastSeq),
				         seeder::seq_state_name(status.seq),
				         static_cast<double>(status.speedKmh));
				lastSeq = status.seq;
			}
			if (status.pause != lastPause)
			{
				static const char *const PAUSE_NAMES[] = { "няма", "спрян/назад", "няма скорост" };
				ESP_LOGI(TAG, "Пауза на автоматиката: %s", PAUSE_NAMES[static_cast<int>(status.pause)]);
				lastPause = status.pause;
			}
			if (status.lateLowering != lastLateLowering)
			{
				if (status.lateLowering)
				{
					ESP_LOGW(TAG, "Закъсняло спускане – увеличете изпреварването на TC (сега %ld ms)", static_cast<long>(params.get(seeder::ParamId::TcLeadMs)));
				}
				lastLateLowering = status.lateLowering;
			}

			const bool vtConnected = isobus_app::vt_connected();
			if (vtConnected && !vtWasConnected)
			{
				ESP_LOGI(TAG, "VT свързан");
				screen.on_connected();
			}
			vtWasConnected = vtConnected;
			if (vtConnected && ((now - lastVtRefreshMs) >= VT_REFRESH_MS))
			{
				lastVtRefreshMs = now;
				ui::ScreenInput screenInput;
				screenInput.nowMs = now;
				screenInput.status = status;
				screenInput.inputs = inputs;
				screenInput.outputs = outputs;
				screenInput.tc = tcInput;
				screenInput.params = params;
				screen.refresh(screenInput, vt);
			}

			if ((now - lastCanCheckMs) >= CAN_CHECK_MS)
			{
				lastCanCheckMs = now;
				isobus_app::check_can_bus();
				speed_source::log_diagnostics(now, speedNow);
			}

			// Кратък статус в лога (за стенд/поле): връзки, скорост, режим, цикъл, разстояния
			if ((now - lastStatusLogMs) >= (bench::active() ? 1000u : STATUS_LOG_MS))
			{
				lastStatusLogMs = now;
				ESP_LOGI(TAG,
				         "Статус: VT=%d TC=%d секции TC=%d%d скорост=%s %.1f km/h%s режим=%s авто-хидр=%d цикъл=%s вдигане след=%ld cm спускане след=%ld cm",
				         vtConnected ? 1 : 0,
				         tcInput.connected ? 1 : 0,
				         tcInput.section[0] ? 1 : 0,
				         tcInput.section[1] ? 1 : 0,
				         inputs.speedValid ? seeder::speed_source_name(inputs.speedSource) : "няма",
				         static_cast<double>(inputs.speedKmh),
				         inputs.reverse ? " назад" : "",
				         (seeder::Mode::Auto == status.mode) ? "АВТО" : "РЪЧЕН",
				         status.autoHydraulics ? 1 : 0,
				         seeder::seq_state_name(status.seq),
				         static_cast<long>(status.liftInCm),
				         static_cast<long>(status.lowerInCm));
				isobus_app::log_bus_diagnostics();
			}

			io::update_led(now, 0 != status.activeAlarms);
			vTaskDelayUntil(&wake, pdMS_TO_TICKS(CONTROL_PERIOD_MS));
		}
	}
} // namespace

extern "C" void app_main()
{
	// Изходите се изключват възможно най-рано
	io::init();

	esp_err_t err = nvs_flash_init();
	if ((ESP_ERR_NVS_NO_FREE_PAGES == err) || (ESP_ERR_NVS_NEW_VERSION_FOUND == err))
	{
		ESP_ERROR_CHECK(nvs_flash_erase());
		err = nvs_flash_init();
	}
	ESP_ERROR_CHECK(err);

	params = settings::load();
	language = (0 == params.get(seeder::ParamId::Language)) ? texts::Lang::Bg : texts::Lang::En;
	app_events::init();
	bench::init();

	const char *version = esp_app_get_description()->version;
	ESP_LOGI(TAG, "Сеялка ISOBUS, версия %s", version);

	if (!isobus_app::start(params, language, version))
	{
		ESP_LOGE(TAG, "ISOBUS не стартира – проверете CAN връзката. Логиката работи без терминал.");
	}

	xTaskCreatePinnedToCore(control_task, "control", 8192, nullptr, 10, nullptr, 1);
}
