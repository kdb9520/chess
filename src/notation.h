#pragma once

#include "board.h"
#include "move.h"
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// notation.h
// Parses player input into Move structs and converts Move structs back to
// SAN strings for display, PGN output, and move history.
//
// Input formats accepted (lenient mode):
//   SAN:  e4, Nf3, exd5, O-O, O-O-O, e8=Q, Rhe1, R1e4, Nxf3+, Qxd7#
//   UCI:  e2e4, e7e8q  (fallback when SAN parse fails)
//
// Check/checkmate markers (+/#) are accepted in input but never required.
// The engine computes check/mate state independently.
// ---------------------------------------------------------------------------

// Result of a parse attempt
enum class ParseResult {
    OK,            // Move parsed and resolved to exactly one legal move
    AMBIGUOUS,     // Input matched multiple legal moves — need disambiguation
    ILLEGAL,       // Input parsed but move is not legal in this position
    INVALID,       // Input could not be parsed at all
};

struct ParsedMove {
    Move        move;           // valid when result == OK
    ParseResult result;
    std::string error;          // human-readable explanation on failure

    // Candidates populated when result == AMBIGUOUS
    std::vector<Move> candidates;
};

// ---------------------------------------------------------------------------
// Primary interface
// ---------------------------------------------------------------------------

// Parse a player input string into a Move, validated against the current
// board position. Handles SAN and UCI formats, case-insensitive.
ParsedMove parse_move(const std::string& input, const BoardState& board);

// Convert a Move to its SAN string in the context of a board position
// (before the move is made). Adds + or # suffix based on resulting position.
// Used for move history display and PGN output.
std::string move_to_san(const Move& move, BoardState& board);

// Convert a Move to UCI format (e.g. "e2e4", "e7e8q")
std::string move_to_uci(const Move& move);
