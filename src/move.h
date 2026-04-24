#pragma once

#include "piece.h"
#include <string>

// ---------------------------------------------------------------------------
// move.h
// The Move struct carries everything needed for make/unmake during engine
// search, SAN generation for PGN, and network transmission.
// ---------------------------------------------------------------------------

// Bitfield flags — a move can have multiple flags set (e.g. CAPTURE | PROMO_QUEEN)
enum MoveFlag : int {
    QUIET        = 0,
    CAPTURE      = 1 << 0,
    DOUBLE_PUSH  = 1 << 1,   // pawn advances two squares
    EN_PASSANT   = 1 << 2,   // en passant capture
    CASTLE_K     = 1 << 3,   // kingside castle
    CASTLE_Q     = 1 << 4,   // queenside castle
    PROMO_KNIGHT = 1 << 5,
    PROMO_BISHOP = 1 << 6,
    PROMO_ROOK   = 1 << 7,
    PROMO_QUEEN  = 1 << 8,
};

// Promotion mask — check if any promo flag is set
static const int PROMOTION_MASK = PROMO_KNIGHT | PROMO_BISHOP | PROMO_ROOK | PROMO_QUEEN;

struct Move {
    int       from;       // 0–63 square index (rank*8 + file)
    int       to;         // 0–63 square index
    PieceType piece;      // moving piece type (redundant but avoids board lookups)
    PieceType captured;   // NO_PIECE if not a capture — needed for unmake
    int       flags;      // bitfield of MoveFlag

    // Default: invalid/null move
    Move()
        : from(-1), to(-1), piece(NO_PIECE), captured(NO_PIECE), flags(QUIET) {}

    Move(int from, int to, PieceType piece, PieceType captured = NO_PIECE, int flags = QUIET)
        : from(from), to(to), piece(piece), captured(captured), flags(flags) {}

    bool is_valid()     const { return from >= 0 && to >= 0; }
    bool is_capture()   const { return flags & CAPTURE; }
    bool is_castle()    const { return flags & (CASTLE_K | CASTLE_Q); }
    bool is_promotion() const { return flags & PROMOTION_MASK; }
    bool is_en_passant()const { return flags & EN_PASSANT; }

    // Promotion piece type extracted from flags
    PieceType promo_piece() const {
        if (flags & PROMO_QUEEN)  return QUEEN;
        if (flags & PROMO_ROOK)   return ROOK;
        if (flags & PROMO_BISHOP) return BISHOP;
        if (flags & PROMO_KNIGHT) return KNIGHT;
        return NO_PIECE;
    }

    // Null move sentinel — used by engine search
    static Move null() { return Move(); }
};

// ---------------------------------------------------------------------------
// Square index helpers — used everywhere, defined here to avoid circular deps
// ---------------------------------------------------------------------------

// Convert rank (0–7) and file (0–7) to square index
inline int sq(int rank, int file) { return rank * 8 + file; }

// Extract rank and file from square index
inline int rank_of(int square) { return square / 8; }
inline int file_of(int square) { return square % 8; }

// Convert square index to algebraic string e.g. 0 -> "a1", 63 -> "h8"
inline std::string sq_to_str(int square) {
    if (square < 0 || square > 63) return "--";
    std::string s;
    s += (char)('a' + file_of(square));
    s += (char)('1' + rank_of(square));
    return s;
}

// Convert algebraic string to square index e.g. "e4" -> 28
inline int str_to_sq(const std::string& s) {
    if (s.size() < 2) return -1;
    int file = s[0] - 'a';
    int rank = s[1] - '1';
    if (file < 0 || file > 7 || rank < 0 || rank > 7) return -1;
    return sq(rank, file);
}

// Is the square index on the board?
inline bool on_board(int square) { return square >= 0 && square < 64; }

// Is the (rank, file) pair on the board?
inline bool on_board(int rank, int file) {
    return rank >= 0 && rank < 8 && file >= 0 && file < 8;
}
