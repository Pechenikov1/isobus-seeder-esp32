#include "seeder_logic.hpp"

namespace seeder
{
	namespace
	{
		bool elapsed(std::uint32_t nowMs, std::uint32_t sinceMs, std::uint32_t durationMs)
		{
			return static_cast<std::uint32_t>(nowMs - sinceMs) >= durationMs;
		}
	} // namespace

	void SeederLogic::command(Command cmd)
	{
		if (Command::None == pendingCommand)
		{
			pendingCommand = cmd;
		}
		else
		{
			pendingCommand2 = cmd;
		}
	}

	void SeederLogic::update(std::uint32_t nowMs, const Inputs &input, const TcInput &tc)
	{
		in = input;
		nowCached = nowMs;
		st.tcConnected = tc.connected;
		st.fanRpm = in.fanRpm;
		st.speedKmh = in.speedValid ? in.speedKmh : 0.0f;
		st.speedValid = in.speedValid;
		st.speedSource = in.speedValid ? in.speedSource : SpeedSource::None;
		st.autoHydraulics = (0 != params.get(ParamId::AutoHydraulics));
		st.lowerTimeMs = learnedLowerTimeMs;
		update_speed(nowMs);

		// Защита: противоречиви крайни изключватели
		set_alarm(Alarm::LiftSensorsConflict, in.raised && in.lowered);
		set_alarm(Alarm::WingSensorsConflict, in.wingsIn && in.wingsOut);

		// Следим кога сеялката е стъпила долу (за закъснение Y)
		if (in.lowered && !loweredPrev)
		{
			loweredSinceMs = nowMs;
		}
		loweredPrev = in.lowered;

		// Командите на водача имат приоритет
		if (Command::None != pendingCommand)
		{
			const Command c1 = pendingCommand;
			const Command c2 = pendingCommand2;
			pendingCommand = Command::None;
			pendingCommand2 = Command::None;
			handle_command(c1, nowMs);
			if (Command::None != c2)
			{
				handle_command(c2, nowMs);
			}
		}

		update_motion(nowMs);
		update_section_lead(nowMs, tc);

		st.liftInCm = -1;
		st.lowerInCm = -1;
		if (Mode::Auto == st.mode)
		{
			update_sequence(nowMs, tc);
		}
		update_pause(nowMs, (Mode::Auto == st.mode) && ((SeqState::WaitLift == st.seq) || (SeqState::WaitLower == st.seq)));
		motionFinishedOk = false;
		motionFinishedFault = false;

		update_clutches(nowMs, tc);
		update_alarms(nowMs);

		// Хидравлични изходи
		out.lift = (Motion::Lift == activeMotion);
		out.lower = (Motion::Lower == activeMotion);
		out.wingsIn = (Motion::WingsIn == activeMotion);
		out.wingsOut = (Motion::WingsOut == activeMotion);
		st.motion = activeMotion;
	}

	void SeederLogic::handle_command(Command cmd, std::uint32_t nowMs)
	{
		switch (cmd)
		{
			case Command::Lift:
			{
				if ((Mode::Auto == st.mode) && (SeqState::WaitLift == st.seq))
				{
					// 3.3: ръчно „Вдигане“ по време на изчакването – прескачаме таймера и разстоянието, цикълът продължава
					st.seq = SeqState::Lifting;
					request_motion(Motion::Lift, nowMs);
				}
				else
				{
					abort_sequence();
					request_motion(Motion::Lift, nowMs);
				}
			}
			break;

			case Command::Lower:
			{
				if ((Mode::Auto == st.mode) && ((SeqState::Turning == st.seq) || (SeqState::WaitLower == st.seq)))
				{
					// Водачът спуска по-рано по време на обръщането – това е следващата стъпка на цикъла
					st.seq = SeqState::Lowering;
					request_motion(Motion::Lower, nowMs);
				}
				else
				{
					abort_sequence();
					request_motion(Motion::Lower, nowMs);
				}
			}
			break;

			case Command::WingsIn:
			case Command::WingsOut:
			{
				abort_sequence();
				if ((0 != params.get(ParamId::WingsNeedRaised)) && !in.raised)
				{
					reject(Reject::WingsNeedRaised, nowMs);
				}
				else
				{
					request_motion((Command::WingsIn == cmd) ? Motion::WingsIn : Motion::WingsOut, nowMs);
				}
			}
			break;

			case Command::Stop:
			{
				abort_sequence();
				stop_motion();
			}
			break;

			case Command::ToggleSection1:
			case Command::ToggleSection2:
			{
				const int idx = (Command::ToggleSection1 == cmd) ? 0 : 1;
				if (Mode::Manual != st.mode)
				{
					reject(Reject::ManualOnlyInManualMode, nowMs);
				}
				else if (st.manualSection[idx])
				{
					st.manualSection[idx] = false; // изключване е позволено винаги
				}
				else if (!in.lowered)
				{
					reject(Reject::NotLowered, nowMs);
				}
				else
				{
					st.manualSection[idx] = true;
				}
			}
			break;

			case Command::ToggleMode:
			{
				if (Mode::Manual == st.mode)
				{
					st.mode = Mode::Auto;
					st.seq = SeqState::Idle;
				}
				else
				{
					// Към ръчен режим: секциите остават както са в момента
					st.manualSection[0] = out.clutch[0];
					st.manualSection[1] = out.clutch[1];
					abort_sequence();
					st.mode = Mode::Manual;
				}
			}
			break;

			case Command::AckAlarms:
			{
				ackedAlarms |= st.activeAlarms;
				latchedAlarms = 0; // таймаутите се изчистват с потвърждение
			}
			break;

			case Command::ToggleAutoHydraulics: // настройка – обработва се извън логиката
			case Command::None:
			default:
				break;
		}
	}

	void SeederLogic::abort_sequence()
	{
		st.seq = SeqState::Idle;
	}

	bool SeederLogic::motion_target_reached(Motion m) const
	{
		switch (m)
		{
			case Motion::Lift:
				return in.raised;
			case Motion::Lower:
				return in.lowered;
			case Motion::WingsIn:
				return in.wingsIn;
			case Motion::WingsOut:
				return in.wingsOut;
			case Motion::None:
			default:
				return true;
		}
	}

	bool SeederLogic::motion_blocked_by_sensors(Motion m) const
	{
		if ((Motion::Lift == m) || (Motion::Lower == m))
		{
			return in.raised && in.lowered;
		}
		if ((Motion::WingsIn == m) || (Motion::WingsOut == m))
		{
			return in.wingsIn && in.wingsOut;
		}
		return false;
	}

	std::uint32_t SeederLogic::motion_timeout(Motion m) const
	{
		switch (m)
		{
			case Motion::Lift:
				return params.ms(ParamId::LiftMaxMs);
			case Motion::Lower:
				return params.ms(ParamId::LowerMaxMs);
			case Motion::WingsIn:
			case Motion::WingsOut:
				return params.ms(ParamId::WingsMaxMs);
			case Motion::None:
			default:
				return 0;
		}
	}

	Alarm SeederLogic::motion_alarm(Motion m) const
	{
		switch (m)
		{
			case Motion::Lift:
				return Alarm::LiftTimeout;
			case Motion::Lower:
				return Alarm::LowerTimeout;
			case Motion::WingsIn:
				return Alarm::WingsInTimeout;
			case Motion::WingsOut:
			default:
				return Alarm::WingsOutTimeout;
		}
	}

	void SeederLogic::request_motion(Motion m, std::uint32_t nowMs)
	{
		if (Motion::None == m)
		{
			stop_motion();
			return;
		}
		if (m == activeMotion)
		{
			return; // вече се изпълнява
		}
		if (motion_blocked_by_sensors(m))
		{
			stop_motion();
			reject(Reject::SensorConflict, nowMs);
			motionFinishedFault = true;
			return;
		}
		if (motion_target_reached(m))
		{
			// Крайният изключвач вече е активен – няма какво да движим
			stop_motion();
			if (st.seq == SeqState::Idle)
			{
				reject(Reject::AlreadyThere, nowMs);
			}
			motionFinishedOk = true;
			return;
		}

		const bool wasMoving = (Motion::None != activeMotion);
		stop_motion();
		if (wasMoving)
		{
			// Пауза, за да не са отворени два хидравлични клапана едновременно
			queuedMotion = m;
			queuedMotionAtMs = nowMs + REVERSE_DEAD_TIME_MS;
		}
		else
		{
			activeMotion = m;
			motionStartMs = nowMs;
		}
	}

	void SeederLogic::stop_motion()
	{
		activeMotion = Motion::None;
		queuedMotion = Motion::None;
	}

	void SeederLogic::update_motion(std::uint32_t nowMs)
	{
		if ((Motion::None != queuedMotion) && (static_cast<std::int32_t>(nowMs - queuedMotionAtMs) >= 0))
		{
			const Motion m = queuedMotion;
			queuedMotion = Motion::None;
			activeMotion = m;
			motionStartMs = nowMs;
		}

		if (Motion::None == activeMotion)
		{
			return;
		}

		if (motion_blocked_by_sensors(activeMotion))
		{
			// Противоречиви изключватели по време на движение – спираме веднага
			stop_motion();
			motionFinishedFault = true;
			return;
		}

		if (motion_target_reached(activeMotion))
		{
			if (Motion::Lower == activeMotion)
			{
				// Учим колко трае спускането – ползва се за спускане Y преди линията
				std::uint32_t duration = nowMs - motionStartMs;
				duration = (duration < 200u) ? 200u : ((duration > 20000u) ? 20000u : duration);
				learnedLowerTimeMs = duration;
			}
			stop_motion();
			motionFinishedOk = true;
		}
		else if (elapsed(nowMs, motionStartMs, motion_timeout(activeMotion)))
		{
			// Таймерът за сигурност изтече без краен изключвач → хидравлична грешка
			latchedAlarms |= alarm_bit(motion_alarm(activeMotion));
			ackedAlarms &= ~alarm_bit(motion_alarm(activeMotion));
			stop_motion();
			motionFinishedFault = true;
		}
	}

	bool SeederLogic::moving_forward() const
	{
		const float stopKmh = static_cast<float>(params.get(ParamId::StopSpeedKmh10)) / 10.0f;
		return in.speedValid && !in.reverse && (in.speedKmh >= stopKmh);
	}

	float SeederLogic::cm_per_ms() const
	{
		// km/h -> cm/ms: 1 km/h = 100000 cm / 3600000 ms = 1/36 cm/ms
		return moving_forward() ? (in.speedKmh / 36.0f) : 0.0f;
	}

	void SeederLogic::update_speed(std::uint32_t nowMs)
	{
		if (firstUpdate)
		{
			firstUpdate = false;
			lastUpdateMs = nowMs;
			return;
		}
		std::uint32_t dt = nowMs - lastUpdateMs;
		lastUpdateMs = nowMs;
		if (dt > 500u)
		{
			dt = 500u; // прекъсване на цикъла – не броим скок в разстоянието
		}
		odometerCm += static_cast<double>(cm_per_ms()) * dt; // само напред и над прага за „спрян“
	}

	void SeederLogic::update_section_lead(std::uint32_t nowMs, const TcInput &tc)
	{
		const std::uint32_t leadMs = params.ms(ParamId::TcLeadMs);
		const std::uint32_t seedMs = params.ms(ParamId::SeedTravelMs);
		for (int i = 0; i < 2; i++)
		{
			SectionLead &l = lead[i];
			const bool on = (Mode::Auto == st.mode) && tc.connected && tc.section[i];
			if (on && !l.tcPrev)
			{
				// Ранното „ВКЛ“: линията е на L ms напред. При движение я превръщаме в разстояние.
				l.pending = true;
				l.requestMs = nowMs;
				l.distanceBased = moving_forward();
				l.lineOdoCm = odometerCm + static_cast<double>(cm_per_ms()) * leadMs;
			}
			if (!on)
			{
				l.pending = false; // изключване – веднага (изпреварването при изключване е в DDI 206)
			}
			l.tcPrev = on;

			if (l.pending)
			{
				bool ready;
				if (l.distanceBased && in.speedValid)
				{
					// съединителят тръгва, когато до линията остава пътят на семето за T_семе
					const double remaining = l.lineOdoCm - odometerCm;
					ready = remaining <= static_cast<double>(cm_per_ms()) * seedMs;
				}
				else
				{
					// без скорост – по време
					ready = elapsed(nowMs, l.requestMs, (leadMs > seedMs) ? (leadMs - seedMs) : 0u);
				}
				if (ready)
				{
					l.pending = false;
				}
			}
		}
	}

	float SeederLogic::distance_to_line_cm(std::uint32_t nowMs) const
	{
		float best = -1.0f;
		for (const SectionLead &l : lead)
		{
			if (!l.tcPrev)
			{
				continue;
			}
			float remaining;
			if (!l.pending)
			{
				remaining = 0.0f; // вече е време за семето – линията е тук
			}
			else if (l.distanceBased)
			{
				remaining = static_cast<float>(l.lineOdoCm - odometerCm);
			}
			else
			{
				const std::uint32_t leadMs = params.ms(ParamId::TcLeadMs);
				const std::uint32_t passed = nowMs - l.requestMs;
				remaining = (passed >= leadMs) ? 0.0f : cm_per_ms() * static_cast<float>(leadMs - passed);
			}
			if (remaining < 0.0f)
			{
				remaining = 0.0f;
			}
			if ((best < 0.0f) || (remaining < best))
			{
				best = remaining;
			}
		}
		return best;
	}

	void SeederLogic::update_pause(std::uint32_t nowMs, bool waiting)
	{
		Pause reason = Pause::None;
		if (waiting && !moving_forward())
		{
			reason = in.speedValid ? Pause::Stopped : Pause::NoSpeed;
		}
		if ((Pause::None != reason) && (Pause::None == st.pause))
		{
			pauseSinceMs = nowMs;
		}
		st.pause = reason;
		const bool reallyStopped = (Pause::Stopped == reason) && !in.reverse;
		st.stoppedLong = reallyStopped && elapsed(nowMs, pauseSinceMs, static_cast<std::uint32_t>(params.get(ParamId::StopWarnS)) * 1000u);
	}

	void SeederLogic::update_sequence(std::uint32_t nowMs, const TcInput &tc)
	{
		const bool anyOn = tc.connected && (tc.section[0] || tc.section[1]);
		const bool allOff = tc.connected && !tc.section[0] && !tc.section[1];
		const bool idleHydraulics = (Motion::None == activeMotion) && (Motion::None == queuedMotion);

		if (!tc.connected)
		{
			// Без TC няма автоматика. Започнато движение довършва до крайния изключвач.
			st.seq = SeqState::Idle;
			return;
		}

		if (!st.autoHydraulics)
		{
			// Автохидравликата е изключена: TC управлява само съединителите (само при спусната сеялка)
			st.seq = (in.lowered && anyOn) ? SeqState::Working : SeqState::Idle;
			return;
		}

		switch (st.seq)
		{
			case SeqState::Idle:
			{
				if (in.lowered && anyOn && idleHydraulics)
				{
					st.seq = SeqState::Working;
				}
			}
			break;

			case SeqState::Working:
			{
				if (allOff)
				{
					st.seq = SeqState::WaitLift;
					seqTimerStartMs = nowMs;
					liftStartOdoCm = odometerCm;
				}
				else if (!in.lowered)
				{
					st.seq = SeqState::Idle; // вдигната отвън – автоматиката се рестартира
				}
			}
			break;

			case SeqState::WaitLift:
			{
				const float travelled = static_cast<float>(odometerCm - liftStartOdoCm);
				const float needed = static_cast<float>(params.get(ParamId::LiftDistanceCm));
				st.liftInCm = static_cast<std::int32_t>((needed > travelled) ? (needed - travelled) : 0.0f);
				if (anyOn)
				{
					st.seq = SeqState::Working;
				}
				else if (elapsed(nowMs, seqTimerStartMs, params.ms(ParamId::WaitAMs)) && (travelled >= needed) && moving_forward())
				{
					// Таймер А (семето в маркучите) И разстояние X, и тракторът се движи
					st.seq = SeqState::Lifting;
					request_motion(Motion::Lift, nowMs);
					if (motionFinishedOk)
					{
						st.seq = SeqState::Turning; // вече е горе
					}
				}
			}
			break;

			case SeqState::Lifting:
			{
				if (motionFinishedFault)
				{
					st.seq = SeqState::Idle;
				}
				else if (motionFinishedOk || (idleHydraulics && in.raised))
				{
					// TC може да е включил още докато вдигаме (къс край на нивата)
					st.seq = anyOn ? SeqState::WaitLower : SeqState::Turning;
				}
			}
			break;

			case SeqState::Turning:
			{
				if (anyOn)
				{
					st.seq = SeqState::WaitLower;
				}
			}
			break;

			case SeqState::WaitLower:
			{
				if (!anyOn)
				{
					st.seq = SeqState::Turning; // TC се отказа (напр. заден ход)
					break;
				}
				const float toLine = distance_to_line_cm(nowMs);
				// Сеялката трябва да е долу (и закъснението след „долу“ да е изтекло) Y преди точката,
				// в която съединителят тръгва (T_семе преди линията):
				//   d = Y + v * (T_спускане + T_закъснение + T_семе)
				const float v = cm_per_ms();
				const float leadTimeMs = static_cast<float>(learnedLowerTimeMs + params.ms(ParamId::LowerDelayMs) + params.ms(ParamId::SeedTravelMs));
				const float lowerDistance = static_cast<float>(params.get(ParamId::LowerBeforeCm)) + v * leadTimeMs;
				if (toLine >= 0.0f)
				{
					st.lowerInCm = static_cast<std::int32_t>((toLine > lowerDistance) ? (toLine - lowerDistance) : 0.0f);
				}
				if (moving_forward() && (toLine >= 0.0f) && (toLine <= lowerDistance))
				{
					// Закъсняло спускане: TC е включил твърде късно (малко изпреварване L) – повече от 200 ms път
					st.lateLowering = (toLine < lowerDistance - v * 200.0f);
					st.seq = SeqState::Lowering;
					request_motion(Motion::Lower, nowMs);
					if (motionFinishedOk)
					{
						st.seq = SeqState::Ready;
					}
				}
			}
			break;

			case SeqState::Lowering:
			{
				if (motionFinishedFault)
				{
					st.seq = SeqState::Idle;
				}
				else if (motionFinishedOk || (idleHydraulics && in.lowered))
				{
					st.seq = SeqState::Ready;
				}
			}
			break;

			case SeqState::Ready:
			{
				if (!in.lowered)
				{
					st.seq = SeqState::Idle;
				}
				else if (anyOn)
				{
					st.seq = SeqState::Working;
				}
			}
			break;

			default:
				st.seq = SeqState::Idle;
				break;
		}
	}

	void SeederLogic::update_clutches(std::uint32_t nowMs, const TcInput &tc)
	{
		// 2.3: съединителите не могат да се включат, ако сеялката не е напълно спусната (+ закъснение Y)
		const bool allowed = in.lowered && !(in.raised && in.lowered) &&
		  elapsed(nowMs, loweredSinceMs, params.ms(ParamId::LowerDelayMs));

		for (int i = 0; i < 2; i++)
		{
			bool want = false;
			if (Mode::Manual == st.mode)
			{
				want = st.manualSection[i];
			}
			else
			{
				// TC изпраща „ВКЛ“ L ms по-рано – съединителят чака, докато семето трябва да тръгне
				want = tc.connected && tc.section[i] && (SeqState::Working == st.seq) && !lead[i].pending;
			}
			out.clutch[i] = want && allowed;
		}

		const bool anyClutch = out.clutch[0] || out.clutch[1];
		if (anyClutch && !anyClutchPrev)
		{
			clutchOnSinceMs = nowMs;
		}
		anyClutchPrev = anyClutch;
	}

	void SeederLogic::update_alarms(std::uint32_t nowMs)
	{
		const bool anyClutch = out.clutch[0] || out.clutch[1];

		// Празен бункер (със закъснение)
		if (!in.hopperEmpty)
		{
			hopperSinceMs = nowMs;
		}
		set_alarm(Alarm::HopperEmpty, in.hopperEmpty && elapsed(nowMs, hopperSinceMs, params.ms(ParamId::HopperDelayMs)));

		// Задръстен ботуш – има смисъл само докато се сее
		if (!(in.blockedLeft && anyClutch))
		{
			blockedLeftSinceMs = nowMs;
		}
		if (!(in.blockedRight && anyClutch))
		{
			blockedRightSinceMs = nowMs;
		}
		set_alarm(Alarm::BlockedLeft, in.blockedLeft && anyClutch && elapsed(nowMs, blockedLeftSinceMs, params.ms(ParamId::BlockedDelayMs)));
		set_alarm(Alarm::BlockedRight, in.blockedRight && anyClutch && elapsed(nowMs, blockedRightSinceMs, params.ms(ParamId::BlockedDelayMs)));

		// Ниски обороти на вентилатора: само при сеене, след времето за раздвижване
		const std::int32_t minRpm = params.get(ParamId::FanMinRpm);
		const bool fanLow = (minRpm > 0) && anyClutch &&
		  elapsed(nowMs, clutchOnSinceMs, params.ms(ParamId::FanGraceMs)) &&
		  (in.fanRpm < static_cast<float>(minRpm));
		set_alarm(Alarm::FanLow, fanLow);

		// Няма скорост, а автохидравликата е включена и работим с TC (над 2 s, за да не реагира на единичен пропуск)
		const bool needSpeed = (Mode::Auto == st.mode) && st.autoHydraulics && st.tcConnected;
		if (!(needSpeed && !in.speedValid))
		{
			speedMissingSinceMs = nowMs;
		}
		set_alarm(Alarm::SpeedMissing, needSpeed && !in.speedValid && elapsed(nowMs, speedMissingSinceMs, 2000u));

		// Таймаутите са „залепени“ до потвърждение
		st.activeAlarms = (st.activeAlarms & ~(alarm_bit(Alarm::LiftTimeout) | alarm_bit(Alarm::LowerTimeout) |
		                                       alarm_bit(Alarm::WingsInTimeout) | alarm_bit(Alarm::WingsOutTimeout))) |
		  latchedAlarms;

		// Потвърдена аларма, която вече не е активна, се „забравя“ – при ново появяване пак изскача
		ackedAlarms &= st.activeAlarms;
		st.unackedAlarms = st.activeAlarms & ~ackedAlarms;
	}

	void SeederLogic::set_alarm(Alarm a, bool active)
	{
		if (active)
		{
			st.activeAlarms |= alarm_bit(a);
		}
		else
		{
			st.activeAlarms &= ~alarm_bit(a);
		}
	}

	void SeederLogic::reject(Reject r, std::uint32_t nowMs)
	{
		st.lastReject = r;
		st.lastRejectMs = nowMs;
	}

	const char *seq_state_name(SeqState s)
	{
		switch (s)
		{
			case SeqState::Idle:
				return "Idle";
			case SeqState::Working:
				return "Working";
			case SeqState::WaitLift:
				return "WaitLift";
			case SeqState::Lifting:
				return "Lifting";
			case SeqState::Turning:
				return "Turning";
			case SeqState::WaitLower:
				return "WaitLower";
			case SeqState::Lowering:
				return "Lowering";
			case SeqState::Ready:
				return "Ready";
			default:
				return "?";
		}
	}

	const char *speed_source_name(SpeedSource s)
	{
		switch (s)
		{
			case SpeedSource::Mss:
				return "MSS";
			case SpeedSource::Gbsd:
				return "GBSD";
			case SpeedSource::Wbsd:
				return "WBSD";
			case SpeedSource::Vehicle65256:
				return "65256";
			case SpeedSource::None:
			default:
				return "";
		}
	}

	const char *motion_name(Motion m)
	{
		switch (m)
		{
			case Motion::None:
				return "None";
			case Motion::Lift:
				return "Lift";
			case Motion::Lower:
				return "Lower";
			case Motion::WingsIn:
				return "WingsIn";
			case Motion::WingsOut:
				return "WingsOut";
			default:
				return "?";
		}
	}
} // namespace seeder
