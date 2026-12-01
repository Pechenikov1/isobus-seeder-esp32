// Стенд-режим (само за проба на маса): команди по серийния порт (115200, команда + Enter).
// Подменя скоростта, секциите от TC и крайните изключватели (симулирана хидравлика).
// Не се записва – след рестарт е изключен. Не влияе на нищо, докато не се включи с „bench on“.
//   bench on|off        – вкл./изкл. стенд-режима
//   v <km/h> | v -      – скорост (напред) | няма скорост;  rev – заден ход вкл./изкл.
//   tc <ЛД> | tc real   – секции от „TC“ (напр. tc 11, tc 10, tc 00) | истинските от TC
//   hyd <ms> | hyd real – симулирана хидравлика с време за ход <ms> | истинските изключватели
//   cmd lift|lower|stop|mode|ack – като бутоните на екрана
#pragma once

#include "logic/seeder_logic.hpp"

#include <cstdint>

namespace bench
{
	void init();

	/// Чете командите от серийния порт. Връща команда за логиката (или Command::None).
	seeder::Command poll();

	bool active();

	/// Подменя входовете и TC според стенд-режима (prevOutputs – изходите от предния цикъл).
	void apply(std::uint32_t nowMs, seeder::Inputs &inputs, seeder::TcInput &tc, const seeder::Outputs &prevOutputs);
} // namespace bench
