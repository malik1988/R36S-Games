#ifndef R36S_FONT_H
#define R36S_FONT_H

/* Tiny 3x5 font, used for ball numbers only. */
struct FontGlyph {
    unsigned char rows[5];
};

#define FONT_GLYPH(ch, r0, r1, r2, r3, r4) \
    case ch: { \
        static const FontGlyph glyph = {{r0, r1, r2, r3, r4}}; \
        return &glyph; \
    }

inline const FontGlyph *fontGlyph(char c)
{
    switch (c) {
    FONT_GLYPH(' ', 0, 0, 0, 0, 0)
    FONT_GLYPH('0', 7, 5, 5, 5, 7)
    FONT_GLYPH('1', 2, 6, 2, 2, 7)
    FONT_GLYPH('2', 7, 1, 7, 4, 7)
    FONT_GLYPH('3', 7, 1, 7, 1, 7)
    FONT_GLYPH('4', 5, 5, 7, 1, 1)
    FONT_GLYPH('5', 7, 4, 7, 1, 7)
    FONT_GLYPH('6', 7, 4, 7, 5, 7)
    FONT_GLYPH('7', 7, 1, 2, 2, 2)
    FONT_GLYPH('8', 7, 5, 7, 5, 7)
    FONT_GLYPH('9', 7, 5, 7, 1, 7)
    FONT_GLYPH('A', 2, 5, 7, 5, 5)
    FONT_GLYPH('B', 6, 5, 6, 5, 6)
    FONT_GLYPH('C', 3, 4, 4, 4, 3)
    FONT_GLYPH('D', 6, 5, 5, 5, 6)
    FONT_GLYPH('E', 7, 4, 6, 4, 7)
    FONT_GLYPH('F', 7, 4, 6, 4, 4)
    FONT_GLYPH('G', 3, 4, 5, 5, 3)
    FONT_GLYPH('H', 5, 5, 7, 5, 5)
    FONT_GLYPH('I', 7, 2, 2, 2, 7)
    FONT_GLYPH('J', 1, 1, 1, 5, 2)
    FONT_GLYPH('K', 5, 5, 6, 5, 5)
    FONT_GLYPH('L', 4, 4, 4, 4, 7)
    FONT_GLYPH('M', 5, 7, 7, 5, 5)
    FONT_GLYPH('N', 5, 7, 7, 7, 5)
    FONT_GLYPH('O', 2, 5, 5, 5, 2)
    FONT_GLYPH('P', 6, 5, 6, 4, 4)
    FONT_GLYPH('Q', 2, 5, 5, 7, 3)
    FONT_GLYPH('R', 6, 5, 6, 5, 5)
    FONT_GLYPH('S', 3, 4, 2, 1, 6)
    FONT_GLYPH('T', 7, 2, 2, 2, 2)
    FONT_GLYPH('U', 5, 5, 5, 5, 7)
    FONT_GLYPH('V', 5, 5, 5, 5, 2)
    FONT_GLYPH('W', 5, 5, 7, 7, 5)
    FONT_GLYPH('X', 5, 5, 2, 5, 5)
    FONT_GLYPH('Y', 5, 5, 2, 2, 2)
    FONT_GLYPH('Z', 7, 1, 2, 4, 7)
    FONT_GLYPH('-', 0, 0, 7, 0, 0)
    FONT_GLYPH('.', 0, 0, 0, 0, 2)
    FONT_GLYPH(':', 0, 2, 0, 2, 0)
    FONT_GLYPH('%', 5, 1, 2, 4, 5)
    FONT_GLYPH('/', 1, 1, 2, 4, 4)
    FONT_GLYPH('>', 4, 2, 1, 2, 4)
    FONT_GLYPH('<', 1, 2, 4, 2, 1)
    FONT_GLYPH('!', 2, 2, 2, 0, 2)
    FONT_GLYPH('?', 7, 1, 3, 0, 2)
    FONT_GLYPH('+', 0, 2, 7, 2, 0)
    FONT_GLYPH('=', 0, 7, 0, 7, 0)
    FONT_GLYPH('*', 5, 2, 7, 2, 5)
    default: {
        static const FontGlyph glyph = {{7, 1, 3, 0, 2}};
        return &glyph;
    }
    }
}

#undef FONT_GLYPH

/* Readable 5x7 font for all UI text. Bit 4 is the leftmost pixel. */
struct UiGlyph {
    unsigned char rows[7];
};

#define UI_GLYPH(ch, a, b, c, d, e, f, g) \
    case ch: { \
        static const UiGlyph glyph = {{a, b, c, d, e, f, g}}; \
        return &glyph; \
    }

inline const UiGlyph *uiFontGlyph(char c)
{
    switch (c) {
    UI_GLYPH(' ', 0, 0, 0, 0, 0, 0, 0)
    UI_GLYPH('0', 0b01110, 0b10001, 0b10001, 0b10101, 0b10001, 0b10001, 0b01110)
    UI_GLYPH('1', 0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110)
    UI_GLYPH('2', 0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111)
    UI_GLYPH('3', 0b11110, 0b00001, 0b00001, 0b01110, 0b00001, 0b00001, 0b11110)
    UI_GLYPH('4', 0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010)
    UI_GLYPH('5', 0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110)
    UI_GLYPH('6', 0b00110, 0b01000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110)
    UI_GLYPH('7', 0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000)
    UI_GLYPH('8', 0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110)
    UI_GLYPH('9', 0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100)
    UI_GLYPH('A', 0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001)
    UI_GLYPH('B', 0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110)
    UI_GLYPH('C', 0b01111, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b01111)
    UI_GLYPH('D', 0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110)
    UI_GLYPH('E', 0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111)
    UI_GLYPH('F', 0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000)
    UI_GLYPH('G', 0b01111, 0b10000, 0b10000, 0b10011, 0b10001, 0b10001, 0b01111)
    UI_GLYPH('H', 0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001)
    UI_GLYPH('I', 0b01110, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110)
    UI_GLYPH('J', 0b00111, 0b00010, 0b00010, 0b00010, 0b00010, 0b10010, 0b01100)
    UI_GLYPH('K', 0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001)
    UI_GLYPH('L', 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111)
    UI_GLYPH('M', 0b10001, 0b11011, 0b10101, 0b10101, 0b10001, 0b10001, 0b10001)
    UI_GLYPH('N', 0b10001, 0b11001, 0b10101, 0b10011, 0b10001, 0b10001, 0b10001)
    UI_GLYPH('O', 0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110)
    UI_GLYPH('P', 0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000)
    UI_GLYPH('Q', 0b01110, 0b10001, 0b10001, 0b10001, 0b10101, 0b10010, 0b01101)
    UI_GLYPH('R', 0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001)
    UI_GLYPH('S', 0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110)
    UI_GLYPH('T', 0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100)
    UI_GLYPH('U', 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110)
    UI_GLYPH('V', 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01010, 0b00100)
    UI_GLYPH('W', 0b10001, 0b10001, 0b10001, 0b10101, 0b10101, 0b11011, 0b10001)
    UI_GLYPH('X', 0b10001, 0b10001, 0b01010, 0b00100, 0b01010, 0b10001, 0b10001)
    UI_GLYPH('Y', 0b10001, 0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100)
    UI_GLYPH('Z', 0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111)
    UI_GLYPH('-', 0b00000, 0b00000, 0b00000, 0b11111, 0b00000, 0b00000, 0b00000)
    UI_GLYPH('.', 0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b00110, 0b00110)
    UI_GLYPH(':', 0b00000, 0b00110, 0b00110, 0b00000, 0b00110, 0b00110, 0b00000)
    UI_GLYPH('%', 0b11001, 0b11010, 0b00010, 0b00100, 0b01000, 0b01011, 0b10011)
    UI_GLYPH('/', 0b00001, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b10000)
    UI_GLYPH('>', 0b10000, 0b01000, 0b00100, 0b00010, 0b00100, 0b01000, 0b10000)
    UI_GLYPH('<', 0b00001, 0b00010, 0b00100, 0b01000, 0b00100, 0b00010, 0b00001)
    UI_GLYPH('!', 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00000, 0b00100)
    UI_GLYPH('?', 0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b00000, 0b00100)
    UI_GLYPH('+', 0b00000, 0b00100, 0b00100, 0b11111, 0b00100, 0b00100, 0b00000)
    UI_GLYPH('=', 0b00000, 0b00000, 0b11111, 0b00000, 0b11111, 0b00000, 0b00000)
    UI_GLYPH('*', 0b00000, 0b10101, 0b01110, 0b11111, 0b01110, 0b10101, 0b00000)
    default: {
        static const UiGlyph glyph = {{0b01110, 0b10001, 0b00001, 0b00010,
                                       0b00100, 0b00000, 0b00100}};
        return &glyph;
    }
    }
}

#undef FONT_GLYPH
#undef UI_GLYPH

#endif
