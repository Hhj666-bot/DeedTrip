#pragma once
#include <QStringList>
#include <array>
#include <vector>
#include <random>

namespace rich {
constexpr int MaxSeats = 8;
constexpr int LoanLimit = 1000, LoanStep = 100, DefaultRate = 3, MaxRate = 10;
constexpr bool validRate(int rate) {
    return rate >= 0 && rate <= MaxRate;
}
enum class MapId { Small, Medium, Large };
inline bool validMap(int id) {
    return id >= int(MapId::Small) && id <= int(MapId::Large);
}
enum class Kind { Start, City, Airport, Utility, Treasure, Chance, Tax, Luxury, Visit, Holiday, Detain };
struct Tile {
    QString name;
    Kind kind;
    int price = 0;
    int group = -1;
    int build = 0;
    std::array<int, 6> rates{};
    QString description() const;
    QString label() const { return kind == Kind::Airport ? name + "机场" : name; }
};
struct Board {
    MapId id;
    QString name;
    QString recommended;
    int columns, rows;
    QStringList countries; // Indexed by a city's color group on this map.
    std::vector<Tile> tiles;
    int size() const { return int(tiles.size()); }
    int jail() const { return columns - 1; }
    const Tile &operator[](int i) const { return tiles[i]; }
};
const Board &layout(MapId id);
struct Player {
    QString name;
    bool bot = false;
    int cash = 1000;
    int position = 0;
    bool skip = false;
    int principal = 0;
};
struct Deed {
    int owner = -1;
    int level = 0;
};
struct CitySet {
    int held = 0, total = 0;
    int bonusPercent() const { return total == 4 ? 30 : total == 3 ? 20 : 0; }
    bool complete() const { return held == total && bonusPercent() > 0; }
    int rent(int base) const;
};
enum class Phase { Roll, Decide, End, Finished };
enum class Action { Roll, Invest, End, Borrow, Repay };
struct Game {
    std::vector<Player> players;
    std::vector<Deed> deeds;
    Game(MapId id = MapId::Medium, int rate = DefaultRate)
        : deeds(layout(id).size()), interestRate(rate), mapId(id) {}
    int interestRate;
    int interest(int principal) const { return principal * interestRate / 100; }
    const Board &map() const { return layout(mapId); }
    int size() const { return int(deeds.size()); }
    int current = 0, round = 1, limit = 20, dice = 0, revision = 0;
    Phase phase = Phase::Roll;
    QStringList log;
    QString result;
    int count(int seat, Kind kind) const;
    int assets(int seat) const;
    bool ranksBefore(int a, int b) const;
    CitySet citySet(int pos) const;
    int rent(int pos) const;
    int offer() const;
    bool canInvest() const;
    bool canBank(int seat, Action action, int amount) const;
    Action strategy() const;
    void record(const QString &line);
    bool act(int seat, Action action, std::mt19937 &random, int amount = LoanStep);

  private:
    MapId mapId;
    void land(int roll, int event);
    void describeOffer();
    void bankrupt(int seat);
    void chargeInterest();
    void next();
    void finish();
};
} // namespace rich
