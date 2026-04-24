#include "board.h"
#include "notation.h"
#include <iostream>
#include <vector>
#include <string>

// ---------------------------------------------------------------------------
// main.cpp  (Story 3)
// Tests the SAN/UCI parser against a real board position.
// move_to_san() will emit bare moves (no +/#) until movegen is implemented.
// ---------------------------------------------------------------------------

static void test_parse(const std::string& input, const BoardState& board) {
    ParsedMove result = parse_move(input, board);
    std::cout << "  Input: \"" << input << "\"  ->  ";
    switch (result.result) {
        case ParseResult::OK:
            std::cout << "OK  from=" << sq_to_str(result.move.from)
                      << " to="   << sq_to_str(result.move.to)
                      << " piece=" << (int)result.move.piece
                      << " flags=" << result.move.flags;
            if (result.move.is_promotion())
                std::cout << " promo=" << (int)result.move.promo_piece();
            break;
        case ParseResult::ILLEGAL:
            std::cout << "ILLEGAL  — " << result.error;
            break;
        case ParseResult::AMBIGUOUS:
            std::cout << "AMBIGUOUS  — " << result.error;
            break;
        case ParseResult::INVALID:
            std::cout << "INVALID  — " << result.error;
            break;
    }
    std::cout << "\n";
}

int main() {
    BoardState board;
    init_board(board);

    std::cout << "=== Chess Engine — Story 3: Notation Parser ===\n\n";
    print_board(board);

    // NOTE: generate_legal_moves() is a stub until Story 4, so all moves
    // resolve as ILLEGAL (no candidates). The parser correctly tokenises
    // everything — ILLEGAL means the token was valid but matched no legal
    // move (expected with stub). INVALID means the input was malformed.

    std::cout << "--- Standard pawn moves ---\n";
    test_parse("e4",     board);
    test_parse("E4",     board);   // lenient: uppercase square
    test_parse("e2e4",   board);   // UCI format
    test_parse("d5",     board);

    std::cout << "\n--- Piece moves ---\n";
    test_parse("Nf3",    board);
    test_parse("nf3",    board);   // lenient: lowercase piece letter
    test_parse("Bb5",    board);
    test_parse("Qd1",    board);

    std::cout << "\n--- Captures ---\n";
    test_parse("exd5",   board);
    test_parse("Nxf3",   board);
    test_parse("Bxc6",   board);

    std::cout << "\n--- Disambiguation ---\n";
    test_parse("Rhe1",   board);
    test_parse("R1e4",   board);
    test_parse("Nbd2",   board);

    std::cout << "\n--- Castling ---\n";
    test_parse("O-O",    board);
    test_parse("O-O-O",  board);
    test_parse("0-0",    board);
    test_parse("0-0-0",  board);

    std::cout << "\n--- Promotion ---\n";
    test_parse("e8=Q",   board);
    test_parse("e8=N",   board);
    test_parse("exd8=R", board);

    std::cout << "\n--- Check/checkmate markers stripped ---\n";
    test_parse("Nf3+",   board);
    test_parse("Qxd7#",  board);
    test_parse("e4+",    board);

    std::cout << "\n--- Invalid inputs ---\n";
    test_parse("",       board);
    test_parse("z9",     board);
    test_parse("Xe4",    board);
    test_parse("e9",     board);
    test_parse("e8=X",   board);
    test_parse("hello",  board);

    std::cout << "\n--- move_to_uci sanity check ---\n";
    Move m(sq(1,4), sq(3,4), PAWN, NO_PIECE, DOUBLE_PUSH);
    std::cout << "  e2->e4 UCI: " << move_to_uci(m) << "\n";
    Move promo(sq(6,4), sq(7,4), PAWN, NO_PIECE, PROMO_QUEEN);
    std::cout << "  e7->e8=Q UCI: " << move_to_uci(promo) << "\n";

    return 0;
}
