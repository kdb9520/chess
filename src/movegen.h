#pragma once

#include "board.h"
#include "move.h"
#include <vector>

// ---------------------------------------------------------------------------
// movegen.h
// Legal move generation — implemented fully in Story 4/5/6.
// Declared here so notation.cpp can call it for move validation and
// disambiguation resolution.
// ---------------------------------------------------------------------------

// Generate all legal moves for the side to move in the given position.
// "Legal" means pseudo-legal moves filtered for self-check.
// (Full implementation in Story 4-6; stub provided for Story 3 compilation.)
std::vector<Move> generate_legal_moves(const BoardState& board);

// Is the given side's king currently in check?
bool is_in_check(const BoardState& board, Color color);

// Is this position checkmate for the side to move?
bool is_checkmate(const BoardState& board);

// Is this position stalemate for the side to move?
bool is_stalemate(const BoardState& board);
