#!/usr/bin/env python3
"""Генерира ISOBUS VT object pool (ISO 11783-6, VT версия 3) за контролера на сеялката.

Изход:
  main/pool/object_pool_bg.iop  – български (шрифт ISO 8859-5, кирилица)
  main/pool/object_pool_en.iop  – английски (ISO 8859-1)
  main/vt_ids.hpp               – номерата на обектите и дължините на текстовете за C++

Пулът е проектиран за маска 480x480 px и софтуерни бутони 80x80 px.
AgIsoStack++ го мащабира автоматично към терминала (set_object_pool_scaling).

Стартиране от корена на проекта:  python3 tools/gen_pool.py
"""
import math
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PARAMS_HPP = ROOT / "main" / "logic" / "params.hpp"

MASK_PX = 480
KEY_PX = 80

# ---------------------------------------------------------------- цветове (стандартна VT палитра)
BLACK, WHITE, GREEN, TEAL, MAROON, PURPLE, OLIVE, SILVER, GREY, BLUE, LIME, CYAN, RED, MAGENTA, YELLOW, NAVY = range(16)

# ---------------------------------------------------------------- размери на шрифтове (ISO 11783-6)
F6x8, F8x8, F8x12, F12x16, F16x16, F16x24, F24x32 = 0, 1, 2, 3, 4, 5, 6
FONT_W = {F6x8: 6, F8x8: 8, F8x12: 8, F12x16: 12, F16x16: 16, F16x24: 16, F24x32: 24}
FONT_H = {F6x8: 8, F8x8: 8, F8x12: 12, F12x16: 16, F16x16: 16, F16x24: 24, F24x32: 32}

# ---------------------------------------------------------------- типове обекти
T_WORKING_SET, T_DATA_MASK, T_ALARM_MASK, T_CONTAINER, T_SOFT_KEY_MASK, T_KEY = 0, 1, 2, 3, 4, 5
T_INPUT_BOOLEAN, T_INPUT_NUMBER, T_OUTPUT_STRING, T_OUTPUT_NUMBER = 7, 9, 11, 12
T_OUTPUT_RECTANGLE, T_OUTPUT_ELLIPSE, T_OUTPUT_POLYGON = 14, 15, 16
T_LINE_ATTRIBUTES, T_FILL_ATTRIBUTES = 24, 25
FILL_WITH_COLOUR = 2


def web_colour(r, g, b):
    """Цвят от стандартната VT палитра 16..231 (r, g, b = 0..5 -> 0x00, 0x33 ... 0xFF)"""
    return 16 + 36 * r + 6 * g + b


HOPPER_BLUE = web_colour(1, 2, 4)  # 0x3366CC
SOIL_BROWN = web_colour(3, 2, 1)  # 0x996633

# Алармен екран (ISO 11783-6): приоритет 0 = висок; звук 0 = най-висок приоритет (най-настойчив сигнал)
ALARM_PRIORITY_HIGH = 0
ACOUSTIC_HIGHEST = 0
T_FONT_ATTRIBUTES = 23
T_AUX_FUNCTION2 = 31
AUX_BOOLEAN_MOMENTARY = 2
NULL_ID = 0xFFFF

# ---------------------------------------------------------------- номера на обектите
IDS = {}


def oid(name, value):
    IDS[name] = value
    return value


WORKING_SET = oid("WORKING_SET", 0)
MASK_MAIN = oid("MASK_MAIN", 1000)
MASK_SETTINGS = oid("MASK_SETTINGS", 1100)  # настройки, стр. 1: машина и хидравлика
MASK_SETTINGS2 = oid("MASK_SETTINGS2", 1101)  # настройки, стр. 2: край на нивата, TC и скорост
MASK_ALARM = oid("MASK_ALARM", 1200)  # „АЛАРМА“ – висок приоритет и най-силен звук за всички аларми
SKM_MAIN = oid("SKM_MAIN", 2000)
SKM_SETTINGS = oid("SKM_SETTINGS", 2100)
SKM_SETTINGS2 = oid("SKM_SETTINGS2", 2150)
SKM_ALARM = oid("SKM_ALARM", 2200)

KEYS_MAIN = ["KEY_LIFT", "KEY_LOWER", "KEY_STOP", "KEY_MODE", "KEY_SECTION1", "KEY_SECTION2",
             "KEY_WINGS_IN", "KEY_WINGS_OUT", "KEY_SETTINGS", "KEY_AUTOHYD"]
for i, k in enumerate(KEYS_MAIN):
    oid(k, 2001 + i)
oid("KEY_BACK", 2101)
oid("KEY_PAGE2", 2102)
oid("KEY_PAGE1", 2151)
oid("KEY_ACK", 2201)

FONT_BIG = oid("FONT_BIG", 3001)  # 16x24 бял
FONT_MED = oid("FONT_MED", 3002)  # 12x16 бял
FONT_SMALL = oid("FONT_SMALL", 3003)  # 8x12 бял
FONT_BIG_BLACK = oid("FONT_BIG_BLACK", 3004)  # 16x24 черен (върху цветен фон)
FONT_KEY = oid("FONT_KEY", 3005)  # 8x12 бял (бутони)
FONT_INPUT = oid("FONT_INPUT", 3006)  # 12x16 черен (полета за въвеждане)
FONT_TITLE = oid("FONT_TITLE", 3007)  # 16x24 жълт
FONT_KEY_AUTOHYD = oid("FONT_KEY_AUTOHYD", 3008)  # 8x12 за бутона АВТО ХИДРАВЛ. (бял/черен според фона)

# Стрингове, които се сменят по време на работа (име, номер, дължина в знаци)
DYN_STRINGS = [
    ("STR_MODE", 4001, 7),
    ("STR_TC", 4002, 16),
    ("STR_POSITION", 4003, 13),
    ("STR_WINGS", 4004, 13),
    ("STR_SEQUENCE", 4005, 19),
    ("STR_SECTION1", 4006, 12),
    ("STR_SECTION2", 4007, 12),
    ("STR_HOPPER", 4008, 13),
    ("STR_BOOTS", 4009, 13),
    ("STR_MESSAGE", 4010, 38),
    ("STR_ALARM_TEXT", 4011, 26),
    ("STR_ALARM_MORE", 4012, 26),
    ("STR_SPEED", 4013, 15),
]
for name, num, _ in DYN_STRINGS:
    oid(name, num)
DYN_LEN = {name: length for name, _, length in DYN_STRINGS}

NUM_FAN_RPM = oid("NUM_FAN_RPM", 5001)

# --- графика на основния екран (изглед отзад): бункер, апарати, крила, вентилатор
FILL_HOPPER = oid("FILL_HOPPER", 9001)
FILL_METER1 = oid("FILL_METER1", 9002)
FILL_METER2 = oid("FILL_METER2", 9003)
FILL_FAN = oid("FILL_FAN", 9004)
FILL_STEEL = oid("FILL_STEEL", 9005)
FILL_FRAME = oid("FILL_FRAME", 9006)
FILL_SOIL = oid("FILL_SOIL", 9007)
LINE_WHITE = oid("LINE_WHITE", 9101)
LINE_HOPPER = oid("LINE_HOPPER", 9102)
GFX_MACHINE = oid("GFX_MACHINE", 9201)
GFX_WINGS_OUT = oid("GFX_WINGS_OUT", 9202)
GFX_WINGS_MID = oid("GFX_WINGS_MID", 9203)
GFX_WINGS_IN = oid("GFX_WINGS_IN", 9204)
GFX_FAN = oid("GFX_FAN", 9205)
GFX_HOPPER_EMPTY = oid("GFX_HOPPER_EMPTY", 9206)
GFX_BOOTS = oid("GFX_BOOTS", 9207)
GFX_BOOTS_WINGS_OUT = oid("GFX_BOOTS_WINGS_OUT", 9208)
GFX_BOOTS_WINGS_IN = oid("GFX_BOOTS_WINGS_IN", 9209)
BOOT_LENGTH = 30

# Положение на машината на екрана (спусната – ботушите опират в земята, вдигната – 20 px по-горе)
GFX_CONSTANTS = {
    "MACHINE_X": 20,
    "MACHINE_Y_LOWERED": 84,
    "MACHINE_Y_MIDDLE": 74,
    "MACHINE_Y_RAISED": 64,
    "COLOUR_HOPPER": HOPPER_BLUE,
    "FONT_SIZE_KEY": F8x12,
}

# ---------------------------------------------------------------- параметрите (четат се от params.hpp)


def read_param_defs():
    text = PARAMS_HPP.read_text(encoding="utf-8")
    enum_body = re.search(r"enum class ParamId[^{]*\{(.*?)\};", text, re.S).group(1)
    names = re.findall(r"^\s*(\w+)(?:\s*=\s*0)?,", enum_body, re.M)
    names = [n for n in names if n != "Count"]
    defs_body = re.search(r"PARAM_DEFS = \{ \{(.*?)\} \};", text, re.S).group(1)
    defs = re.findall(r"\{\s*\"(\w+)\",\s*(-?\d+),\s*(-?\d+),\s*(-?\d+)\s*\}", defs_body)
    if len(names) != len(defs):
        sys.exit("params.hpp: броят на ParamId и PARAM_DEFS се различава")
    return {n: {"key": d[0], "def": int(d[1]), "min": int(d[2]), "max": int(d[3])} for n, d in zip(names, defs)}


# Редове в менюто „Настройки“: (ParamId, етикет БГ, етикет EN, мерна единица БГ, EN, мащаб, знаци след запетаята)
# мащаб None = отметка (Input Boolean, 0/1)
SETTINGS_PAGE1 = [  # машина и хидравлика
    ("WaitAMs", "Таймер А (изчакване)", "Timer A (wait)", "s", "s", 0.001, 1),
    ("LiftMaxMs", "Макс. вдигане", "Max lift time", "s", "s", 0.001, 1),
    ("LowerMaxMs", "Макс. спускане", "Max lower time", "s", "s", 0.001, 1),
    ("WingsMaxMs", "Макс. крила", "Max wings time", "s", "s", 0.001, 1),
    ("LowerDelayMs", "Закъсн. секции", "Section delay", "s", "s", 0.001, 1),
    ("WingsNeedRaised", "Крила само горе", "Wings only raised", "1/0", "1/0", 1.0, 0),
    ("FanMinRpm", "Мин. обор. вентил.", "Fan min speed", "о/м", "rpm", 1.0, 0),
    ("FanPulsesPerRev", "Импулси/оборот", "Fan pulses/rev", "", "", 1.0, 0),
    ("FanGraceMs", "Вентил. изчакване", "Fan start grace", "s", "s", 0.001, 1),
    ("HopperDelayMs", "Закъсн. бункер", "Hopper delay", "s", "s", 0.001, 1),
    ("BlockedDelayMs", "Закъсн. ботуши", "Boot block delay", "s", "s", 0.001, 1),
    ("Language", "Език 0=БГ 1=EN", "Lang 0=BG 1=EN", "", "", 1.0, 0),
    ("JoystickMode", "Джойстик 0=AUX 1=пряк", "Joystick 0=AUX 1=dir", "", "", 1.0, 0),
]
SETTINGS_PAGE2 = [  # край на нивата, TC и скорост
    ("AutoHydraulics", "Авто хидравлика (TC)", "Auto hydraulics (TC)", "", "", None, 0),
    ("LiftDistanceCm", "Вдигане след X", "Lift after X", "m", "m", 0.01, 2),
    ("LowerBeforeCm", "Долу преди линия Y", "Down before line Y", "m", "m", 0.01, 2),
    ("TcLeadMs", "Изпревар. TC вкл.", "TC lead time ON", "s", "s", 0.001, 1),
    ("TcOffMs", "Изпревар. TC изкл.", "TC lead time OFF", "s", "s", 0.001, 1),
    ("SeedTravelMs", "Път на семето", "Seed travel time", "s", "s", 0.001, 1),
    ("LowerTimeMs", "Време спускане", "Lowering time", "s", "s", 0.001, 1),
    ("StopSpeedKmh10", "Спрян под", "Stopped below", "км/ч", "km/h", 0.1, 1),
    ("StopWarnS", "Съобщ. спрян след", "Stop warning after", "s", "s", 1.0, 0),
    ("SpeedSource", "Източник скор. 0-4", "Speed source 0-4", "", "", 1.0, 0),
    ("WidthMm", "Работна ширина", "Working width", "m", "m", 0.001, 2),
    ("OffsetXMm", "Отместване X", "Offset X", "m", "m", 0.001, 2),
]
SETTINGS_ROWS = SETTINGS_PAGE1 + SETTINGS_PAGE2

# AUX-N функции (ISO 11783-6, Auxiliary Function Type 2): водачът ги задава на бутони на терминала
AUX_FUNCTIONS = [
    ("AUX_LIFT", "ВДИГНИ", "LIFT"),
    ("AUX_LOWER", "СПУСНИ", "LOWER"),
    ("AUX_STOP", "СТОП", "STOP"),
    ("AUX_SECTION1", "СЕКЦИЯ Л", "SECTION L"),
    ("AUX_SECTION2", "СЕКЦИЯ Д", "SECTION R"),
    ("AUX_MODE", "АВТО/РЪЧ", "AUTO/MAN"),
    ("AUX_WINGS_IN", "КРИЛА ПРИБ", "WINGS FOLD"),
    ("AUX_WINGS_OUT", "КРИЛА РАЗГ", "WINGS OPEN"),
    ("AUX_ACK", "ПОТВЪРДИ", "ACK ALARM"),
]
for i, row in enumerate(AUX_FUNCTIONS):
    oid(row[0], 8001 + i)
_PARAM_ORDER = list(read_param_defs())
for row in SETTINGS_ROWS:
    oid("IN_" + row[0], 6001 + _PARAM_ORDER.index(row[0]))

# ---------------------------------------------------------------- текстове
TEXT = {
    "bg": {
        "ws": "СЕЯЛКА",
        "title": "СЕЯЛКА",
        "lbl_position": "Положение:",
        "lbl_wings": "Крила:",
        "lbl_sequence": "Цикъл:",
        "lbl_fan": "Вентилатор:",
        "lbl_rpm": "о/мин",
        "lbl_hopper": "Бункер:",
        "lbl_boots": "Ботуши:",
        "settings_title": "НАСТРОЙКИ 1/2",
        "settings2_title": "НАСТРОЙКИ 2/2",
        "speed_none": "--- км/ч",
        "alarm_title": "АЛАРМА",
        "alarm_hint": "Натиснете ПОТВЪРДИ",
        "hopper_empty": "ПРАЗЕН",
        "keys": {
            "KEY_LIFT": ["ВДИГНИ"], "KEY_LOWER": ["СПУСНИ"], "KEY_STOP": ["СТОП"],
            "KEY_MODE": ["АВТО/", "РЪЧЕН"], "KEY_SECTION1": ["СЕКЦИЯ", "ЛЯВА"],
            "KEY_SECTION2": ["СЕКЦИЯ", "ДЯСНА"], "KEY_WINGS_IN": ["КРИЛА", "ПРИБЕРИ"],
            "KEY_WINGS_OUT": ["КРИЛА", "РАЗГЪНИ"], "KEY_SETTINGS": ["НАСТРОЙ-", "КИ"],
            "KEY_AUTOHYD": ["АВТО", "ХИДРАВЛ."],
            "KEY_BACK": ["НАЗАД"], "KEY_ACK": ["ПОТВЪР-", "ДИ"],
            "KEY_PAGE2": ["СТР. 2", ">>"], "KEY_PAGE1": ["<<", "СТР. 1"],
        },
        "sec1": "ЛЯВА", "sec2": "ДЯСНА",
    },
    "en": {
        "ws": "SEEDER",
        "title": "SEEDER",
        "lbl_position": "Position:",
        "lbl_wings": "Wings:",
        "lbl_sequence": "Cycle:",
        "lbl_fan": "Fan:",
        "lbl_rpm": "rpm",
        "lbl_hopper": "Hopper:",
        "lbl_boots": "Boots:",
        "settings_title": "SETTINGS 1/2",
        "settings2_title": "SETTINGS 2/2",
        "speed_none": "--- km/h",
        "alarm_title": "ALARM",
        "alarm_hint": "Press ACK",
        "hopper_empty": "EMPTY",
        "keys": {
            "KEY_LIFT": ["LIFT"], "KEY_LOWER": ["LOWER"], "KEY_STOP": ["STOP"],
            "KEY_MODE": ["AUTO/", "MANUAL"], "KEY_SECTION1": ["SECTION", "LEFT"],
            "KEY_SECTION2": ["SECTION", "RIGHT"], "KEY_WINGS_IN": ["WINGS", "FOLD"],
            "KEY_WINGS_OUT": ["WINGS", "UNFOLD"], "KEY_SETTINGS": ["SETUP"],
            "KEY_AUTOHYD": ["AUTO", "HYDRAUL."],
            "KEY_BACK": ["BACK"], "KEY_ACK": ["ACK"],
            "KEY_PAGE2": ["PAGE 2", ">>"], "KEY_PAGE1": ["<<", "PAGE 1"],
        },
        "sec1": "LEFT", "sec2": "RIGHT",
    },
}
KEY_BG = {"KEY_STOP": RED}

# ---------------------------------------------------------------- кодиране на обектите


def u8(v):
    return struct.pack("<B", v)


def u16(v):
    return struct.pack("<H", v)


def i16(v):
    return struct.pack("<h", v)


def u32(v):
    return struct.pack("<I", v & 0xFFFFFFFF)


def i32(v):
    return struct.pack("<i", v)


def f32(v):
    return struct.pack("<f", v)


def children6(children):
    return b"".join(u16(c) + i16(x) + i16(y) for c, x, y in children)


class Pool:
    def __init__(self, lang):
        self.lang = lang
        self.encoding = "iso8859_5" if lang == "bg" else "latin-1"
        self.font_type = 5 if lang == "bg" else 0  # 5 = ISO 8859-5 (кирилица), 0 = ISO 8859-1
        self.objects = {}
        self.auto_id = 7000

    def new_id(self):
        self.auto_id += 1
        return self.auto_id

    def add(self, object_id, data):
        if object_id in self.objects:
            raise ValueError(f"повторен номер на обект {object_id}")
        self.objects[object_id] = data
        return object_id

    def enc(self, text):
        return text.encode(self.encoding)

    # --- обекти
    def working_set(self, object_id, bg, active_mask, children, languages):
        data = u16(object_id) + u8(T_WORKING_SET) + u8(bg) + u8(1) + u16(active_mask) + u8(len(children)) + u8(0) + u8(len(languages))
        data += children6(children)
        data += b"".join(l.encode("ascii") for l in languages)
        return self.add(object_id, data)

    def data_mask(self, object_id, bg, skm, children):
        data = u16(object_id) + u8(T_DATA_MASK) + u8(bg) + u16(skm) + u8(len(children)) + u8(0) + children6(children)
        return self.add(object_id, data)

    def alarm_mask(self, object_id, bg, skm, priority, acoustic, children):
        data = u16(object_id) + u8(T_ALARM_MASK) + u8(bg) + u16(skm) + u8(priority) + u8(acoustic) + u8(len(children)) + u8(0)
        data += children6(children)
        return self.add(object_id, data)

    def soft_key_mask(self, object_id, bg, keys):
        data = u16(object_id) + u8(T_SOFT_KEY_MASK) + u8(bg) + u8(len(keys)) + u8(0) + b"".join(u16(k) for k in keys)
        return self.add(object_id, data)

    def key(self, object_id, bg, key_code, children):
        data = u16(object_id) + u8(T_KEY) + u8(bg) + u8(key_code) + u8(len(children)) + u8(0) + children6(children)
        return self.add(object_id, data)

    def line_attributes(self, object_id, colour, width=1):
        return self.add(object_id, u16(object_id) + u8(T_LINE_ATTRIBUTES) + u8(colour) + u8(width) + u16(0xFFFF) + u8(0))

    def fill_attributes(self, object_id, colour):
        return self.add(object_id, u16(object_id) + u8(T_FILL_ATTRIBUTES) + u8(FILL_WITH_COLOUR) + u8(colour) + u16(NULL_ID) + u8(0))

    def rect(self, width, height, fill, line=None):
        oid_ = self.new_id()
        data = (u16(oid_) + u8(T_OUTPUT_RECTANGLE) + u16(line if line else NULL_ID) + u16(width) + u16(height) +
                u8(0 if line else 0x0F) + u16(fill) + u8(0))
        return self.add(oid_, data)

    def ellipse(self, width, height, fill, line=None):
        oid_ = self.new_id()
        data = (u16(oid_) + u8(T_OUTPUT_ELLIPSE) + u16(line if line else NULL_ID) + u16(width) + u16(height) +
                u8(0) + u8(0) + u8(0) + u16(fill) + u8(0))
        return self.add(oid_, data)

    def polygon(self, points, fill, line=None):
        """Затворен многоъгълник; точките са спрямо горния ляв ъгъл на обекта"""
        xs = [x for x, _ in points]
        ys = [y for _, y in points]
        x0, y0 = min(xs), min(ys)
        width, height = max(xs) - x0 + 1, max(ys) - y0 + 1
        oid_ = self.new_id()
        data = (u16(oid_) + u8(T_OUTPUT_POLYGON) + u16(width) + u16(height) + u16(line if line else NULL_ID) + u16(fill) +
                u8(0) + u8(len(points)) + u8(0))
        data += b"".join(u16(x - x0) + u16(y - y0) for x, y in points)
        self.add(oid_, data)
        return oid_, x0, y0

    def container(self, object_id, width, height, children, hidden=False):
        data = (u16(object_id) + u8(T_CONTAINER) + u16(width) + u16(height) + u8(1 if hidden else 0) + u8(len(children)) +
                u8(0) + children6(children))
        return self.add(object_id, data)

    def aux_function(self, object_id, bg, function_type, children):
        data = u16(object_id) + u8(T_AUX_FUNCTION2) + u8(bg) + u8(function_type & 0x1F) + u8(len(children)) + children6(children)
        return self.add(object_id, data)

    def font(self, object_id, colour, size, style=0):
        data = u16(object_id) + u8(T_FONT_ATTRIBUTES) + u8(colour) + u8(size) + u8(self.font_type) + u8(style) + u8(0)
        return self.add(object_id, data)

    def string(self, object_id, width, height, bg, font_id, text, length=None, transparent=False, justification=0):
        raw = self.enc(text)
        if length is None:
            length = len(raw)
        if len(raw) > length:
            raise ValueError(f"текстът '{text}' е по-дълъг от {length}")
        raw = raw + b" " * (length - len(raw))
        options = 0x01 if transparent else 0x00
        data = (u16(object_id) + u8(T_OUTPUT_STRING) + u16(width) + u16(height) + u8(bg) + u16(font_id) + u8(options) +
                u16(NULL_ID) + u8(justification) + u16(length) + raw + u8(0))
        return self.add(object_id, data)

    def output_number(self, object_id, width, height, bg, font_id, value, offset=0, scale=1.0, decimals=0, justification=2):
        data = (u16(object_id) + u8(T_OUTPUT_NUMBER) + u16(width) + u16(height) + u8(bg) + u16(font_id) + u8(0) +
                u16(NULL_ID) + u32(value) + i32(offset) + f32(scale) + u8(decimals) + u8(0) + u8(justification) + u8(0))
        return self.add(object_id, data)

    def input_number(self, object_id, width, height, bg, font_id, value, vmin, vmax, offset, scale, decimals):
        options = 0x00  # непрозрачен фон, без водещи нули
        options2 = 0x01  # разрешен
        data = (u16(object_id) + u8(T_INPUT_NUMBER) + u16(width) + u16(height) + u8(bg) + u16(font_id) + u8(options) +
                u16(NULL_ID) + u32(value) + u32(vmin) + u32(vmax) + i32(offset) + f32(scale) + u8(decimals) + u8(0) +
                u8(2) + u8(options2) + u8(0))
        return self.add(object_id, data)

    def input_boolean(self, object_id, width, bg, font_id, value):
        """Отметка (ISO 11783-6 Input Boolean): водачът я превключва, VT праща Change Numeric Value 0/1"""
        data = (u16(object_id) + u8(T_INPUT_BOOLEAN) + u8(bg) + u16(width) + u16(font_id) + u16(NULL_ID) +
                u8(1 if value else 0) + u8(1) + u8(0))
        return self.add(object_id, data)

    def label(self, text, font_id, width=None, height=None, bg=BLACK, transparent=True, justification=0):
        fw, fh = {FONT_BIG: (16, 24), FONT_MED: (12, 16), FONT_SMALL: (8, 12), FONT_KEY: (8, 12), FONT_KEY_AUTOHYD: (8, 12), FONT_TITLE: (16, 24),
                  FONT_BIG_BLACK: (16, 24), FONT_INPUT: (12, 16)}[font_id]
        n = len(self.enc(text))
        width = width or max(fw, n * fw)
        height = height or fh
        return self.string(self.new_id(), width, height, bg, font_id, text, transparent=transparent, justification=justification)

    def binary(self):
        # Working set първи, после по номер
        order = sorted(self.objects)
        return b"".join(self.objects[i] for i in order)


def build_graphics(p, empty_text):
    """Стилизирана сеялка отзад: син бункер, два апарата, рама с ботуши, крила (3 положения) и вентилатор."""
    p.line_attributes(LINE_WHITE, WHITE)
    p.line_attributes(LINE_HOPPER, WHITE)  # при празен бункер: червен и по-дебел
    p.fill_attributes(FILL_HOPPER, HOPPER_BLUE)
    p.fill_attributes(FILL_METER1, SILVER)
    p.fill_attributes(FILL_METER2, SILVER)
    p.fill_attributes(FILL_FAN, SILVER)
    p.fill_attributes(FILL_STEEL, SILVER)
    p.fill_attributes(FILL_FRAME, GREY)
    p.fill_attributes(FILL_SOIL, SOIL_BROWN)

    def boot():
        return p.rect(6, BOOT_LENGTH, FILL_STEEL)

    # Ботушите са в отделни контейнери – скриват се, когато сеялката е вдигната
    p.container(GFX_BOOTS_WINGS_OUT, 440, BOOT_LENGTH, [(boot(), x, 0) for x in (22, 57, 92, 342, 377, 412)])
    p.container(GFX_BOOTS_WINGS_IN, 440, 112,
                [(p.rect(BOOT_LENGTH - 6, 6, FILL_STEEL), x, y) for y in (10, 45, 80) for x in (86, 330)])
    p.container(GFX_BOOTS, 181, BOOT_LENGTH, [(boot(), i * 35, 0) for i in range(6)])

    # Крила – всяко положение е отделен контейнер; показва се само едното
    out_kids = [(p.rect(112, 10, FILL_STEEL, LINE_WHITE), 8, 104), (p.rect(112, 10, FILL_STEEL, LINE_WHITE), 320, 104),
                (GFX_BOOTS_WINGS_OUT, 0, 114)]
    p.container(GFX_WINGS_OUT, 440, 150, out_kids)

    in_kids = [(p.rect(10, 112, FILL_STEEL, LINE_WHITE), 110, 0), (p.rect(10, 112, FILL_STEEL, LINE_WHITE), 320, 0),
               (GFX_BOOTS_WINGS_IN, 0, 0)]
    p.container(GFX_WINGS_IN, 440, 150, in_kids, hidden=True)

    left = [(124, 105), (116, 113), (37, 34), (45, 26)]
    right = [(440 - x, y) for x, y in left]
    mid_kids = []
    for pts in (left, right):
        pid, x0, y0 = p.polygon(pts, FILL_STEEL, LINE_WHITE)
        mid_kids.append((pid, x0, y0))
    p.container(GFX_WINGS_MID, 440, 150, mid_kids, hidden=True)

    # Надпис „ПРАЗЕН“ в бункера – показва се при празен бункер
    p.container(GFX_HOPPER_EMPTY, 120, 24,
                [(p.string(p.new_id(), 120, 24, BLACK, FONT_TITLE, empty_text, transparent=True, justification=1), 0, 0)], hidden=True)

    # Машината: бункер, апарати, рама, ботуши, крила
    hopper, hx, hy = p.polygon([(160, 8), (279, 8), (249, 79), (190, 79)], FILL_HOPPER, LINE_HOPPER)
    machine = [
        (p.rect(128, 6, FILL_FRAME, LINE_WHITE), 156, 2),  # капак
        (hopper, hx, hy),
        (GFX_HOPPER_EMPTY, 160, 24),
        (p.rect(26, 18, FILL_METER1, LINE_WHITE), 181, 82),  # апарат ляв
        (p.rect(26, 18, FILL_METER2, LINE_WHITE), 233, 82),  # апарат десен
        (p.rect(200, 10, FILL_FRAME, LINE_WHITE), 120, 104),  # рама
        (GFX_BOOTS, 132, 114),
        (GFX_WINGS_OUT, 0, 0),
        (GFX_WINGS_MID, 0, 0),
        (GFX_WINGS_IN, 0, 0),
    ]
    p.container(GFX_MACHINE, 440, 150, machine)

    # Вентилатор – перка с три лопатки (48 x 48)
    blades = []
    for angle in (-90, 30, 150):
        def pt(r, da):
            a = math.radians(angle + da)
            return (int(round(24 + r * math.cos(a))), int(round(24 + r * math.sin(a))))
        pid, x0, y0 = p.polygon([pt(5, -40), pt(20, -14), pt(23, 0), pt(20, 14), pt(5, 40)], FILL_FAN, LINE_WHITE)
        blades.append((pid, x0, y0))
    blades.append((p.ellipse(10, 10, FILL_FRAME, LINE_WHITE), 19, 19))
    p.container(GFX_FAN, 48, 48, blades)


def build(lang, params):
    t = TEXT[lang]
    p = Pool(lang)

    # шрифтове
    p.font(FONT_BIG, WHITE, F16x24)
    p.font(FONT_MED, WHITE, F12x16)
    p.font(FONT_SMALL, WHITE, F8x12)
    p.font(FONT_BIG_BLACK, BLACK, F16x24)
    p.font(FONT_KEY, WHITE, F8x12)
    p.font(FONT_INPUT, BLACK, F12x16)
    p.font(FONT_TITLE, YELLOW, F16x24)
    p.font(FONT_KEY_AUTOHYD, WHITE, F8x12)

    # --- бутони (софтуерни клавиши)
    def make_key(name, code):
        lines = t["keys"][name]
        kids = []
        total_h = len(lines) * 14
        y0 = (KEY_PX - total_h) // 2
        for i, line in enumerate(lines):
            font = FONT_KEY_AUTOHYD if name == "KEY_AUTOHYD" else FONT_KEY
            sid = p.string(p.new_id(), KEY_PX, 12, BLACK, font, line, transparent=True, justification=1)
            kids.append((sid, 0, y0 + i * 14))
        p.key(IDS[name], KEY_BG.get(name, GREY), code, kids)

    for i, name in enumerate(KEYS_MAIN):
        make_key(name, i + 1)
    make_key("KEY_BACK", 20)
    make_key("KEY_PAGE2", 21)
    make_key("KEY_PAGE1", 22)
    make_key("KEY_ACK", 30)

    p.soft_key_mask(SKM_MAIN, BLACK, [IDS[k] for k in KEYS_MAIN])
    p.soft_key_mask(SKM_SETTINGS, BLACK, [IDS["KEY_BACK"], IDS["KEY_PAGE2"]])
    p.soft_key_mask(SKM_SETTINGS2, BLACK, [IDS["KEY_BACK"], IDS["KEY_PAGE1"]])
    p.soft_key_mask(SKM_ALARM, BLACK, [IDS["KEY_ACK"]])

    # --- основен екран: горе графика (изглед отзад), отдолу редове с текст
    build_graphics(p, t["hopper_empty"])
    kids = []
    kids.append((p.label(t["title"], FONT_TITLE), 8, 6))
    kids.append((p.string(IDS["STR_MODE"], 7 * 16 + 8, 28, YELLOW, FONT_BIG_BLACK, "", DYN_LEN["STR_MODE"], justification=1), MASK_PX - 7 * 16 - 16, 4))
    kids.append((p.string(IDS["STR_TC"], 16 * 12, 16, BLACK, FONT_MED, "TC: ---", DYN_LEN["STR_TC"]), 8, 40))
    kids.append((p.string(IDS["STR_SPEED"], DYN_LEN["STR_SPEED"] * 12, 16, BLACK, FONT_MED, t["speed_none"], DYN_LEN["STR_SPEED"]), 214, 40))

    kids.append((p.rect(MASK_PX, 5, FILL_SOIL), 0, 228))  # земя
    kids.append((GFX_MACHINE, GFX_CONSTANTS["MACHINE_X"], GFX_CONSTANTS["MACHINE_Y_LOWERED"]))
    kids.append((GFX_FAN, 426, 34))
    kids.append((p.string(IDS["STR_SECTION1"], 150, 18, SILVER, FONT_INPUT, t["sec1"], DYN_LEN["STR_SECTION1"], justification=1), 40, 236))
    kids.append((p.string(IDS["STR_SECTION2"], 150, 18, SILVER, FONT_INPUT, t["sec2"], DYN_LEN["STR_SECTION2"], justification=1), 290, 236))

    y = 260
    row_h = 28
    for lbl, dyn in [("lbl_position", "STR_POSITION"), ("lbl_wings", "STR_WINGS"), ("lbl_sequence", "STR_SEQUENCE")]:
        kids.append((p.label(t[lbl], FONT_MED), 8, y + 4))
        kids.append((p.string(IDS[dyn], DYN_LEN[dyn] * 16, 24, BLACK, FONT_BIG, "", DYN_LEN[dyn]), 170, y))
        y += row_h

    kids.append((p.label(t["lbl_fan"], FONT_MED), 8, y + 4))
    p.output_number(NUM_FAN_RPM, 6 * 16, 24, BLACK, FONT_BIG, 0, justification=2)
    kids.append((NUM_FAN_RPM, 170, y))
    kids.append((p.label(t["lbl_rpm"], FONT_MED), 274, y + 4))
    y += row_h
    for lbl, dyn in [("lbl_hopper", "STR_HOPPER"), ("lbl_boots", "STR_BOOTS")]:
        kids.append((p.label(t[lbl], FONT_MED), 8, y + 4))
        kids.append((p.string(IDS[dyn], DYN_LEN[dyn] * 16, 24, BLACK, FONT_BIG, "", DYN_LEN[dyn]), 170, y))
        y += row_h
    y += 6
    kids.append((p.string(IDS["STR_MESSAGE"], DYN_LEN["STR_MESSAGE"] * 12, 16, BLACK, FONT_MED, "", DYN_LEN["STR_MESSAGE"]), 8, y))
    assert y + 16 <= MASK_PX, "основният екран не се побира"
    p.data_mask(MASK_MAIN, BLACK, SKM_MAIN, kids)

    # --- настройки: две страници
    def settings_page(mask_id, skm_id, title, rows):
        kids = [(p.label(title, FONT_TITLE), 8, 4)]
        y = 36
        row_h = 30
        for pid, lbl_bg, lbl_en, unit_bg, unit_en, scale, decimals in rows:
            d = params[pid]
            kids.append((p.label(lbl_bg if lang == "bg" else lbl_en, FONT_MED), 8, y + 5))
            if scale is None:
                p.input_boolean(IDS["IN_" + pid], 26, WHITE, FONT_INPUT, d["def"])
            else:
                offset = d["min"] if d["min"] < 0 else 0
                p.input_number(IDS["IN_" + pid], 112, 26, WHITE, FONT_INPUT, d["def"] - offset, d["min"] - offset, d["max"] - offset,
                               offset, scale, decimals)
            kids.append((IDS["IN_" + pid], 296, y))
            unit = unit_bg if lang == "bg" else unit_en
            if unit:
                kids.append((p.label(unit, FONT_MED), 414, y + 5))
            y += row_h
        assert y <= MASK_PX, "настройките не се побират"
        p.data_mask(mask_id, BLACK, skm_id, kids)

    settings_page(MASK_SETTINGS, SKM_SETTINGS, t["settings_title"], SETTINGS_PAGE1)
    settings_page(MASK_SETTINGS2, SKM_SETTINGS2, t["settings2_title"], SETTINGS_PAGE2)

    # --- аларма: един червен екран за всички аларми – висок приоритет и най-силен звук
    kids = [
        (p.label(t["alarm_title"], FONT_BIG, width=MASK_PX - 16, height=24, justification=1), 8, 40),
        (p.string(IDS["STR_ALARM_TEXT"], MASK_PX - 16, 24, BLACK, FONT_BIG, "", DYN_LEN["STR_ALARM_TEXT"], transparent=True, justification=1), 8, 160),
        (p.string(IDS["STR_ALARM_MORE"], MASK_PX - 16, 24, BLACK, FONT_BIG, "", DYN_LEN["STR_ALARM_MORE"], transparent=True, justification=1), 8, 200),
        (p.label(t["alarm_hint"], FONT_MED, width=MASK_PX - 16, height=16, justification=1), 8, 400),
    ]
    p.alarm_mask(MASK_ALARM, RED, SKM_ALARM, ALARM_PRIORITY_HIGH, ACOUSTIC_HIGHEST, kids)

    # --- AUX-N функции (не са в маска – терминалът ги показва в менюто за задаване на бутони)
    for i, (name, lbl_bg, lbl_en) in enumerate(AUX_FUNCTIONS):
        designator = p.string(8101 + i, 80, 16, BLACK, FONT_KEY, lbl_bg if lang == "bg" else lbl_en, transparent=False, justification=1)
        p.aux_function(IDS[name], BLACK, AUX_BOOLEAN_MOMENTARY, [(designator, 0, 2)])

    # --- working set (иконата в списъка на терминала)
    ws_label = p.string(p.new_id(), 80, 40, BLACK, FONT_SMALL, t["ws"], transparent=False, justification=1)
    p.working_set(WORKING_SET, BLACK, MASK_MAIN, [(ws_label, 0, 14)], [lang])
    return p


def write_header(params, path):
    lines = [
        "// ГЕНЕРИРАН ФАЙЛ – не редактирайте. Източник: tools/gen_pool.py",
        "#pragma once",
        "",
        "#include \"logic/params.hpp\"",
        "",
        "#include <array>",
        "#include <cstdint>",
        "",
        "namespace vt_ids",
        "{",
        f"\tconstexpr std::uint32_t DESIGN_MASK_PX = {MASK_PX};",
        f"\tconstexpr std::uint32_t DESIGN_KEY_PX = {KEY_PX};",
        "",
    ]
    for name, value in sorted(IDS.items(), key=lambda kv: kv[1]):
        lines.append(f"\tconstexpr std::uint16_t {name} = {value};")
    lines.append("")
    for name, _, length in DYN_STRINGS:
        lines.append(f"\tconstexpr std::uint16_t {name}_LEN = {length};")
    lines.append("")
    for name, value in GFX_CONSTANTS.items():
        lines.append(f"\tconstexpr std::uint16_t {name} = {value};")
    lines += [
        "",
        "\tstruct SettingField",
        "\t{",
        "\t\tstd::uint16_t objectId;",
        "\t\tseeder::ParamId param;",
        "\t\tstd::int32_t vtOffset; ///< стойност във VT = параметър - vtOffset",
        "\t};",
        "",
        f"\tconstexpr std::array<SettingField, {len(SETTINGS_ROWS)}> SETTING_FIELDS = {{ {{",
    ]
    for row in SETTINGS_ROWS:
        d = params[row[0]]
        offset = d["min"] if d["min"] < 0 else 0
        lines.append(f"\t  {{ IN_{row[0]}, seeder::ParamId::{row[0]}, {offset} }},")
    lines += ["\t} };", "} // namespace vt_ids", ""]
    path.write_text("\n".join(lines), encoding="utf-8")


def main():
    params = read_param_defs()
    missing = [r[0] for r in SETTINGS_ROWS if r[0] not in params]
    if missing:
        sys.exit(f"неизвестни параметри в менюто: {missing}")
    out_dir = ROOT / "main" / "pool"
    out_dir.mkdir(parents=True, exist_ok=True)
    for lang in ("bg", "en"):
        pool = build(lang, params)
        data = pool.binary()
        (out_dir / f"object_pool_{lang}.iop").write_bytes(data)
        print(f"object_pool_{lang}.iop: {len(pool.objects)} обекта, {len(data)} байта")
    write_header(params, ROOT / "main" / "vt_ids.hpp")
    print("vt_ids.hpp: обновен")


if __name__ == "__main__":
    main()
