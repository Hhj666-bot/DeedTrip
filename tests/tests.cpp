#include "session.h"
#include "finder.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QSet>
#include <QThread>
#include <algorithm>
#include <iostream>
#include <cstdlib>
using namespace rich;

#define CHECK(test)                                                                                          \
    do {                                                                                                     \
        if (!(test)) {                                                                                       \
            std::cerr << __LINE__ << " failed: " << #test << std::endl;                                      \
            std::exit(1);                                                                                    \
        }                                                                                                    \
    } while (false)
static std::mt19937 rng{123};
Game fresh() {
    Game g;
    g.players = {{"a"}, {"b"}};
    return g;
}
void land(Game &g, int tile) {
    auto copy = rng;
    int dice = std::uniform_int_distribution<int>(1, 6)(copy);
    g.players[g.current].position = (tile + g.size() - dice) % g.size();
    CHECK(g.act(g.current, Action::Roll, rng));
}
void countrySets() {
    for (auto id : {MapId::Small, MapId::Medium, MapId::Large}) {
        Game g(id);
        g.players = {{"a"}, {"b", true}};
        const auto &board = g.map();
        CHECK(board.countries.size() == (id == MapId::Small ? 5 : id == MapId::Medium ? 7 : 8));
        QSet<QString> cities, countries;
        for (int group = 0; group < board.countries.size(); ++group) {
            CHECK(!board.countries[group].isEmpty() && !countries.contains(board.countries[group]));
            countries.insert(board.countries[group]);
            std::vector<int> members;
            for (int i = 0; i < g.size(); ++i) {
                const auto &tile = board[i];
                if (tile.kind != Kind::City || tile.group != group)
                    continue;
                CHECK(!cities.contains(tile.name));
                cities.insert(tile.name);
                members.push_back(i);
                g.deeds[i].owner = 1;
            }
            CHECK(members.size() == 3 || members.size() == 4);
            const int percent = members.size() == 3 ? 20 : 30;
            for (int pos : members) {
                CHECK(g.citySet(pos).complete() && g.citySet(pos).bonusPercent() == percent);
                for (int level = 0; level <= 5; ++level) {
                    g.deeds[pos].level = level;
                    int base = board[pos].rates[level];
                    CHECK(g.rent(pos) == std::max(base + 1, qRound(base * (100 + percent) / 100.0)));
                }
            }
            g.deeds[members.back()] = {0, 0};
            for (int pos : members)
                CHECK(!g.citySet(pos).complete() && g.rent(pos) == board[pos].rates[g.deeds[pos].level]);
        }
        CHECK(cities.size() == (id == MapId::Small ? 17 : id == MapId::Medium ? 22 : 31));
    }

    auto g = fresh();
    g.deeds[34] = {0, 0};
    g.deeds[37] = {0, 1};
    g.deeds[35] = {0, 0};
    CHECK(g.rent(37) == 175 && g.rent(39) == 0);
    land(g, 39);
    CHECK(g.result.contains("集齐美国") && g.result.contains("20%"));
    CHECK(g.act(0, Action::Invest, rng) && g.log.last().contains("20%"));
    CHECK(g.rent(34) == 34 && g.rent(37) == 210 && g.rent(39) == 60 && g.rent(35) == 25);
    CHECK(g.act(0, Action::End, rng));
    land(g, 37);
    CHECK(g.players[1].cash == 790 && g.players[0].cash == 810);
    CHECK(g.act(1, Action::End, rng));
    land(g, 39);
    CHECK(g.result == "租金 $60  →  $240");
    CHECK(g.act(0, Action::Invest, rng) && g.rent(39) == 240 && !g.log.last().contains("集齐"));
    g.deeds[18] = g.deeds[19] = g.deeds[21] = g.deeds[23] = {1, 1};
    CHECK(g.rent(18) == 91 && g.rent(39) == 240);
    CHECK(g.act(0, Action::End, rng));
    g.players[1].cash = 30;
    land(g, 39);
    CHECK(g.players[0].cash == 850 && g.players[1].cash == -210);
    CHECK(g.phase == Phase::Rescue && g.act(1, Action::Sell, rng, 18));
    CHECK(!g.citySet(19).complete() && g.rent(18) == 0);
    CHECK(g.phase == Phase::Rescue && g.act(1, Action::Borrow, rng));
    CHECK(g.phase == Phase::End && g.players[1].cash == 86);

    Game large(MapId::Large);
    large.players = {{"a", true}, {"b"}};
    for (int pos : {45, 46, 49})
        large.deeds[pos] = {0, 0};
    CHECK(large.rent(46) == 35);
    land(large, 51);
    CHECK(large.result.contains("30%") && large.strategy() == Action::Invest);
    CHECK(large.act(0, large.strategy(), rng) && large.rent(46) == 46);
    CHECK(large.act(0, Action::End, rng));
    land(large, 46);
    CHECK(large.players[1].cash == 954 && large.players[0].cash == 646);
}
void loans() {
    auto g = fresh();
    CHECK(g.interestRate == 3 && g.interest(300) == 9);
    for (int rate = 0; rate <= 10; ++rate) {
        auto round = fresh();
        round.interestRate = rate;
        round.players[0].principal = 300;
        round.current = 1;
        round.phase = Phase::End;
        CHECK(round.act(1, Action::End, rng));
        CHECK(round.players[0].cash == 1000 - 3 * rate);
        CHECK(round.log.join(" ").contains("银行利息") == (rate > 0));
    }
    g.interestRate = 10;
    for (int amount : {-100, 0, 1, 150, 1100, 2147483647})
        CHECK(!g.act(0, Action::Borrow, rng, amount));
    CHECK(!g.act(1, Action::Borrow, rng) && !g.act(0, Action::Repay, rng));
    CHECK(g.revision == 0 && g.act(0, Action::Borrow, rng, 1000));
    CHECK(!g.act(0, Action::Borrow, rng) && !g.act(0, Action::Repay, rng, 150));
    CHECK(g.assets(0) == 1000 && g.players[0].cash == 2000 && g.phase == Phase::Roll);
    CHECK(g.act(0, Action::Repay, rng, 400));
    CHECK(g.players[0].principal == 600 && g.assets(0) == 1000);
    land(g, 12);
    CHECK(g.act(0, Action::End, rng));
    CHECK(g.act(0, Action::Repay, rng, 300) && g.current == 1 && g.phase == Phase::Roll);
    CHECK(!g.act(0, Action::Repay, rng, 400));
    land(g, 12);
    g.players[0].skip = true;
    CHECK(g.act(1, Action::End, rng) && g.current == 1 && g.round == 2);
    CHECK(g.players[0].cash == 1270 && g.players[0].principal == 300);
    land(g, 12);
    CHECK(g.act(1, Action::End, rng) && g.round == 3);
    CHECK(g.players[0].cash == 1240 && g.act(0, Action::Repay, rng, 300));
    CHECK(g.players[0].cash == 940 && g.assets(0) == 940 && !g.players[0].principal);

    g = fresh();
    g.players[0].cash = 399;
    land(g, 39);
    CHECK(!g.canInvest() && g.result.contains("银行"));
    const int die = g.dice;
    CHECK(g.act(0, Action::Borrow, rng) && g.canInvest() && !g.result.contains("不足"));
    CHECK(g.act(0, Action::Repay, rng) && !g.canInvest());
    CHECK(g.act(0, Action::Borrow, rng) && g.dice == die && g.act(0, Action::Invest, rng));
    CHECK(g.assets(0) == 399 && g.players[0].cash == 99 && !g.act(0, Action::Repay, rng));
    CHECK(g.act(0, Action::Borrow, rng) && g.phase == Phase::End && !g.act(0, Action::Invest, rng));

    g = fresh();
    g.players[0].cash = 390;
    g.deeds[34].owner = g.deeds[37].owner = 0;
    land(g, 39);
    CHECK(g.strategy() == Action::Borrow && g.act(0, g.strategy(), rng));
    CHECK(g.strategy() == Action::Invest && g.act(0, g.strategy(), rng));
    CHECK(g.rent(39) == 60 && g.strategy() == Action::End);

    // Final interest is simultaneous. A bankrupt seat cannot outrank a survivor with negative equity.
    g = fresh();
    g.interestRate = 10;
    g.limit = 1;
    g.players.push_back({"c"});
    g.players[0].principal = g.players[1].principal = g.players[2].principal = 500;
    g.players[0].cash = 1;
    g.players[0].principal = 1000;
    g.players[1].cash = 80;
    g.players[2].cash = 60;
    g.deeds[1] = {0, 0};
    g.current = 2;
    g.phase = Phase::End;
    CHECK(g.act(2, Action::End, rng) && g.phase == Phase::Finished);
    CHECK(g.players[0].out && !g.players[0].principal && g.deeds[1].owner == -1);
    CHECK(g.assets(1) == -470 && g.assets(2) == -490 && g.ranksBefore(1, 0));
    CHECK(g.result == "b 获胜" && !g.act(2, Action::Borrow, rng) && !g.act(1, Action::Repay, rng));
    g = fresh();
    g.interestRate = 10;
    g.players[0].cash = g.players[1].cash = 9;
    g.players[0].principal = g.players[1].principal = 1000;
    g.current = 1;
    g.phase = Phase::End;
    CHECK(g.act(1, Action::End, rng) && g.phase == Phase::Finished && g.result.contains("平局"));
}
void rules() {
    auto g = fresh();
    CHECK(!g.act(1, Action::Roll, rng));
    CHECK(!g.act(0, Action::End, rng));
    CHECK(!g.act(0, Action::Invest, rng));
    land(g, 39);
    CHECK(!g.act(0, Action::Roll, rng));
    CHECK(g.act(0, Action::Invest, rng));
    CHECK(g.players[0].cash == 600 && g.assets(0) == 1000);
    CHECK(!g.act(0, Action::Invest, rng));
    CHECK(g.act(0, Action::End, rng));
    land(g, 39);
    CHECK(g.players[1].cash == 950 && g.players[0].cash == 650);
    CHECK(g.act(1, Action::End, rng));
    land(g, 39);
    CHECK(g.act(0, Action::Invest, rng) && g.rent(39) == 200);
    g = fresh();
    g.players[0].cash = 400;
    land(g, 39);
    CHECK(g.act(0, Action::Invest, rng) && !g.players[0].out && g.players[0].cash == 0);
    g = fresh();
    land(g, 0);
    CHECK(g.players[0].cash == 1300);
    g = fresh();
    land(g, 32);
    CHECK(g.players[0].skip && g.players[0].position == g.map().jail());
    CHECK(g.act(0, Action::End, rng));
    land(g, 12);
    CHECK(g.act(1, Action::End, rng) && g.current == 1 && g.round == 2);
    g = fresh();
    g.deeds[10] = {1, 0};
    g.deeds[28] = {1, 0};
    land(g, 10);
    CHECK(g.players[0].cash == 1000 - g.dice * 10);
    g = fresh();
    g.deeds[5] = {1, 0};
    g.deeds[15] = {1, 0};
    g.deeds[39] = {0, 4};
    g.players[0].cash = 30;
    land(g, 15);
    CHECK(g.phase == Phase::Rescue && g.players[1].cash == 1050);
    CHECK(g.act(0, Action::Sell, rng, 39) && g.deeds[39].owner == -1 && g.players[0].cash == 820);
    CHECK(g.act(g.current, Action::End, rng) && g.current == 1);
    for (auto map : {MapId::Small, MapId::Medium, MapId::Large}) {
        const auto &b = layout(map);
        CHECK(b.size() == 2 * (b.columns + b.rows - 2));
        CHECK(b[0].kind == Kind::Start && b[b.jail()].kind == Kind::Visit);
        CHECK(b[b.size() / 2].kind == Kind::Holiday && b[b.size() / 2 + b.jail()].kind == Kind::Detain);
        g = Game(map);
        g.players = {{"a"}, {"b"}};
        land(g, b.size() / 2 + b.jail());
        CHECK(g.players[0].position == b.jail() && g.players[0].skip);
        g = Game(map);
        g.players = {{"a"}, {"b"}};
        land(g, 0);
        CHECK(g.players[0].cash == 1300);
        for (int i = 0; i < b.size(); ++i) {
            auto &tile = b[i];
            if (tile.kind == Kind::City)
                CHECK(tile.group >= 0 && tile.group < b.countries.size() && tile.rates[5] > 0);
        }
    }
    for (int i = 0; i < 630; ++i) {
        g = Game(MapId(i % 3));
        for (int j = 0; j < 2 + i % 7; ++j)
            g.players.push_back({QString::number(j)});
        while (g.phase != Phase::Finished) {
            CHECK(!g.players[g.current].out && g.revision < 1600 && g.players[g.current].position < g.size());
            CHECK(g.act(g.current, g.strategy(), rng));
            for (auto d : g.deeds)
                CHECK(d.owner < 0 || (!g.players[d.owner].out && d.level <= 5));
        }
    }
}
template <class F> bool until(F f, int limit = 3000) {
    QElapsedTimer t;
    t.start();
    while (!f() && t.elapsed() < limit) {
        QCoreApplication::processEvents();
        QThread::msleep(1);
    }
    return f();
}
void botDecisions() {
    using enum Difficulty;
    auto g = fresh();
    auto &p = g.players[0];
    p.bot = true;
    g.phase = Phase::Decide;
    p.difficulty = Easy;
    p.position = 1;
    CHECK(g.strategy() == Action::Invest);
    p.position = 5;
    CHECK(g.strategy() == Action::End);
    p.difficulty = Medium;
    CHECK(g.strategy() == Action::Invest);
    p.cash = 500;
    CHECK(g.strategy() == Action::End);
    p.difficulty = Hard;
    CHECK(g.strategy() == Action::Invest);
    p.cash = 475;
    p.position = 39;
    p.difficulty = Easy;
    CHECK(g.strategy() == Action::End);
    p.difficulty = Medium;
    CHECK(g.strategy() == Action::Invest);
    p.cash = 350;
    CHECK(g.strategy() == Action::End);
    p.position = 5;
    p.cash = 150;
    g.players[1].position = 10;
    g.deeds[15] = {0, 0};
    p.difficulty = Hard;
    CHECK(g.strategy() == Action::Borrow);
    g.interestRate = 10;
    CHECK(g.strategy() == Action::End);
    g.interestRate = 3;
    g.limit = 1;
    CHECK(g.strategy() == Action::Borrow); // Another player can still reach the existing airport.
    g.players[1].position = 16;
    CHECK(g.strategy() == Action::End);
    g.players[1].position = 2;
    CHECK(g.strategy() == Action::Borrow);
    g.deeds[15] = {};
    g.limit = 20;
    g.phase = Phase::Rescue;
    p.principal = LoanLimit;
    p.cash = -10;
    for (int pos : {1, 3, 6, 8})
        g.deeds[pos] = {0, 0};
    CHECK(g.strategy() == Action::AutoSell && g.act(0, g.strategy(), rng));
    CHECK(g.deeds[8].owner == -1 && g.citySet(1).complete());

    for (auto difficulty : {Easy, Medium, Hard}) {
        auto match = fresh();
        match.players[1].bot = true;
        match.players[1].difficulty = difficulty;
        match.deeds[34] = {1, 0};
        match.deeds[37] = {1, 0};
        match.deeds[39] = {0, 0};
        CHECK(!match.requestTrade(1));
        match.round = 3;
        if (difficulty == Easy) {
            CHECK(!match.requestTrade(1));
            CHECK(!match.propose({1, 0, {440, {}}, {0, {39}}, 1}));
            CHECK(match.propose({0, 1, {320, {}}, {0, {34}}, 1}) && match.deeds[34].owner == 0);
            continue;
        }
        CHECK(match.requestTrade(1) && match.trades.size() == 1 && match.trades.front().from == 1);
        CHECK(!match.answer(1, 1, true) && match.answer(0, 1, false));
        match.round = 6;
        CHECK(!match.requestTrade(2));
        match.round = 7;
        CHECK(match.requestTrade(2) && match.answer(0, 2, true));
        CHECK(match.players[0].cash == 1440 && match.citySet(39).complete());
    }

    // A premium for a second airport cannot pay off with two turns left and nobody nearby.
    auto late = fresh();
    late.players[1].bot = true;
    late.players[1].difficulty = Hard;
    late.players[0].position = 20;
    late.deeds[5] = {0, 0};
    late.deeds[15] = {1, 0};
    late.round = late.limit - 1;
    CHECK(!late.requestTrade(1));
    late.players[1].difficulty = Medium;
    CHECK(late.requestTrade(1) && late.answer(0, 1, false));
    ++late.round;
    late.players[0].nextOfferRound = late.players[1].nextOfferRound = 0;
    CHECK(!late.requestTrade(2));

    // A second bidder cannot bypass the human's cooldown, even after a rejection.
    auto busy = fresh();
    busy.round = 3;
    busy.players[1].bot = true;
    busy.players.push_back({"c", true});
    for (int i = 0; i < 3; ++i)
        busy.deeds[5 + i * 10] = {i, 0};
    CHECK(busy.requestTrade(1) && busy.answer(0, 1, false));
    busy.round = 6;
    CHECK(!busy.requestTrade(2));
    busy.round = 7;
    CHECK(busy.requestTrade(2));
    CHECK(busy.act(0, Action::Borrow, rng) && busy.trades.empty());
}
void botNetwork() {
    using enum Difficulty;
    Session host, guest;
    CHECK(host.host(0, 20));
    host.setBots(3);
    host.setDifficulty(0, Easy);
    host.setDifficulty(2, Hard);
    host.setDifficulty(1, Difficulty(7));
    host.setMap(MapId::Small);
    guest.join("127.0.0.1", host.address.section(' ', -1).toUShort());
    CHECK(until([&] { return guest.seat == 1; }));
    guest.setDifficulty(0, Hard);
    CHECK(guest.game.players[2].difficulty == Easy && guest.game.players[3].difficulty == Medium &&
          guest.game.players[4].difficulty == Hard);
    host.setDifficulty(1, Hard);
    CHECK(until([&] { return guest.game.players[3].difficulty == Hard; }));
    host.setMap(MapId::Medium);
    host.start();
    host.setDifficulty(1, Easy);
    CHECK(until([&] { return guest.playing && guest.game.players[3].difficulty == Hard; }));
    host.game.round = 4;
    host.game.phase = Phase::End;
    host.game.deeds[34] = {3, 0};
    host.game.deeds[37] = {3, 0};
    host.game.deeds[39] = {1, 0};
    host.play(Action::End);
    CHECK(until([&] { return guest.game.trades.size() == 1; }));
    auto bid = guest.game.trades.front();
    CHECK(bid.from == 3 && bid.to == 1 && guest.myTurn());
    guest.answer(1, bid.id, true);
    CHECK(until([&] { return guest.game.deeds[39].owner == 3 && guest.game.trades.isEmpty(); }));
    host.start();
    CHECK(until([&] {
        return guest.game.round == 1 && guest.game.players[2].difficulty == Easy &&
               guest.game.players[3].difficulty == Hard;
    }));
}
void trading() {
    auto g = fresh();
    g.players.push_back({"third"});
    g.deeds[1] = {0, 3};
    g.deeds[3] = {0, 1};
    g.deeds[5] = {1, 0};
    Trade t{0, 1, {125, {1, 3}}, {50, {5}}, 1};
    CHECK(!g.propose({0, 0, {20, {}}, {}, 1}));
    CHECK(!g.propose({0, 1, {-1, {}}, {}, 1}));
    CHECK(!g.propose({0, 1, {1001, {}}, {}, 1}));
    CHECK(!g.propose({0, 1, {0, {1, 1}}, {}, 1}));
    CHECK(!g.propose({0, 1, {0, {5}}, {}, 1}));
    CHECK(!g.propose({0, 1, {0, {-1}}, {}, 1}));
    CHECK(g.propose(t) && !g.answer(0, 1, true) && !g.answer(2, 1, true));
    CHECK(g.answer(1, 1, false) && g.deeds[1].owner == 0 && g.players[0].cash == 1000);
    CHECK(g.propose(t));
    CHECK(g.propose({2, 1, {100, {}}, {0, {5}}, 2}));
    CHECK(g.act(0, Action::Borrow, rng) && g.trades.size() == 1 && !g.answer(1, 1, true));
    CHECK(g.propose(t) && g.answer(1, 1, true) && !g.answer(1, 2, true));
    CHECK(g.players[0].cash == 1025 && g.players[1].cash == 1075 && g.deeds[5].owner == 0);
    CHECK(g.deeds[1].owner == 1 && g.deeds[3].owner == 1 && g.deeds[1].level == 3);
    CHECK(g.resale(1) == 147 && !g.act(0, Action::Sell, rng, 1));
    CHECK(g.propose({1, 2, {0, {1}}, {100, {}}, 6}));
    CHECK(g.act(1, Action::Sell, rng, 1) && g.players[1].cash == 1222 && !g.deeds[1].level);
    CHECK(!g.answer(2, 6, true) && g.trades.empty());
    CHECK(!g.act(1, Action::Sell, rng, 1));
    g = fresh();
    g.players[1].bot = true;
    for (int pos : {34, 37, 39})
        g.deeds[pos] = {1, 0};
    CHECK(g.propose({0, 1, {400, {}}, {0, {39}}, 4}) && g.deeds[39].owner == 1);
    CHECK(g.propose({0, 1, {700, {}}, {0, {39}}, 5}) && g.deeds[39].owner == 0);
    CHECK(!g.citySet(34).complete() && g.trades.empty());
    g = fresh();
    CHECK(g.propose({0, 1, {1, {}}, {}, 7}) && g.propose({0, 1, {2, {}}, {}, 8}));
    CHECK(!g.answer(1, 7, true) && g.answer(1, 8, true) && g.players[1].cash == 1002);
    g.deeds[1] = {0, 1};
    g.players[0].position = 1;
    g.phase = Phase::Decide;
    CHECK(g.propose({0, 1, {0, {1}}, {}, 9}) && g.answer(1, 9, true) && g.phase == Phase::End);
}
void rescue() {
    auto g = fresh();
    g.deeds[39] = {1, 0};
    g.players[0].cash = 50;
    land(g, 39);
    CHECK(g.players[0].cash == 0 && !g.players[0].out && g.phase == Phase::End);
    CHECK(g.act(0, Action::End, rng) && g.current == 1);
    g = fresh();
    g.deeds[39] = {1, 1};
    g.players[0].cash = 100;
    land(g, 39);
    CHECK(g.players[0].cash == -100 && g.phase == Phase::Rescue);
    CHECK(!g.act(0, Action::End, rng) && !g.act(1, Action::Borrow, rng));
    CHECK(g.act(0, Action::Borrow, rng) && g.players[0].cash == 0 && g.phase == Phase::Rescue);
    CHECK(g.act(0, Action::Borrow, rng) && g.players[0].cash == 100 && g.phase == Phase::End);
    g = fresh();
    g.deeds[39] = {1, 5};
    g.players[0].cash = 10;
    land(g, 39);
    CHECK(g.players[1].cash == 3000 && g.players[0].out && g.phase == Phase::Finished);
    g = fresh();
    g.players[0].principal = 1000;
    g.players[0].cash = 10;
    g.players[1].principal = 500;
    g.players[1].cash = 10;
    g.deeds[5] = {0, 0};
    g.phase = Phase::End;
    g.current = 1;
    CHECK(g.act(1, Action::End, rng) && g.phase == Phase::Rescue && g.current == 0);
    CHECK(g.act(0, g.strategy(), rng) && g.current == 1 && g.phase == Phase::Rescue);
    CHECK(g.act(1, Action::Borrow, rng) && g.phase == Phase::Roll && g.round == 2 && g.current == 0);
    CHECK(g.players[0].cash == 120 && g.players[1].cash == 95);
    g = fresh();
    g.limit = 1;
    g.players[0].cash = 0;
    g.players[0].principal = 1000;
    g.players[1].cash = 3;
    g.players[1].principal = 100;
    g.phase = Phase::End;
    g.current = 1;
    CHECK(g.act(1, Action::End, rng) && g.phase == Phase::Finished && g.players[0].out);
    CHECK(!g.players[1].out && g.players[1].cash == 0 && g.result == "b 获胜");
    g = fresh();
    g.players[0].principal = 1000;
    g.players[0].cash = 8;
    g.deeds[39] = {1, 0};
    g.deeds[1] = {0, 0};
    land(g, 39);
    CHECK(g.players[0].out && g.players[1].cash == 1050 && g.phase == Phase::Finished);
}
void tradeNetwork() {
    Session host, guest;
    CHECK(host.host(0, 20));
    host.setCash(10000);
    host.setCash(1050);
    guest.join("127.0.0.1", host.address.section(' ', -1).toUShort());
    CHECK(until([&] { return guest.seat == 1; }));
    guest.setCash(100);
    CHECK(guest.game.startingCash == 10000);
    host.setCash(100);
    host.setMap(MapId::Small);
    host.start();
    host.setCash(500);
    CHECK(until([&] { return guest.playing && guest.game.players[1].cash == 100; }));
    host.game.deeds[1] = {1, 2};
    host.say("test");
    CHECK(until([&] { return guest.game.deeds[1].owner == 1; }));
    guest.propose({1, 0, {0, {1}}, {60, {}}});
    CHECK(until([&] { return guest.game.trades.size() == 1; }));
    auto id = host.game.trades.first().id;
    host.answer(0, id, true);
    CHECK(until([&] { return guest.game.trades.empty() && guest.game.deeds[1].owner == 0; }));
    CHECK(guest.game.players[1].cash == 160 && guest.game.deeds[1].level == 2);
    host.propose({0, 1, {0, {1}}, {10, {}}});
    CHECK(until([&] { return guest.game.trades.size() == 1; }));
    guest.answer(1, guest.game.trades.first().id, true);
    CHECK(until([&] { return guest.game.deeds[1].owner == 1; }));
    guest.play(Action::Sell, 1);
    CHECK(until([&] { return guest.game.players[1].cash == 262; }));
    host.game.players[1].principal = 500;
    host.game.players[1].cash = 1;
    host.game.current = 1;
    host.game.phase = Phase::End;
    host.say("settle");
    CHECK(until([&] { return guest.myTurn(); }));
    guest.play(Action::End);
    CHECK(until([&] { return guest.game.phase == Phase::Rescue && guest.game.players[1].cash == -14; }));
    guest.play(Action::Borrow);
    CHECK(until([&] { return guest.game.round == 2 && guest.game.players[1].cash == 86; }));
    host.start();
    CHECK(until([&] { return guest.game.round == 1 && guest.game.players[1].cash == 100; }));
}
void joinErrors() {
    Session guest;
    QString error;
    QObject::connect(&guest, &Session::error, [&](QString message) { error = message; });
    QTcpServer probe;
    CHECK(probe.listen(QHostAddress::LocalHost, 0));
    guest.join("127.0.0.1", probe.serverPort());
    CHECK(until([&] { return probe.hasPendingConnections(); }));
    probe.nextPendingConnection()->write("{\"hello\":4}\n");
    CHECK(until([&] { return error.contains("版本不兼容"); }));
    const auto port = probe.serverPort();
    probe.close();
    guest.join("127.0.0.1", port);
    CHECK(until([&] { return error.contains("拒绝连接") && error.contains(QString::number(port)); }, 8000));
}
void bankNetwork() {
    Session host, guest;
    CHECK(!host.host(0, 20, MapId::Small, {}, -1));
    CHECK(host.host(0, 20));
    const auto ip = ownAddress().isEmpty() ? QString("127.0.0.1") : ownAddress();
    CHECK(host.endpoints().first() == ip + ":" + host.address.section(' ', -1));
    guest.join(ip, host.address.section(' ', -1).toUShort());
    CHECK(until([&] { return guest.seat == 1; }));
    host.setRate(11);
    CHECK(host.game.interestRate == 3 && guest.game.interestRate == 3);
    host.setRate(7);
    host.setMap(MapId::Large);
    CHECK(until([&] { return guest.game.map().id == MapId::Large && guest.game.interestRate == 7; }));
    guest.setRate(0);
    CHECK(guest.game.interestRate == 7);
    host.start();
    CHECK(until([&] { return guest.playing; }));
    host.setRate(10);
    CHECK(host.game.interestRate == 7 && guest.game.interestRate == 7);
    host.play(Action::Borrow, 500);
    CHECK(until([&] { return guest.game.players[0].principal == 500; }));
    host.play(Action::Roll);
    host.play(Action::End);
    CHECK(until([&] { return guest.myTurn(); }));
    guest.play(Action::Borrow, 300);
    CHECK(until([&] { return guest.game.players[1].principal == 300; }));
    host.play(Action::Repay, 200);
    CHECK(until([&] { return guest.game.players[0].principal == 300 && guest.myTurn(); }));
    guest.play(Action::Roll);
    CHECK(until([&] { return guest.game.phase != Phase::Roll; }));
    const int cash = guest.game.players[1].cash;
    guest.play(Action::End);
    CHECK(until([&] { return guest.game.round == 2; }));
    CHECK(guest.game.players[1].cash == cash - 21 && guest.game.assets(1) == host.game.assets(1));
    guest.play(Action::Repay, 300);
    CHECK(until([&] { return !guest.game.players[1].principal; }));
    CHECK(host.myTurn() && host.game.players[1].cash == cash - 321);
    host.start();
    CHECK(until([&] { return guest.game.revision == 0 && !guest.game.players[0].principal; }));
    CHECK(guest.game.interestRate == 7);
}
void network() {
    Session host, a, b, c, extra;
    Finder finder;
    CHECK(finder.start());
    CHECK(host.host(0, 20, MapId::Medium, "海风"));
    auto port = host.address.section(' ', -1).toUShort();
    auto listed = [&](int players) {
        return std::any_of(finder.rooms().begin(), finder.rooms().end(), [&](const Room &r) {
            return r.port == port && r.players == players && r.limit == 20 &&
                   r.rate == host.game.interestRate;
        });
    };
    CHECK(until(([&] { return listed(1); })));
    host.setRate(0);
    CHECK(until([&] { return listed(1); }));
    int id = 1;
    for (auto guest : {&a, &b, &c}) {
        guest->join("127.0.0.1", port, "海风");
        CHECK(until([&] { return guest->seat == id; }));
        ++id;
    }
    CHECK(until([&] { return listed(4); }));
    CHECK(c.game.players[0].name == "海风" && c.game.players[1].name == "海风2" &&
          c.game.players[3].name == "海风4");
    host.setBots(4);
    CHECK(until([&] { return c.bots() == 4 && listed(8); }));
    extra.join("127.0.0.1", port);
    CHECK(until([&] { return extra.mode == Session::Idle; }));
    host.setBots(0);
    host.start();
    CHECK(until([&] { return c.playing; }));
    // A started room withdraws its announcement at once.
    CHECK(until([&] { return !listed(4) && !listed(8); }));
    a.say("Roll the dice : 6");
    CHECK(until([&] { return !b.chat.isEmpty(); }));
    CHECK(host.game.revision == 0);
    CHECK(b.chat.back().startsWith("海风2  "));
    host.play(Action::Roll);
    host.play(Action::End);
    CHECK(until([&] { return a.myTurn(); }));
    a.play(Action::Roll);
    a.play(Action::Roll);
    CHECK(until([&] { return c.game.revision == 3; }));
    CHECK(c.game.dice == host.game.dice);
    a.reset();
    CHECK(until([&] { return host.reserved(1); }));
    CHECK(c.seat == 3);
    host.start();
    CHECK(until([&] { return c.seat == 2 && c.game.revision == 0 && !c.game.players[1].bot; }));
    Session *rooms[] = {&host, &b, &c};
    while (host.game.phase != Phase::Finished) {
        auto revision = host.game.revision;
        rooms[host.game.current]->play(host.game.strategy());
        CHECK(until([&] { return b.game.revision == revision + 1 && c.game.revision == revision + 1; }));
        CHECK(host.game.log == c.game.log && host.game.current == b.game.current);
    }
    CHECK(host.game.result == b.game.result && b.game.result == c.game.result);
    host.start();
    CHECK(until([&] { return b.game.revision == 0 && c.game.phase == Phase::Roll; }));
    b.reset();
    c.reset();
    host.reset();
}
void extendedNetwork() {
    Session host;
    Session guests[8];
    Finder finder;
    CHECK(finder.start());
    CHECK(host.host(0, 20, MapId::Small));
    auto port = host.address.section(' ', -1).toUShort();
    host.start();
    CHECK(!host.playing && !host.bots());
    host.setBots(8);
    CHECK(!host.bots());
    host.setBots(2);
    for (int i = 0; i < 5; ++i) {
        guests[i].join("127.0.0.1", port);
        CHECK(until([&] { return guests[i].seat == i + 1 && guests[i].bots() == 2; }));
        CHECK(guests[i].game.size() == 32 && !guests[i].game.players[i + 1].bot);
    }
    host.setMap(MapId::Large);
    CHECK(until([&] { return guests[0].game.size() == 52 && guests[4].game.size() == 52; }));
    CHECK(until([&] {
        for (auto &r : finder.rooms())
            if (r.port == port && r.players == 8 && r.bots == 2 && r.map == MapId::Large)
                return true;
        return false;
    }));
    host.setBots(0);
    for (int i = 5; i < 7; ++i) {
        guests[i].join("127.0.0.1", port);
        CHECK(until([&] { return guests[i].seat == i + 1; }));
    }
    guests[7].join("127.0.0.1", port);
    CHECK(until([&] { return guests[7].mode == Session::Idle; }));
    host.start();
    CHECK(until([&] { return guests[6].playing; }));
    CHECK(host.humans() == 8 && !host.bots());
    host.setMap(MapId::Small);
    CHECK(host.game.size() == 52);
    for (int i = 0; i < 8; ++i) {
        Session &turn = i ? guests[i - 1] : host;
        CHECK(until([&] { return turn.myTurn(); }));
        turn.play(Action::Roll);
        CHECK(until([&] { return turn.game.phase != Phase::Roll; }));
        turn.play(Action::End);
    }
    CHECK(until([&] { return host.game.round == 2 && guests[6].game.round == 2; }));
    guests[0].reset();
    CHECK(until([&] { return host.reserved(1); }));
    host.reset(); // The disconnected player's peer slot is empty.
    CHECK(until([&] { return guests[6].reconnecting; }));
    CHECK(host.host(0, 20, MapId::Small));
    host.setBots(7);
    host.start();
    CHECK(host.playing && host.game.players.size() == 8 && host.game.players.back().bot);
    host.start();
    CHECK(host.bots() == 7 && host.game.players.back().bot && host.game.size() == 32);
    host.reset();
    CHECK(host.host(0, 20, MapId::Small));
    host.setBots(1);
    guests[0].join("127.0.0.1", host.address.section(' ', -1).toUShort());
    CHECK(until([&] { return guests[0].seat == 1; }));
    host.start();
    host.play(Action::Roll);
    host.play(Action::End);
    CHECK(until([&] { return guests[0].myTurn(); }));
    guests[0].play(Action::Roll);
    CHECK(until([&] { return guests[0].game.phase != Phase::Roll; }));
    guests[0].play(Action::End);
    CHECK(until([&] { return host.game.current == 2 && host.game.dice > 0; }));
    CHECK(until([&] { return guests[0].game.players[2].position == host.game.players[2].position; }));
    host.start();
    CHECK(until([&] {
        return guests[0].game.revision == 0 && guests[0].bots() == 1 && guests[0].game.players[2].bot;
    }));
}

void takeover() {
    Session host(nullptr, 1650), original, fresh, rival;
    CHECK(host.host(0, 20, MapId::Large));
    auto port = host.address.section(' ', -1).toUShort();
    original.join("127.0.0.1", port, "小明");
    CHECK(until([&] { return original.seat == 1; }));
    host.setBots(1);
    host.setDifficulty(0, Difficulty::Hard);
    host.start();
    host.game.players[1].cash = 739;
    host.game.players[1].principal = 200;
    for (int pos : {45, 46, 49, 51})
        host.game.deeds[pos] = {1, 2};
    host.play(Action::Roll);
    host.play(Action::End);
    CHECK(until([&] { return original.myTurn(); }));
    original.reset();
    CHECK(until([&] { return host.reserved(1); }));
    CHECK(host.remaining(1) > 0 && !host.game.players[1].bot);
    fresh.join("127.0.0.1", port, "阿星");
    CHECK(until([&] { return fresh.choosing; }));
    fresh.take(1);
    original.join("127.0.0.1", port);
    CHECK(until([&] { return original.myTurn() && !host.reserved(1); }));
    CHECK(original.game.players[1].cash == 739 && fresh.choosing && original.game.players[1].name == "小明");
    CHECK(original.game.rent(51) == 780 && original.game.players[1].principal == 200);
    original.reset();
    CHECK(until([&] { return fresh.reserved(1); }));
    CHECK(until([&] { return fresh.available() == 2; }));
    CHECK(fresh.game.players[1].difficulty == Difficulty::Medium &&
          fresh.game.players[2].difficulty == Difficulty::Hard);
    rival.join("127.0.0.1", port, "小月");
    CHECK(until([&] { return rival.choosing; }));
    fresh.take(1);
    rival.take(1);
    CHECK(until([&] { return fresh.seat == 1 || rival.seat == 1; }));
    auto &won = fresh.seat == 1 ? fresh : rival;
    auto &lost = fresh.seat == 1 ? rival : fresh;
    CHECK(won.game.players[1].name == (&won == &fresh ? "阿星" : "小月"));
    CHECK(won.myTurn() && won.game.deeds[45].level == 2 && won.game.players[1].cash == 739);
    CHECK(won.game.players[1].principal == 200 && won.game.assets(1) == host.game.assets(1));
    CHECK(lost.choosing && !lost.myTurn());
    lost.take(2);
    CHECK(until([&] { return lost.seat == 2 && host.bots() == 0 && !host.available(); }));
    CHECK(lost.game.players[2].difficulty == Difficulty::Medium);
    CHECK(won.game.map().id == MapId::Large && won.game.deeds[45].owner == 1);
    CHECK(won.game.rent(51) == 780 && lost.game.rent(51) == host.game.rent(51));
    won.play(Action::Roll);
    CHECK(until([&] { return won.game.phase != Phase::Roll; }));
    won.play(Action::End);
    CHECK(until([&] { return lost.myTurn(); }));
    host.reset();
}
void automaticRecovery(bool realTime) {
    Session host(nullptr, realTime ? 60000 : 3600), guest;
    CHECK(host.host(0, 20));
    guest.join("127.0.0.1", host.address.section(' ', -1).toUShort());
    CHECK(until([&] { return guest.seat == 1; }));
    host.start();
    host.play(Action::Roll);
    host.play(Action::End);
    CHECK(until([&] { return guest.myTurn(); }));
    guest.play(Action::Roll);
    CHECK(until([&] { return guest.game.phase != Phase::Roll; }));
    auto before = guest.game;
    auto *s = guest.findChild<QTcpSocket *>();
    CHECK(s);
    s->abort();
    CHECK(until([&] { return guest.reconnecting && host.reserved(1); }));
    CHECK(until([&] { return guest.myTurn() && !host.reserved(1); }));
    CHECK(guest.game.revision == before.revision && guest.game.phase == before.phase &&
          guest.game.players[1].position == before.players[1].position);
    guest.reset();
    CHECK(until([&] { return host.reserved(1); }));
    QElapsedTimer t;
    t.start();
    CHECK(until([&] { return host.game.players[1].bot; }, realTime ? 62000 : 5200));
    CHECK(t.elapsed() >= (realTime ? 59900 : 3500));
    CHECK(until([&] { return host.myTurn(); }, 5000));
    std::cout << "Auto reconnect and timeout takeover passed after " << t.elapsed() << "ms" << std::endl;
}
void sharedSeats() {
    Session room;
    for (int people = 1; people <= MaxSeats; ++people) {
        for (int bots = 0; bots <= MaxSeats; ++bots) {
            room.reset();
            room.local(Session::Shared, people, bots, 20, MapId::Small);
            if (people + bots < 2 || people + bots > MaxSeats) {
                CHECK(!room.playing);
                continue;
            }
            CHECK(room.playing && room.humans() == people && room.bots() == bots);
            CHECK(int(room.game.players.size()) == people + bots);
            for (int i = 0; i < people + bots; ++i)
                CHECK(room.game.players[i].bot == (i >= people));
            for (int i = 0; i < people; ++i) {
                CHECK(room.myTurn() && room.game.current == i);
                room.play(Action::Roll);
                room.play(Action::End);
            }
            if (bots) {
                CHECK(!room.myTurn());
                int rev = room.game.revision;
                room.play(Action::Roll);
                CHECK(rev == room.game.revision);
            }
            room.start();
            CHECK(room.myTurn() && room.game.current == 0 && room.humans() == people && room.bots() == bots);
            CHECK(room.game.players.back().bot == (bots > 0));
        }
    }
}
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    automaticRecovery(app.arguments().contains("--full-grace"));
    rules();
    countrySets();
    loans();
    botDecisions();
    botNetwork();
    trading();
    rescue();
    tradeNetwork();
    joinErrors();
    bankNetwork();
    sharedSeats();
    network();
    extendedNetwork();
    takeover();
    std::cout << "Rules, 630 simulated games, LAN discovery, seats and rematch passed" << std::endl;
}
