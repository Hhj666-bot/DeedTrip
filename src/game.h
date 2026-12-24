#pragma once
#include <QStringList>
#include <array>
#include <vector>
#include <random>

namespace rich {
constexpr int MaxSeats = 8;
constexpr int DefaultCash = 1000, CashStep = 100, MaxCash = 10000;
constexpr bool validCash(int n) {
    return n >= CashStep && n <= MaxCash && n % CashStep == 0;
}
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
    QStringList countries; // Indexed by the city's group on this map.
    std::vector<Tile> tiles;
    int size() const { return int(tiles.size()); }
    int jail() const { return columns - 1; }
    const Tile &operator[](int i) const { return tiles[i]; }
};
const Board &layout(MapId id);
enum class Difficulty { Easy, Medium, Hard };
constexpr bool validDifficulty(int value) {
    return value >= int(Difficulty::Easy) && value <= int(Difficulty::Hard);
}
struct Player {
    QString name;
    bool bot = false;
    int cash = DefaultCash;
    int position = 0;
    bool skip = false;
    int principal = 0;
    int assetVersion = 0;
    bool out = false;
    Difficulty difficulty = Difficulty::Medium;
    int nextOfferRound = 0;
};
struct Bundle {
    int cash = 0;
    QList<int> lots;
};
struct Trade {
    int from = -1, to = -1;
    Bundle give, want;
    int id = 0;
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
enum class Phase { Roll, Decide, End, Finished, Rescue };
enum class Action { Roll, Invest, End, Borrow, Repay, Sell, AutoSell };
struct Game {
    std::vector<Player> players;
    std::vector<Deed> deeds;
    Game(MapId id = MapId::Medium, int rate = DefaultRate, int cash = DefaultCash)
        : deeds(layout(id).size()), interestRate(rate), startingCash(cash), mapId(id) {}
    int interestRate, startingCash;
    int interest(int principal) const { return principal * interestRate / 100; }
    const Board &map() const { return layout(mapId); }
    int size() const { return int(deeds.size()); }
    int current = 0, round = 1, limit = 20, dice = 0, revision = 0;
    Phase phase = Phase::Roll;
    QStringList log;
    QString result;
    int count(int seat, Kind kind) const;
    int assets(int seat) const;
    int cost(int pos) const { return map()[pos].price + map()[pos].build * deeds[pos].level; }
    int resale(int pos) const { return cost(pos) * 70 / 100; }
    QList<Trade> trades;
    bool validTrade(const Trade &t) const;
    bool propose(Trade t);
    bool answer(int actor, int id, bool accept);
    void invalidateOffers(int seat);
    bool ranksBefore(int a, int b) const;
    CitySet citySet(int pos) const;
    int rent(int pos) const;
    int offer() const;
    bool canInvest() const;
    bool canBank(int seat, Action action, int amount) const;
    Action strategy() const;
    bool requestTrade(int id);
    void record(const QString &line);
    bool act(int seat, Action action, std::mt19937 &random, int amount = LoanStep);

  private:
    MapId mapId;
    int liquidation(int seat) const;
    bool acceptsTrade(const Game &after, int seat, int rival) const;
    void updateAssets(int seat);
    bool actImpl(int seat, Action action, std::mt19937 &random, int amount);
    void land(int roll, int event);
    void describeOffer();
    void bankrupt(int seat);
    bool protect(int seat);
    bool settling = false;
    void resume();
    void chargeInterest();
    void next(bool interestPaid = false);
    void finish();
};
} // namespace rich
