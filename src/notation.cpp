#include "notation.h"
#include "movegen.h"
#include <algorithm>
#include <cctype>
#include <sstream>

// Forward declaration
static std::string build_ambiguity_message(const std::vector<Move>& candidates,
                                            const BoardState& board);

// ---------------------------------------------------------------------------
// notation.cpp
//
// Parsing pipeline:
//   raw input
//     -> normalize()          strip whitespace, +/#, lowercase working copy
//     -> try_parse_san()      attempt SAN parse -> ParsedToken
//     -> try_parse_uci()      fallback if SAN fails -> ParsedToken
//     -> resolve()            match token against legal moves
//          -> 0 matches  : ILLEGAL
//          -> 1 match    : OK
//          -> 2+ matches : AMBIGUOUS (prompt user)
//
// move_to_san() is the inverse: Move -> SAN string with +/# suffix.
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Internal token — intermediate representation between raw string and Move
// ---------------------------------------------------------------------------
struct ParsedToken {
    PieceType piece      = NO_PIECE;  // NO_PIECE means pawn
    int       from_file  = -1;        // -1 = unspecified (disambiguation hint)
    int       from_rank  = -1;
    int       to_sq      = -1;        // destination square, 0-63
    bool      is_capture = false;
    bool      castle_k   = false;
    bool      castle_q   = false;

    // Promotion
    PieceType promo      = NO_PIECE;

    bool valid = false;
};

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

static char to_lower(char c) { return (char)std::tolower((unsigned char)c); }

static std::string normalize(const std::string& raw) {
    std::string s;
    s.reserve(raw.size());
    for (char c : raw) {
        if (std::isspace((unsigned char)c)) continue;
        s += c;
    }
    // Strip trailing check/checkmate markers — we compute these ourselves
    while (!s.empty() && (s.back() == '+' || s.back() == '#')) {
        s.pop_back();
    }
    return s;
}

static PieceType char_to_piece(char c) {
    switch (std::toupper((unsigned char)c)) {
        case 'N': return KNIGHT;
        case 'B': return BISHOP;
        case 'R': return ROOK;
        case 'Q': return QUEEN;
        case 'K': return KING;
        default:  return NO_PIECE;
    }
}

static char piece_to_char(PieceType t) {
    switch (t) {
        case KNIGHT: return 'N';
        case BISHOP: return 'B';
        case ROOK:   return 'R';
        case QUEEN:  return 'Q';
        case KING:   return 'K';
        default:     return '?';
    }
}

static bool is_file_char(char c) {
    c = to_lower(c);
    return c >= 'a' && c <= 'h';
}

static bool is_rank_char(char c) {
    return c >= '1' && c <= '8';
}

static int file_from_char(char c) { return to_lower(c) - 'a'; }
static int rank_from_char(char c) { return c - '1'; }

// ---------------------------------------------------------------------------
// try_parse_uci  —  e.g. "e2e4", "e7e8q"
// ---------------------------------------------------------------------------
static ParsedToken try_parse_uci(const std::string& s) {
    ParsedToken tok;
    // Must be 4 or 5 chars: <file><rank><file><rank>[promo]
    if (s.size() < 4 || s.size() > 5) return tok;
    if (!is_file_char(s[0]) || !is_rank_char(s[1])) return tok;
    if (!is_file_char(s[2]) || !is_rank_char(s[3])) return tok;

    int from = sq(rank_from_char(s[1]), file_from_char(s[0]));
    int to   = sq(rank_from_char(s[3]), file_from_char(s[2]));
    if (from == to) return tok;

    tok.to_sq      = to;
    tok.from_file  = file_from_char(s[0]);
    tok.from_rank  = rank_from_char(s[1]);

    if (s.size() == 5) {
        tok.promo = char_to_piece(s[4]);
        if (tok.promo == NO_PIECE || tok.promo == KING || tok.promo == PAWN)
            return tok; // invalid promo piece
    }

    tok.valid = true;
    return tok;
}

// ---------------------------------------------------------------------------
// try_parse_san  —  the main parser
//
// Grammar (lenient / case-insensitive piece letters):
//
//   move     ::= castle | piece_move | pawn_move
//   castle   ::= ("O-O-O" | "0-0-0") | ("O-O" | "0-0")    (case-insensitive)
//   piece_move ::= PIECE [file|rank|square] ['x'] file rank ['=' PIECE]
//   pawn_move  ::= [file 'x'] file rank ['=' PIECE]
//   PIECE    ::= K|Q|R|B|N  (case-insensitive)
//
// Disambiguation field is optional. We try to infer from context.
// ---------------------------------------------------------------------------
static ParsedToken try_parse_san(const std::string& raw) {
    ParsedToken tok;

    // Work on a lowercase copy for comparisons, but keep original for
    // piece-letter detection (uppercase = piece, lowercase = file in SAN,
    // but user may type lowercase piece letters in lenient mode)
    std::string s = raw;

    // --- Castling ---
    {
        std::string sl = s;
        for (char& c : sl) c = to_lower(c);
        // Normalise 0-0 / o-o variants
        if (sl == "o-o-o" || sl == "0-0-0") { tok.castle_q = true; tok.valid = true; return tok; }
        if (sl == "o-o"   || sl == "0-0")   { tok.castle_k = true; tok.valid = true; return tok; }
    }

    if (s.empty()) return tok;

    int i = 0; // cursor into s

    // --- Promotion stripping: pull "=X" off the tail first ---
    PieceType promo = NO_PIECE;
    if (s.size() >= 2 && to_lower(s[s.size()-2]) == '=') {
        promo = char_to_piece(s.back());
        if (promo == NO_PIECE || promo == KING || promo == PAWN) return tok;
        s = s.substr(0, s.size() - 2);
    }
    tok.promo = promo;

    // --- Piece letter (optional; absence means pawn) ---
    PieceType piece = NO_PIECE; // NO_PIECE = pawn
    if (!s.empty() && char_to_piece(s[i]) != NO_PIECE) {
        piece = char_to_piece(s[i]);
        i++;
    }
    tok.piece = piece;

    // Remaining string after piece letter should be:
    //   [file][rank][x][file][rank]   (various disambiguation combos)
    // We need to find the destination square — always the last file+rank pair.

    // Strip 'x' (capture indicator) — we detect captures from board state
    std::string rest = s.substr(i);
    {
        std::string no_x;
        for (char c : rest) if (to_lower(c) != 'x') no_x += c;
        // Note whether 'x' was present (sets is_capture hint, but we verify)
        tok.is_capture = (no_x.size() != rest.size());
        rest = no_x;
    }

    // rest is now [disambig][destfile][destrank]
    // destination is always the last two chars
    if (rest.size() < 2) return tok;

    char dest_file_c = rest[rest.size() - 2];
    char dest_rank_c = rest[rest.size() - 1];
    if (!is_file_char(dest_file_c) || !is_rank_char(dest_rank_c)) return tok;

    tok.to_sq = sq(rank_from_char(dest_rank_c), file_from_char(dest_file_c));

    // Anything left before the destination is disambiguation
    std::string disambig = rest.substr(0, rest.size() - 2);
    if (!disambig.empty()) {
        if (disambig.size() == 1) {
            if (is_file_char(disambig[0]))      tok.from_file = file_from_char(disambig[0]);
            else if (is_rank_char(disambig[0])) tok.from_rank = rank_from_char(disambig[0]);
            else return tok; // garbage
        } else if (disambig.size() == 2) {
            // Full from-square given (e.g. pawn move written as "e2e4" in SAN style)
            if (is_file_char(disambig[0]) && is_rank_char(disambig[1])) {
                tok.from_file = file_from_char(disambig[0]);
                tok.from_rank = rank_from_char(disambig[1]);
            } else return tok;
        } else {
            return tok; // too long
        }
    }

    tok.valid = true;
    return tok;
}

// ---------------------------------------------------------------------------
// resolve  —  match a ParsedToken against the legal move list
// ---------------------------------------------------------------------------
static ParsedMove resolve(const ParsedToken& tok, const BoardState& board) {
    ParsedMove result;

    if (!tok.valid) {
        result.result = ParseResult::INVALID;
        result.error  = "Could not parse input as SAN or UCI.";
        return result;
    }

    std::vector<Move> legal = generate_legal_moves(board);
    std::vector<Move> candidates;

    for (const Move& m : legal) {
        // --- Castling ---
        if (tok.castle_k && !(m.flags & CASTLE_K)) continue;
        if (tok.castle_q && !(m.flags & CASTLE_Q)) continue;
        if (tok.castle_k || tok.castle_q) {
            candidates.push_back(m);
            continue;
        }

        // --- Destination square ---
        if (m.to != tok.to_sq) continue;

        // --- Piece type (NO_PIECE in token = pawn) ---
        PieceType expected_piece = (tok.piece == NO_PIECE) ? PAWN : tok.piece;
        if (m.piece != expected_piece) continue;

        // --- Disambiguation: from file ---
        if (tok.from_file >= 0 && file_of(m.from) != tok.from_file) continue;

        // --- Disambiguation: from rank ---
        if (tok.from_rank >= 0 && rank_of(m.from) != tok.from_rank) continue;

        // --- Promotion piece ---
        if (tok.promo != NO_PIECE) {
            if (!m.is_promotion()) continue;
            if (m.promo_piece() != tok.promo) continue;
        } else if (m.is_promotion()) {
            // Promotion move but no promo piece specified — default to queen
            if (m.promo_piece() != QUEEN) continue;
        }

        candidates.push_back(m);
    }

    if (candidates.empty()) {
        result.result = ParseResult::ILLEGAL;
        result.error  = "That move is not legal in the current position.";
        return result;
    }

    if (candidates.size() == 1) {
        result.result = ParseResult::OK;
        result.move   = candidates[0];
        return result;
    }

    // Multiple candidates — ambiguous
    result.result     = ParseResult::AMBIGUOUS;
    result.candidates = candidates;
    result.error      = build_ambiguity_message(candidates, board);
    return result;
}

// Build a helpful error message listing the ambiguous candidates in UCI
static std::string build_ambiguity_message(const std::vector<Move>& candidates,
                                            const BoardState& /* board */) {
    std::ostringstream msg;
    msg << "Ambiguous move. Did you mean: ";
    for (size_t i = 0; i < candidates.size(); i++) {
        if (i > 0) msg << " or ";
        msg << move_to_uci(candidates[i]);
    }
    msg << "? Add a file (e.g. Rae1) or rank (e.g. R1e4) to disambiguate.";
    return msg.str();
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

ParsedMove parse_move(const std::string& input, const BoardState& board) {
    std::string s = normalize(input);

    if (s.empty()) {
        return { Move::null(), ParseResult::INVALID, "Empty input.", {} };
    }

    // Try SAN first
    ParsedToken tok = try_parse_san(s);

    // Fallback to UCI if SAN parse failed
    if (!tok.valid) {
        tok = try_parse_uci(s);
    }

    return resolve(tok, board);
}

// ---------------------------------------------------------------------------
// move_to_san  —  Move -> SAN string (with +/# suffix)
//
// Called BEFORE make_move so we can inspect the position for disambiguation,
// then AFTER a copy of make_move to determine check/checkmate.
// ---------------------------------------------------------------------------
std::string move_to_san(const Move& move, BoardState& board) {
    std::ostringstream san;

    // --- Castling ---
    if (move.flags & CASTLE_K) {
        // Check suffix computed below
        make_move(board, move);
        bool check = is_in_check(board, board.turn);
        bool mate  = check && is_checkmate(board);
        unmake_move(board, move);
        san << "O-O";
        if (mate)       san << '#';
        else if (check) san << '+';
        return san.str();
    }
    if (move.flags & CASTLE_Q) {
        make_move(board, move);
        bool check = is_in_check(board, board.turn);
        bool mate  = check && is_checkmate(board);
        unmake_move(board, move);
        san << "O-O-O";
        if (mate)       san << '#';
        else if (check) san << '+';
        return san.str();
    }

    // --- Piece letter (omit for pawns) ---
    if (move.piece != PAWN) {
        san << piece_to_char(move.piece);
    }

    // --- Disambiguation ---
    // Find all legal moves of the same piece type to the same destination
    std::vector<Move> legal = generate_legal_moves(board);
    std::vector<Move> ambiguous;
    for (const Move& m : legal) {
        if (m.to == move.to && m.piece == move.piece && m.from != move.from) {
            ambiguous.push_back(m);
        }
    }

    if (!ambiguous.empty()) {
        bool file_unique = true;
        bool rank_unique = true;
        for (const Move& m : ambiguous) {
            if (file_of(m.from) == file_of(move.from)) file_unique = false;
            if (rank_of(m.from) == rank_of(move.from)) rank_unique = false;
        }
        if (file_unique) {
            // File alone disambiguates
            san << (char)('a' + file_of(move.from));
        } else if (rank_unique) {
            san << (char)('1' + rank_of(move.from));
        } else {
            // Full square needed (very rare)
            san << sq_to_str(move.from);
        }
    }

    // --- Pawn capture: always include origin file ---
    if (move.piece == PAWN && move.is_capture()) {
        san << (char)('a' + file_of(move.from));
    }

    // --- Capture marker ---
    if (move.is_capture()) san << 'x';

    // --- Destination square ---
    san << sq_to_str(move.to);

    // --- Promotion ---
    if (move.is_promotion()) {
        san << '=' << piece_to_char(move.promo_piece());
    }

    // --- Check / checkmate suffix ---
    make_move(board, move);
    bool check = is_in_check(board, board.turn);
    bool mate  = check && is_checkmate(board);
    unmake_move(board, move);

    if (mate)       san << '#';
    else if (check) san << '+';

    return san.str();
}

std::string move_to_uci(const Move& move) {
    std::string uci = sq_to_str(move.from) + sq_to_str(move.to);
    if (move.is_promotion()) {
        char promo_char = (char)std::tolower((unsigned char)piece_to_char(move.promo_piece()));
        uci += promo_char;
    }
    return uci;
}
