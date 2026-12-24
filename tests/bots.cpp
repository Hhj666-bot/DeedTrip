#include "game.h"
#include <algorithm>
#include <iostream>
#include <string_view>

using namespace rich;

// Exercise debt, rescue and end-of-game decisions across the lobby settings.
static bool mixedGames() {
    std::mt19937 rolls(90210);
    for (auto board : {MapId::Small, MapId::Medium, MapId::Large})
        for (int count = 2; count <= 8; ++count)
            for (int cash : {100, 1000, 10000})
                for (int rate : {0, 3, 10}) {
                    Game g(board, rate, cash);
                    g.limit = 40;
                    for (int i = 0; i < count; ++i) {
                        g.players.push_back({QString::number(i), true, cash});
                        g.players.back().difficulty = Difficulty((i + int(board)) % 3);
                    }
                    for (int steps = 0; g.phase != Phase::Finished; ++steps) {
                        if (steps >= 5000 || !g.act(g.current, g.strategy(), rolls)) {
                            std::cerr << "Stalled game on map " << int(board) << " players " << count
                                      << " cash " << cash << " rate " << rate << "\n";
                            return false;
                        }
                    }
                }
    return true;
}

using Wins = std::array<double, 3>;

static bool separated(const Wins &wins, double gap) {
    const double required = (wins[0] + wins[1] + wins[2]) * gap;
    return wins[1] - wins[0] >= required && wins[2] - wins[1] >= required;
}

// Rotate all six seat assignments under the same per-seat dice sequences.
int main(int argc, char **argv) {
    if (!mixedGames())
        return 1;
    const bool holdout = argc == 2 && std::string_view(argv[1]) == "--holdout";
    const unsigned samples = holdout ? 300 : 100;
    const unsigned offset = holdout ? 10000000 : 0;
    Wins total{};
    bool balanced = true;
    for (int limit : {20, 40}) {
        Wins perLimit{};
        for (int map = 0; map < 3; ++map) {
            Wins wins{};
            for (unsigned seed = 0; seed < samples; ++seed) {
                std::array<int, 3> skills{0, 1, 2};
                do {
                    Game g{MapId(map)};
                    g.limit = limit;
                    std::array<std::mt19937, 3> rolls;
                    for (int i = 0; i < 3; ++i) {
                        rolls[i].seed(offset + 100000 * limit + 1000 * map + seed * 3 + i);
                        g.players.push_back({QString::number(i), true});
                        g.players.back().difficulty = Difficulty(skills[i]);
                    }
                    while (g.phase != Phase::Finished) {
                        const auto action = g.strategy();
                        if (g.revision > 1500 || !g.act(g.current, action, rolls[g.current])) {
                            std::cerr << "Invalid action or stalled game at seed " << seed << " map " << map
                                      << " rounds " << limit << "\n";
                            return 1;
                        }
                    }
                    int best = 0, tied = 0;
                    for (int i = 1; i < 3; ++i)
                        if (g.ranksBefore(i, best))
                            best = i;
                    for (int i = 0; i < 3; ++i)
                        if (!g.ranksBefore(best, i))
                            ++tied;
                    for (int i = 0; i < 3; ++i)
                        if (!g.ranksBefore(best, i))
                            wins[skills[i]] += 1.0 / tied;
                } while (std::next_permutation(skills.begin(), skills.end()));
            }
            std::cout << "map " << map << ", " << limit << " rounds (easy / medium / hard): ";
            for (int i = 0; i < 3; ++i) {
                total[i] += wins[i];
                perLimit[i] += wins[i];
                std::cout << wins[i] << " ";
            }
            std::cout << std::endl;
        }
        // Longer games must not mask a regression in short games.
        if (!separated(perLimit, 0.05)) {
            std::cerr << "Adjacent difficulties are less than 5 percentage points apart at " << limit
                      << " rounds\n";
            balanced = false;
        }
    }
    std::cout << samples * 36 << " games, wins including split ties: " << total[0] << " " << total[1] << " "
              << total[2] << std::endl;
    if (!separated(total, 0.10)) {
        std::cerr << "Adjacent difficulties are less than 10 percentage points apart overall\n";
        balanced = false;
    }
    return balanced ? 0 : 2;
}
