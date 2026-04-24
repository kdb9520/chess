#include "board.h"
#include <iostream>
#include <sstream>
#include <cassert>

// ---------------------------------------------------------------------------
// board.cpp
// ---------------------------------------------------------------------------

// Helper: place a piece on a square
static void place(BoardState& board, int rank, int file, PieceType type, Color color) {
    board.squares[sq(rank, file)] = { type, color };
}

void init_board(BoardState& board) {
    // Clear everything
    for (int i = 0; i < 64; i++) {
        board.squares[i] = EMPTY_SQUARE;
    }

    // Back ranks
    PieceType back_rank[] = { ROOK, KNIGHT, BISHOP, QUEEN, KING, BISHOP, KNIGHT, ROOK };
    for (int file = 0; file < 8; file++) {
        place(board, 0, file, back_rank[file], WHITE);
        place(board, 7, file, back_rank[file], BLACK);
    }

    // Pawns
    for (int file = 0; file < 8; file++) {
        place(board, 1, file, PAWN, WHITE);
        place(board, 6, file, PAWN, BLACK);
    }

    // Game state
    board.turn            = WHITE;
    board.en_passant_sq   = -1;
    board.halfmove_clock  = 0;
    board.fullmove_number = 1;

    // All castling rights start available
    board.castle_rights[CASTLE_WK] = true;
    board.castle_rights[CASTLE_WQ] = true;
    board.castle_rights[CASTLE_BK] = true;
    board.castle_rights[CASTLE_BQ] = true;

    board.history.clear();
    board.position_history.clear();
}

void print_board(const BoardState& board) {
    std::cout << "\n";

    // Print from rank 8 down to rank 1 (Black's side at top)
    for (int rank = 7; rank >= 0; rank--) {
        std::cout << (rank + 1) << "  ";
        for (int file = 0; file < 8; file++) {
            Piece p = board.squares[sq(rank, file)];
            std::cout << piece_char(p) << " ";
        }
        std::cout << "\n";
    }

    // File labels
    std::cout << "\n   a b c d e f g h\n";

    // Turn and game info
    std::cout << "\n   " << (board.turn == WHITE ? "White" : "Black") << " to move";
    if (board.en_passant_sq >= 0) {
        std::cout << "  |  En passant: " << sq_to_str(board.en_passant_sq);
    }
    std::cout << "  |  Move " << board.fullmove_number << "\n\n";
}

// ---------------------------------------------------------------------------
// make_move / unmake_move
// ---------------------------------------------------------------------------

// Saved state for unmake — stored alongside move history
// We push this per-move when make_move is called
struct UndoInfo {
    int  en_passant_sq;
    bool castle_rights[4];
    int  halfmove_clock;
};

// We keep a parallel undo stack alongside board.history
// (board.history stores Move; we need extra state for full unmake)
// Use a simple static stack here — one entry per ply
static std::vector<UndoInfo> undo_stack;

void make_move(BoardState& board, const Move& move) {
    // Save state for unmake
    UndoInfo undo;
    undo.en_passant_sq = board.en_passant_sq;
    for (int i = 0; i < 4; i++) undo.castle_rights[i] = board.castle_rights[i];
    undo.halfmove_clock = board.halfmove_clock;
    undo_stack.push_back(undo);

    // Reset en passant (will be re-set below if double push)
    board.en_passant_sq = -1;

    // Halfmove clock: reset on capture or pawn move, else increment
    if (move.is_capture() || move.piece == PAWN) {
        board.halfmove_clock = 0;
    } else {
        board.halfmove_clock++;
    }

    Color us   = board.turn;
    Color them = (us == WHITE) ? BLACK : WHITE;

    // --- Castling ---
    if (move.is_castle()) {
        int rook_from, rook_to, king_to;
        if (move.flags & CASTLE_K) {
            rook_from = (us == WHITE) ? sq(0,7) : sq(7,7);
            rook_to   = (us == WHITE) ? sq(0,5) : sq(7,5);
            king_to   = (us == WHITE) ? sq(0,6) : sq(7,6);
        } else {
            rook_from = (us == WHITE) ? sq(0,0) : sq(7,0);
            rook_to   = (us == WHITE) ? sq(0,3) : sq(7,3);
            king_to   = (us == WHITE) ? sq(0,2) : sq(7,2);
        }
        board.squares[king_to]   = board.squares[move.from];
        board.squares[move.from] = EMPTY_SQUARE;
        board.squares[rook_to]   = board.squares[rook_from];
        board.squares[rook_from] = EMPTY_SQUARE;
    }
    // --- En passant capture ---
    else if (move.is_en_passant()) {
        board.squares[move.to]   = board.squares[move.from];
        board.squares[move.from] = EMPTY_SQUARE;
        // Remove the captured pawn (it's on a different square than move.to)
        int captured_pawn_sq = move.to + (us == WHITE ? -8 : 8);
        board.squares[captured_pawn_sq] = EMPTY_SQUARE;
    }
    // --- Promotion ---
    else if (move.is_promotion()) {
        board.squares[move.to]   = { move.promo_piece(), us };
        board.squares[move.from] = EMPTY_SQUARE;
    }
    // --- Normal move / capture ---
    else {
        board.squares[move.to]   = board.squares[move.from];
        board.squares[move.from] = EMPTY_SQUARE;
    }

    // --- Double pawn push: set en passant target square ---
    if (move.flags & DOUBLE_PUSH) {
        // En passant target is the square the pawn skipped over
        board.en_passant_sq = move.to + (us == WHITE ? -8 : 8);
    }

    // --- Update castling rights ---
    // Moving the king removes both castling rights for that color
    if (move.piece == KING) {
        if (us == WHITE) {
            board.castle_rights[CASTLE_WK] = false;
            board.castle_rights[CASTLE_WQ] = false;
        } else {
            board.castle_rights[CASTLE_BK] = false;
            board.castle_rights[CASTLE_BQ] = false;
        }
    }
    // Moving or capturing a rook removes the relevant right
    auto revoke_rook_right = [&](int square) {
        if (square == sq(0,0)) board.castle_rights[CASTLE_WQ] = false;
        if (square == sq(0,7)) board.castle_rights[CASTLE_WK] = false;
        if (square == sq(7,0)) board.castle_rights[CASTLE_BQ] = false;
        if (square == sq(7,7)) board.castle_rights[CASTLE_BK] = false;
    };
    revoke_rook_right(move.from);
    revoke_rook_right(move.to);

    // --- Update clocks and turn ---
    if (us == BLACK) board.fullmove_number++;
    board.turn = them;

    // --- Record history ---
    board.history.push_back(move);
    board.position_history.push_back(to_fen(board));
}

void unmake_move(BoardState& board, const Move& move) {
    assert(!undo_stack.empty());
    UndoInfo undo = undo_stack.back();
    undo_stack.pop_back();

    // Restore saved state
    board.en_passant_sq = undo.en_passant_sq;
    for (int i = 0; i < 4; i++) board.castle_rights[i] = undo.castle_rights[i];
    board.halfmove_clock = undo.halfmove_clock;

    // Restore turn (we're going backwards)
    board.turn = (board.turn == WHITE) ? BLACK : WHITE;
    Color us = board.turn;

    if (board.fullmove_number > 1 && us == BLACK) board.fullmove_number--;

    // Pop history
    if (!board.history.empty()) board.history.pop_back();
    if (!board.position_history.empty()) board.position_history.pop_back();

    // --- Undo castling ---
    if (move.is_castle()) {
        int rook_from, rook_to, king_to;
        if (move.flags & CASTLE_K) {
            rook_from = (us == WHITE) ? sq(0,7) : sq(7,7);
            rook_to   = (us == WHITE) ? sq(0,5) : sq(7,5);
            king_to   = (us == WHITE) ? sq(0,6) : sq(7,6);
        } else {
            rook_from = (us == WHITE) ? sq(0,0) : sq(7,0);
            rook_to   = (us == WHITE) ? sq(0,3) : sq(7,3);
            king_to   = (us == WHITE) ? sq(0,2) : sq(7,2);
        }
        board.squares[move.from] = board.squares[king_to];
        board.squares[king_to]   = EMPTY_SQUARE;
        board.squares[rook_from] = board.squares[rook_to];
        board.squares[rook_to]   = EMPTY_SQUARE;
    }
    // --- Undo en passant ---
    else if (move.is_en_passant()) {
        board.squares[move.from] = board.squares[move.to];
        board.squares[move.to]   = EMPTY_SQUARE;
        int captured_pawn_sq = move.to + (us == WHITE ? -8 : 8);
        board.squares[captured_pawn_sq] = { PAWN, (us == WHITE) ? BLACK : WHITE };
    }
    // --- Undo promotion ---
    else if (move.is_promotion()) {
        board.squares[move.from] = { PAWN, us };
        board.squares[move.to]   = (move.captured != NO_PIECE)
                                    ? Piece{ move.captured, (us == WHITE) ? BLACK : WHITE }
                                    : EMPTY_SQUARE;
    }
    // --- Undo normal move / capture ---
    else {
        board.squares[move.from] = board.squares[move.to];
        board.squares[move.to]   = (move.captured != NO_PIECE)
                                    ? Piece{ move.captured, (us == WHITE) ? BLACK : WHITE }
                                    : EMPTY_SQUARE;
    }
}

// ---------------------------------------------------------------------------
// FEN
// ---------------------------------------------------------------------------

std::string to_fen(const BoardState& board) {
    std::ostringstream fen;

    // Piece placement
    for (int rank = 7; rank >= 0; rank--) {
        int empty = 0;
        for (int file = 0; file < 8; file++) {
            Piece p = board.squares[sq(rank, file)];
            if (is_empty(p)) {
                empty++;
            } else {
                if (empty > 0) { fen << empty; empty = 0; }
                fen << piece_char(p);
            }
        }
        if (empty > 0) fen << empty;
        if (rank > 0) fen << '/';
    }

    // Turn
    fen << ' ' << (board.turn == WHITE ? 'w' : 'b');

    // Castling rights
    fen << ' ';
    bool any = false;
    if (board.castle_rights[CASTLE_WK]) { fen << 'K'; any = true; }
    if (board.castle_rights[CASTLE_WQ]) { fen << 'Q'; any = true; }
    if (board.castle_rights[CASTLE_BK]) { fen << 'k'; any = true; }
    if (board.castle_rights[CASTLE_BQ]) { fen << 'q'; any = true; }
    if (!any) fen << '-';

    // En passant
    fen << ' ';
    if (board.en_passant_sq >= 0) fen << sq_to_str(board.en_passant_sq);
    else fen << '-';

    // Clocks
    fen << ' ' << board.halfmove_clock << ' ' << board.fullmove_number;

    return fen.str();
}

bool from_fen(BoardState& board, const std::string& fen) {
    // Clear board
    for (int i = 0; i < 64; i++) board.squares[i] = EMPTY_SQUARE;
    board.history.clear();
    board.position_history.clear();
    board.en_passant_sq = -1;
    for (int i = 0; i < 4; i++) board.castle_rights[i] = false;

    std::istringstream ss(fen);
    std::string token;

    // Piece placement
    ss >> token;
    int rank = 7, file = 0;
    for (char c : token) {
        if (c == '/') { rank--; file = 0; }
        else if (c >= '1' && c <= '8') { file += c - '0'; }
        else {
            Color color = isupper(c) ? WHITE : BLACK;
            char lc = tolower(c);
            PieceType type = NO_PIECE;
            if      (lc == 'p') type = PAWN;
            else if (lc == 'n') type = KNIGHT;
            else if (lc == 'b') type = BISHOP;
            else if (lc == 'r') type = ROOK;
            else if (lc == 'q') type = QUEEN;
            else if (lc == 'k') type = KING;
            else return false;
            board.squares[sq(rank, file)] = { type, color };
            file++;
        }
    }

    // Turn
    ss >> token;
    board.turn = (token == "w") ? WHITE : BLACK;

    // Castling
    ss >> token;
    for (char c : token) {
        if      (c == 'K') board.castle_rights[CASTLE_WK] = true;
        else if (c == 'Q') board.castle_rights[CASTLE_WQ] = true;
        else if (c == 'k') board.castle_rights[CASTLE_BK] = true;
        else if (c == 'q') board.castle_rights[CASTLE_BQ] = true;
    }

    // En passant
    ss >> token;
    board.en_passant_sq = (token == "-") ? -1 : str_to_sq(token);

    // Clocks
    if (!(ss >> board.halfmove_clock >> board.fullmove_number)) {
        board.halfmove_clock  = 0;
        board.fullmove_number = 1;
    }

    return true;
}
