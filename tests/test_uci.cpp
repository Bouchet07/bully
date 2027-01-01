#include "uci.hpp"

#include "movegen.hpp"
#include "position.hpp"

#include <gtest/gtest.h>

#include <array>
#include <format>
#include <sstream>
#include <string>
#include <string_view>

namespace bully {
namespace {

TEST(UciTest, EngineBannerContainsMetadata) {
    EXPECT_FALSE(EngineVersion.empty());
    EXPECT_EQ(engine_banner(), std::format("Bully {} by Diego Bouchet", EngineVersion));
}

TEST(UciTest, ParseUciMoveHandlesSpecialMoves) {
    Position pos;
    const Move e4 = parse_uci_move(pos, "e2e4");
    EXPECT_EQ(e4, Move::make(Square::E2, Square::E4));
    EXPECT_TRUE(parse_uci_move(pos, "e2e5").is_none());

    ASSERT_TRUE(pos.set_fen("r3k2r/6P1/8/8/8/8/8/R3K2R w KQkq - 0 1"));
    const Move castle = parse_uci_move(pos, "e1g1");
    EXPECT_TRUE(castle.is_castling());

    const Move promo = parse_uci_move(pos, "g7h8Q");
    EXPECT_TRUE(promo.is_promotion());
    EXPECT_EQ(promo.promotion_type(), PieceType::Queen);
}

TEST(UciTest, HandshakePositionAndGoProduceLegalMove) {
    std::istringstream in("uci\n"
                          "isready\n"
                          "ucinewgame\n"
                          "position startpos moves e2e4 e7e5\n"
                          "go\n"
                          "quit\n");
    std::ostringstream out;

    uci_loop(in, out);
    const std::string text = out.str();

    EXPECT_NE(text.find(std::format("id name Bully {}\n", EngineVersion)), std::string::npos);
    EXPECT_NE(text.find("id author Diego Bouchet\n"), std::string::npos);
    EXPECT_NE(text.find("uciok\n"), std::string::npos);
    EXPECT_NE(text.find("readyok\n"), std::string::npos);

    const std::size_t bm_pos = text.find("bestmove ");
    ASSERT_NE(bm_pos, std::string::npos);
    const std::size_t eol = text.find('\n', bm_pos);
    const std::string bestmove_str = text.substr(bm_pos + 9, eol - (bm_pos + 9));

    // Verify returned move is strictly legal after 1. e4 e5
    Position expected_pos;
    ASSERT_TRUE(expected_pos.make_move(parse_uci_move(expected_pos, "e2e4")));
    ASSERT_TRUE(expected_pos.make_move(parse_uci_move(expected_pos, "e7e5")));
    const Move parsed = parse_uci_move(expected_pos, bestmove_str);
    EXPECT_FALSE(parsed.is_none());
}

TEST(UciTest, PositionFenDiagnosticsAndCheckmateBestmove) {
    // Fool's mate checkmated position -> 0 legal moves -> bestmove 0000
    std::istringstream in(
        "position fen rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3\n"
        "d\n"
        "go\n"
        "position startpos\n"
        "perft 2\n"
        "bench 1\n"
        "quit\n");
    std::ostringstream out;

    uci_loop(in, out);
    const std::string text = out.str();

    EXPECT_NE(text.find("In check: yes\n"), std::string::npos);
    EXPECT_NE(text.find("bestmove 0000\n"), std::string::npos);
    EXPECT_NE(text.find("Nodes searched: 400\n"), std::string::npos);
    EXPECT_NE(text.find("Bench: 30 positions (depth 1)\n"), std::string::npos);
}

TEST(UciTest, CliBenchAndPerftArguments) {
    std::ostringstream out;
    constexpr std::array<std::string_view, 2> Args{"bench", "1"};
    EXPECT_EQ(run_cli_args(Args, out), 0);
    EXPECT_NE(out.str().find(" nodes "), std::string::npos);
    EXPECT_NE(out.str().find(" nps\n"), std::string::npos);
}

TEST(UciTest, GoDepthReportsMateScoreAndBestMove) {
    std::istringstream in(
        "position fen r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4\n"
        "go depth 2\n"
        "quit\n");
    std::ostringstream out;

    uci_loop(in, out);
    const std::string text = out.str();

    EXPECT_NE(text.find("score mate 1 "), std::string::npos);
    EXPECT_NE(text.find("bestmove h5f7\n"), std::string::npos);
}

}  // namespace
}  // namespace bully
