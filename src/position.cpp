#include "position.hpp"

#include <charconv>
#include <cstdlib>
#include <format>

namespace bully {

namespace {

consteval std::array<CastlingRights, 64> build_castling_mask() noexcept {
    std::array<CastlingRights, 64> mask{};
    mask.fill(CastlingRights::All);
    mask[to_index(Square::A1)] &= ~CastlingRights::WhiteQueenside;
    mask[to_index(Square::E1)] &= ~CastlingRights::WhiteBoth;
    mask[to_index(Square::H1)] &= ~CastlingRights::WhiteKingside;
    mask[to_index(Square::A8)] &= ~CastlingRights::BlackQueenside;
    mask[to_index(Square::E8)] &= ~CastlingRights::BlackBoth;
    mask[to_index(Square::H8)] &= ~CastlingRights::BlackKingside;
    return mask;
}

inline constexpr auto CastlingMask = build_castling_mask();

[[nodiscard]] constexpr Piece char_to_piece(char ch) noexcept {
    switch (ch) {
        case 'P':
            return Piece::WhitePawn;
        case 'N':
            return Piece::WhiteKnight;
        case 'B':
            return Piece::WhiteBishop;
        case 'R':
            return Piece::WhiteRook;
        case 'Q':
            return Piece::WhiteQueen;
        case 'K':
            return Piece::WhiteKing;
        case 'p':
            return Piece::BlackPawn;
        case 'n':
            return Piece::BlackKnight;
        case 'b':
            return Piece::BlackBishop;
        case 'r':
            return Piece::BlackRook;
        case 'q':
            return Piece::BlackQueen;
        case 'k':
            return Piece::BlackKing;
        default:
            return Piece::None;
    }
}

[[nodiscard]] constexpr char piece_to_char(Piece p) noexcept {
    constexpr std::array<char, to_index(Piece::Count)> Chars{
        '.', 'P', 'N', 'B', 'R', 'Q', 'K', '.', '.', 'p', 'n', 'b', 'r', 'q', 'k', '.',
    };
    return Chars[to_index(p)];
}

[[nodiscard]] std::string_view next_token(std::string_view& input) noexcept {
    while (!input.empty() && input.front() == ' ') {
        input.remove_prefix(1);
    }
    const std::size_t pos = input.find(' ');
    if (pos == std::string_view::npos) {
        const std::string_view tok = input;
        input = {};
        return tok;
    }
    const std::string_view tok = input.substr(0, pos);
    input.remove_prefix(pos + 1);
    return tok;
}

}  // namespace

Position::Position() {
    const bool ok = set_fen(StartFen);
    assert(ok);
    (void)ok;
}

void Position::clear() noexcept {
    board_.fill(Piece::None);
    piece_bb_.fill(0ULL);
    color_bb_.fill(0ULL);
    ply_ = 0;
    history_[0] = StateInfo{};
    side_to_move_ = Color::White;
    fullmove_number_ = 1;
}

void Position::put_piece(Piece p, Square sq) noexcept {
    assert(p != Piece::None && is_valid_square(sq));
    assert(board_[to_index(sq)] == Piece::None);
    const Bitboard bb = square_bb(sq);
    board_[to_index(sq)] = p;
    piece_bb_[to_index(p)] |= bb;
    color_bb_[to_index(color_of(p))] |= bb;
}

void Position::remove_piece(Square sq) noexcept {
    assert(is_valid_square(sq));
    const Piece p = board_[to_index(sq)];
    assert(p != Piece::None);
    const Bitboard bb = square_bb(sq);
    board_[to_index(sq)] = Piece::None;
    piece_bb_[to_index(p)] &= ~bb;
    color_bb_[to_index(color_of(p))] &= ~bb;
}

void Position::move_piece(Square from, Square to) noexcept {
    assert(is_valid_square(from) && is_valid_square(to));
    const Piece p = board_[to_index(from)];
    assert(p != Piece::None);
    assert(board_[to_index(to)] == Piece::None);
    const Bitboard from_to = square_bb(from) ^ square_bb(to);
    board_[to_index(from)] = Piece::None;
    board_[to_index(to)] = p;
    piece_bb_[to_index(p)] ^= from_to;
    color_bb_[to_index(color_of(p))] ^= from_to;
}

bool Position::set_fen(std::string_view fen) {
    clear();

    const std::string_view placement = next_token(fen);
    const std::string_view active = next_token(fen);
    const std::string_view castling_tok = next_token(fen);
    const std::string_view ep_tok = next_token(fen);
    const std::string_view halfmove_tok = next_token(fen);
    const std::string_view fullmove_tok = next_token(fen);

    if (placement.empty() || active.empty() || castling_tok.empty() || ep_tok.empty()) {
        return false;
    }

    int rank = 7;
    int file = 0;
    for (const char ch : placement) {
        if (ch == '/') {
            if (file != 8 || rank == 0) {
                return false;
            }
            --rank;
            file = 0;
        } else if (ch >= '1' && ch <= '8') {
            file += (ch - '0');
            if (file > 8) {
                return false;
            }
        } else {
            const Piece p = char_to_piece(ch);
            if (p == Piece::None || file >= 8) {
                return false;
            }
            put_piece(p, make_square(static_cast<File>(file), static_cast<Rank>(rank)));
            ++file;
        }
    }
    if (rank != 0 || file != 8) {
        return false;
    }

    if (popcount(pieces(Color::White, PieceType::King)) != 1 ||
        popcount(pieces(Color::Black, PieceType::King)) != 1) {
        return false;
    }

    if (active == "w") {
        side_to_move_ = Color::White;
    } else if (active == "b") {
        side_to_move_ = Color::Black;
    } else {
        return false;
    }

    CastlingRights cr = CastlingRights::None;
    if (castling_tok != "-") {
        for (const char ch : castling_tok) {
            switch (ch) {
                case 'K':
                    cr |= CastlingRights::WhiteKingside;
                    break;
                case 'Q':
                    cr |= CastlingRights::WhiteQueenside;
                    break;
                case 'k':
                    cr |= CastlingRights::BlackKingside;
                    break;
                case 'q':
                    cr |= CastlingRights::BlackQueenside;
                    break;
                default:
                    return false;
            }
        }
    }
    history_[0].castling = cr;

    if (ep_tok != "-") {
        const Square ep = parse_square(ep_tok);
        if (!is_valid_square(ep) || (rank_of(ep) != Rank::R3 && rank_of(ep) != Rank::R6)) {
            return false;
        }
        history_[0].ep_square = ep;
    }

    if (!halfmove_tok.empty()) {
        int hm = 0;
        const auto [ptr, ec] =
            std::from_chars(halfmove_tok.data(), halfmove_tok.data() + halfmove_tok.size(), hm);
        if (ec != std::errc{} || ptr != halfmove_tok.data() + halfmove_tok.size() || hm < 0) {
            return false;
        }
        history_[0].halfmove_clock = hm;
    }

    if (!fullmove_tok.empty()) {
        int fm = 1;
        const auto [ptr, ec] =
            std::from_chars(fullmove_tok.data(), fullmove_tok.data() + fullmove_tok.size(), fm);
        if (ec != std::errc{} || ptr != fullmove_tok.data() + fullmove_tok.size() || fm < 1) {
            return false;
        }
        fullmove_number_ = fm;
    }

    return true;
}

std::string Position::to_fen() const {
    std::string out;
    out.reserve(80);

    for (int r = 7; r >= 0; --r) {
        int empty = 0;
        for (int f = 0; f < 8; ++f) {
            const Piece p = piece_on(make_square(static_cast<File>(f), static_cast<Rank>(r)));
            if (p == Piece::None) {
                ++empty;
            } else {
                if (empty > 0) {
                    out.push_back(static_cast<char>('0' + empty));
                    empty = 0;
                }
                out.push_back(piece_to_char(p));
            }
        }
        if (empty > 0) {
            out.push_back(static_cast<char>('0' + empty));
        }
        if (r > 0) {
            out.push_back('/');
        }
    }

    out += (side_to_move_ == Color::White) ? " w " : " b ";

    const CastlingRights cr = castling_rights();
    if (cr == CastlingRights::None) {
        out.push_back('-');
    } else {
        if (has_castling(cr, CastlingRights::WhiteKingside)) {
            out.push_back('K');
        }
        if (has_castling(cr, CastlingRights::WhiteQueenside)) {
            out.push_back('Q');
        }
        if (has_castling(cr, CastlingRights::BlackKingside)) {
            out.push_back('k');
        }
        if (has_castling(cr, CastlingRights::BlackQueenside)) {
            out.push_back('q');
        }
    }

    out += std::format(" {} {} {}", square_to_string(ep_square()), halfmove_clock(),
                       fullmove_number());
    return out;
}

std::string Position::pretty() const {
    std::string out;
    out.reserve(512);
    out += "\n  +---+---+---+---+---+---+---+---+\n";
    for (int r = 7; r >= 0; --r) {
        out += std::format("{} |", r + 1);
        for (int f = 0; f < 8; ++f) {
            const Piece p = piece_on(make_square(static_cast<File>(f), static_cast<Rank>(r)));
            const char ch = (p == Piece::None) ? ' ' : piece_to_char(p);
            out += std::format(" {} |", ch);
        }
        out += "\n  +---+---+---+---+---+---+---+---+\n";
    }
    out += "    a   b   c   d   e   f   g   h\n\n";
    out += std::format("FEN: {}\n", to_fen());
    out += std::format("Side to move: {}\n", side_to_move_ == Color::White ? "White" : "Black");
    out += std::format("In check: {}\n", in_check() ? "yes" : "no");
    return out;
}

bool Position::is_square_attacked(Square sq, Color by) const noexcept {
    assert(is_valid_square(sq));
    if ((pawn_attacks(~by, sq) & pieces(by, PieceType::Pawn)) != 0ULL) {
        return true;
    }
    if ((knight_attacks(sq) & pieces(by, PieceType::Knight)) != 0ULL) {
        return true;
    }
    if ((king_attacks(sq) & pieces(by, PieceType::King)) != 0ULL) {
        return true;
    }
    const Bitboard occ = pieces();
    const Bitboard queens = pieces(by, PieceType::Queen);
    if ((bishop_attacks(sq, occ) & (pieces(by, PieceType::Bishop) | queens)) != 0ULL) {
        return true;
    }
    if ((rook_attacks(sq, occ) & (pieces(by, PieceType::Rook) | queens)) != 0ULL) {
        return true;
    }
    return false;
}

bool Position::make_move(Move m) noexcept {
    assert(!m.is_none());
    assert(ply_ + 1 < MaxGamePly);

    const Color us = side_to_move_;
    const Color them = ~us;
    const Square from = m.from();
    const Square to = m.to();
    const Piece moving = piece_on(from);
    assert(moving != Piece::None && color_of(moving) == us);

    const StateInfo& prev = history_[ply_];
    StateInfo& next = history_[ply_ + 1];
    next.castling = prev.castling & CastlingMask[to_index(from)] & CastlingMask[to_index(to)];
    next.ep_square = Square::None;
    next.halfmove_clock = prev.halfmove_clock + 1;
    next.captured_piece = Piece::None;

    if (m.is_en_passant()) {
        const int ep_offset = (us == Color::White) ? -8 : 8;
        const auto cap_sq =
            static_cast<Square>(static_cast<int>(std::to_underlying(to)) + ep_offset);
        next.captured_piece = piece_on(cap_sq);
        next.halfmove_clock = 0;
        remove_piece(cap_sq);
        move_piece(from, to);
    } else if (m.is_castling()) {
        move_piece(from, to);
        switch (to) {
            case Square::G1:
                move_piece(Square::H1, Square::F1);
                break;
            case Square::C1:
                move_piece(Square::A1, Square::D1);
                break;
            case Square::G8:
                move_piece(Square::H8, Square::F8);
                break;
            case Square::C8:
                move_piece(Square::A8, Square::D8);
                break;
            default:
                assert(false);
                break;
        }
    } else {
        const Piece target = piece_on(to);
        if (target != Piece::None) {
            assert(color_of(target) == them);
            next.captured_piece = target;
            next.halfmove_clock = 0;
            remove_piece(to);
        }

        if (type_of(moving) == PieceType::Pawn) {
            next.halfmove_clock = 0;
            const int diff = static_cast<int>(std::to_underlying(to)) -
                             static_cast<int>(std::to_underlying(from));
            if (diff == 16 || diff == -16) {
                next.ep_square =
                    static_cast<Square>((std::to_underlying(from) + std::to_underlying(to)) / 2U);
            }
        }

        if (m.is_promotion()) {
            remove_piece(from);
            put_piece(make_piece(us, m.promotion_type()), to);
        } else {
            move_piece(from, to);
        }
    }

    ++ply_;
    if (us == Color::Black) {
        ++fullmove_number_;
    }
    side_to_move_ = them;

    if (is_square_attacked(king_square(us), them)) {
        unmake_move(m);
        return false;
    }
    return true;
}

void Position::unmake_move(Move m) noexcept {
    assert(!m.is_none());
    assert(ply_ > 0);

    side_to_move_ = ~side_to_move_;
    const Color us = side_to_move_;
    if (us == Color::Black) {
        --fullmove_number_;
    }

    const Piece captured = history_[ply_].captured_piece;
    --ply_;

    const Square from = m.from();
    const Square to = m.to();

    if (m.is_en_passant()) {
        move_piece(to, from);
        const int ep_offset = (us == Color::White) ? -8 : 8;
        const auto cap_sq =
            static_cast<Square>(static_cast<int>(std::to_underlying(to)) + ep_offset);
        put_piece(captured, cap_sq);
    } else if (m.is_castling()) {
        switch (to) {
            case Square::G1:
                move_piece(Square::F1, Square::H1);
                break;
            case Square::C1:
                move_piece(Square::D1, Square::A1);
                break;
            case Square::G8:
                move_piece(Square::F8, Square::H8);
                break;
            case Square::C8:
                move_piece(Square::D8, Square::A8);
                break;
            default:
                assert(false);
                break;
        }
        move_piece(to, from);
    } else if (m.is_promotion()) {
        remove_piece(to);
        put_piece(make_piece(us, PieceType::Pawn), from);
        if (captured != Piece::None) {
            put_piece(captured, to);
        }
    } else {
        move_piece(to, from);
        if (captured != Piece::None) {
            put_piece(captured, to);
        }
    }
}

}  // namespace bully
