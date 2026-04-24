#pragma once

// ---------------------------------------------------------------------------
// piece.h
// Core piece types and colors. Everything in the engine is built on these.
// ---------------------------------------------------------------------------

enum PieceType {
    PAWN   = 0,
    KNIGHT = 1,
    BISHOP = 2,
    ROOK   = 3,
    QUEEN  = 4,
    KING   = 5,
    NO_PIECE = 6
};

enum Color {
    WHITE    = 0,
    BLACK    = 1,
    NO_COLOR = 2
};

// A piece is just a type + color. Two bytes, no heap allocation, no vtable.
struct Piece {
    PieceType type;
    Color     color;
};

// Convenience constants
static const Piece EMPTY_SQUARE = { NO_PIECE, NO_COLOR };

// Helpers
inline bool is_empty(Piece p)               { return p.type == NO_PIECE; }
inline bool is_color(Piece p, Color c)      { return p.color == c; }
inline bool is_type(Piece p, PieceType t)   { return p.type == t; }

// Standard material values (centipawns) — used by the engine in Story 9
inline int piece_value(PieceType t) {
    static const int values[] = { 100, 320, 330, 500, 900, 20000, 0 };
    return values[t];
}

// ASCII character for display — uppercase = White, lowercase = Black
inline char piece_char(Piece p) {
    static const char chars[] = { 'P', 'N', 'B', 'R', 'Q', 'K', '.' };
    char c = chars[p.type];
    if (p.color == BLACK) c = c - 'A' + 'a'; // lowercase for black
    return c;
}
