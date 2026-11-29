#!/usr/bin/env python3
"""Генерира VT пула на AUX-N джойстика (ISO 11783-6, Auxiliary Input Type 2).

Изход:
  main/pool/joystick_pool.iop – пулът
  main/joystick_ids.hpp       – номерата на обектите за C++

Текстовете са на латиница (ISO 8859-1), за да се показват на всеки терминал.
Стартиране от папката AUX-N_joystick:  python3 tools/gen_pool.py
"""
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUTTON_COUNT = 10
MASK_PX = 480
KEY_PX = 80

BLACK, WHITE, GREEN, TEAL, MAROON, PURPLE, OLIVE, SILVER, GREY, BLUE, LIME, CYAN, RED, MAGENTA, YELLOW, NAVY = range(16)
F8x12, F12x16, F16x24 = 2, 3, 5
T_WORKING_SET, T_DATA_MASK, T_OUTPUT_STRING, T_FONT_ATTRIBUTES, T_AUX_INPUT2 = 0, 1, 11, 23, 32
AUX_BOOLEAN_MOMENTARY = 2
NULL_ID = 0xFFFF

WORKING_SET = 0
MASK_MAIN = 1000
FONT_TITLE, FONT_MED, FONT_BOX, FONT_SMALL = 3001, 3002, 3003, 3004
BOX_FIRST = 4001  # 4001..4010 – кутийките на бутоните на екрана
VARIANT_TEXT = 4020  # вариантът на фърмуера (попълва се при свързване)
VARIANT_LEN = 24
AUX_INPUT_FIRST = 5001  # 5001..5010 – AUX-N входовете
DESIGNATOR_FIRST = 5101  # 5101..5110 – надписите им в менюто за задаване
AUTO_FIRST = 7001


def u8(v):
    return struct.pack("<B", v)


def u16(v):
    return struct.pack("<H", v)


def i16(v):
    return struct.pack("<h", v)


def children6(children):
    return b"".join(u16(c) + i16(x) + i16(y) for c, x, y in children)


class Pool:
    def __init__(self):
        self.objects = {}
        self.auto_id = AUTO_FIRST

    def add(self, object_id, data):
        if object_id in self.objects:
            raise ValueError(f"повторен номер {object_id}")
        self.objects[object_id] = data
        return object_id

    def new_id(self):
        self.auto_id += 1
        return self.auto_id

    def font(self, object_id, colour, size):
        return self.add(object_id, u16(object_id) + u8(T_FONT_ATTRIBUTES) + u8(colour) + u8(size) + u8(0) + u8(0) + u8(0))

    def string(self, object_id, width, height, bg, font_id, text, transparent=False, justification=0):
        raw = text.encode("latin-1")
        data = (u16(object_id) + u8(T_OUTPUT_STRING) + u16(width) + u16(height) + u8(bg) + u16(font_id) +
                u8(0x01 if transparent else 0x00) + u16(NULL_ID) + u8(justification) + u16(len(raw)) + raw + u8(0))
        return self.add(object_id, data)

    def string_fixed(self, object_id, width, height, bg, font_id, text, length, justification=0):
        raw = text.encode("latin-1").ljust(length)
        data = (u16(object_id) + u8(T_OUTPUT_STRING) + u16(width) + u16(height) + u8(bg) + u16(font_id) +
                u8(0x00) + u16(NULL_ID) + u8(justification) + u16(length) + raw + u8(0))
        return self.add(object_id, data)

    def aux_input(self, object_id, bg, function_type, children):
        data = u16(object_id) + u8(T_AUX_INPUT2) + u8(bg) + u8(function_type & 0x1F) + u8(len(children)) + children6(children)
        return self.add(object_id, data)

    def data_mask(self, object_id, bg, children):
        return self.add(object_id, u16(object_id) + u8(T_DATA_MASK) + u8(bg) + u16(NULL_ID) + u8(len(children)) + u8(0) + children6(children))

    def working_set(self, object_id, bg, active_mask, children):
        data = u16(object_id) + u8(T_WORKING_SET) + u8(bg) + u8(1) + u16(active_mask) + u8(len(children)) + u8(0) + u8(1)
        return self.add(object_id, data + children6(children) + b"en")

    def binary(self):
        return b"".join(self.objects[i] for i in sorted(self.objects))


def build():
    p = Pool()
    p.font(FONT_TITLE, YELLOW, F16x24)
    p.font(FONT_MED, WHITE, F12x16)
    p.font(FONT_BOX, BLACK, F16x24)
    p.font(FONT_SMALL, WHITE, F8x12)

    kids = [
        (p.string(p.new_id(), 464, 24, BLACK, FONT_TITLE, "AUX-N JOYSTICK", transparent=True, justification=1), 8, 16),
        (p.string(p.new_id(), 464, 16, BLACK, FONT_MED, "Pressed button = green", transparent=True, justification=1), 8, 56),
    ]
    box_w, box_h, gap = 84, 72, 8
    left = (MASK_PX - (5 * box_w + 4 * gap)) // 2
    for i in range(BUTTON_COUNT):
        row, col = divmod(i, 5)
        box = p.string(BOX_FIRST + i, box_w, box_h, SILVER, FONT_BOX, str(i + 1), justification=1)
        kids.append((box, left + col * (box_w + gap), 110 + row * (box_h + gap + 20)))
    kids.append((p.string(p.new_id(), 464, 16, BLACK, FONT_MED, "Assign buttons in the AUX menu", transparent=True, justification=1), 8, 330))
    kids.append((p.string(p.new_id(), 464, 16, BLACK, FONT_MED, "of the terminal (AUX-N)", transparent=True, justification=1), 8, 352))
    kids.append((p.string_fixed(VARIANT_TEXT, 464, 16, BLACK, FONT_MED, "AUX-N", VARIANT_LEN, justification=1), 8, 400))
    kids.append((p.string(p.new_id(), 464, 12, BLACK, FONT_SMALL, "Pechenikov / isobus-seeder-esp32", transparent=True, justification=1), 8, 450))
    p.data_mask(MASK_MAIN, BLACK, kids)

    for i in range(BUTTON_COUNT):
        designator = p.string(DESIGNATOR_FIRST + i, KEY_PX, 16, BLACK, FONT_SMALL, f"BUTTON {i + 1}", justification=1)
        p.aux_input(AUX_INPUT_FIRST + i, BLACK, AUX_BOOLEAN_MOMENTARY, [(designator, 0, 2)])

    icon = p.string(p.new_id(), 80, 40, BLACK, FONT_SMALL, "JOYSTICK", justification=1)
    p.working_set(WORKING_SET, BLACK, MASK_MAIN, [(icon, 0, 14)])
    return p


def main():
    pool = build()
    out = ROOT / "main" / "pool"
    out.mkdir(parents=True, exist_ok=True)
    data = pool.binary()
    (out / "joystick_pool.iop").write_bytes(data)
    header = [
        "// ГЕНЕРИРАН ФАЙЛ – не редактирайте. Източник: tools/gen_pool.py",
        "#pragma once",
        "",
        "#include <cstdint>",
        "",
        "namespace joystick_ids",
        "{",
        f"\tconstexpr std::uint32_t DESIGN_MASK_PX = {MASK_PX};",
        f"\tconstexpr std::uint32_t DESIGN_KEY_PX = {KEY_PX};",
        f"\tconstexpr int BUTTON_COUNT = {BUTTON_COUNT};",
        f"\tconstexpr std::uint16_t WORKING_SET = {WORKING_SET};",
        f"\tconstexpr std::uint16_t MASK_MAIN = {MASK_MAIN};",
        f"\tconstexpr std::uint16_t BOX_FIRST = {BOX_FIRST}; ///< кутийка на бутон N = BOX_FIRST + N - 1",
        f"\tconstexpr std::uint16_t VARIANT_TEXT = {VARIANT_TEXT};",
        f"\tconstexpr std::uint16_t VARIANT_LEN = {VARIANT_LEN};",
        f"\tconstexpr std::uint16_t AUX_INPUT_FIRST = {AUX_INPUT_FIRST}; ///< AUX-N вход на бутон N = AUX_INPUT_FIRST + N - 1",
        "} // namespace joystick_ids",
        "",
    ]
    (ROOT / "main" / "joystick_ids.hpp").write_text("\n".join(header), encoding="utf-8")
    print(f"joystick_pool.iop: {len(pool.objects)} обекта, {len(data)} байта")


if __name__ == "__main__":
    main()
