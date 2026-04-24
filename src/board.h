#pragma once

#include "piece.h"
#include "move.h"
#include <vector>
#include <string>

// ---------------------------------------------------------------------------
// board.h
// The central game state. Passed by reference to every subsystem —
// move generator, engine, game loop, PGN writer, network layer.
//
// Design goals:
//   - No heap allocation in the hot path (squares is a plain array)
//   - make_move / unmake_move mutate in place for engine search performance
//   - All state needed for full chess legality is here
// ---------------------------------------------------------------------------

// Castling right indices into castle_rights[]
enum CastleRight {
    CASTLE_WK = 0,   // White kingside
    CASTLE_WQ = 1,   // White queenside
    CASTLE_BK = 2,   // Black kingside
    CASTLE_BQ = 3,   // Black queenside
};

// Starting squares for kings and rooks — used by castling logic
static const int WK_START  = sq(0, 4);   // e1
static const int BK_START  = sq(7, 4);   // e8
static const int WR_K_START = sq(0, 7);  // h1 (kingside rook)
static const int WR_Q_START = sq(0, 0);  // a1 (queenside rook)
static const int BR_K_START = sq(7, 7);  // h8
static const int BR_Q_START = sq(7, 0);  // a8

struct BoardState {
    // --- Core board ---
    // Flat 8x8 array. Index: rank*8 + file. a1=0, h1=7, a8=56, h8=63.
    Piece squares[64];

    // --- Turn ---
    Color turn;             // whose move it is

    // --- En passant ---
    int en_passant_sq;      // target square behind a double-pushed pawn, -1 if none

    // --- Castling rights ---
    bool castle_rights[4];  // indexed by CastleRight enum

    // --- Move clocks ---
    int halfmove_clock;     // increments each ply, resets on capture or pawn move (50-move rule)
    int fullmove_number;    // increments after Black's move

    // --- Move history ---
    // Stores every move made. Used for PGN output, repetition detection,
    // undo (Story 14), and network transmission (Story 15).
    std::vector<Move> history;

    // --- Position history ---
    // FEN strings of positions after each move — used for threefold repetition.
    // Populated by make_move, checked by is_threefold_repetition().
    std::vector<std::string> position_history;
};

// ---------------------------------------------------------------------------
// board.cpp interface
// ---------------------------------------------------------------------------

// Set board to the standard chess starting position
void init_board(BoardState& board);

// Print the board to stdout in ASCII
// White pieces: uppercase (R N B Q K P)
// Black pieces: lowercase (r n b q k p)
// Empty squares: .
// Includes rank/file labels and turn indicator
void print_board(const BoardState& board);

// Apply a move to the board state (updates squares, turn, clocks, en passant,
// castling rights, history). Used by game loop and engine search.
void make_move(BoardState& board, const Move& move);

// Reverse a move (restores full board state). Used by engine search to unwind.
// Requires the move to carry captured piece and flags — which Move always does.
void unmake_move(BoardState& board, const Move& move);

// Generate a FEN string for the current position (used for repetition detection
// and PGN headers)
std::string to_fen(const BoardState& board);

// Load a position from a FEN string (used by PGN loader and testing)
bool from_fen(BoardState& board, const std::string& fen);
