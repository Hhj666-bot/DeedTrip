#include "game.h"
#include <QSet>
#include <algorithm>

namespace rich {
namespace {
void transfer(Game &g, const Trade &t) {
    const int net = t.give.cash - t.want.cash;
    g.players[t.from].cash -= net;
    g.players[t.to].cash += net;
    for (int pos : t.give.lots)
        g.deeds[pos].owner = t.to;
    for (int pos : t.want.lots)
        g.deeds[pos].owner = t.from;
}

// Compare the bot's entire portfolio, including bonuses gained or lost on other cities.
int portfolio(const Game &g, int seat) {
    int value = g.assets(seat);
    for (int pos = 0; pos < g.size(); ++pos)
        if (g.deeds[pos].owner == seat) {
            const auto set = g.citySet(pos);
            if (set.complete())
                value += g.cost(pos) * set.bonusPercent() / 100;
        }
    return value;
}
bool botAccepts(const Game &g, const Trade &t) {
    auto after = g;
    transfer(after, t);
    const auto &bot = after.players[t.to];
    if (bot.cash < g.players[t.to].cash && bot.cash <= 50 + g.interest(bot.principal))
        return false;
    return portfolio(after, t.to) >= portfolio(g, t.to);
}
} // namespace

bool Game::validTrade(const Trade &t) const {
    auto valid = [&](int seat, const Bundle &part) {
        if (seat < 0 || seat >= int(players.size()) || part.cash < 0 || players[seat].out ||
            (phase == Phase::Rescue && seat == current) || part.cash > players[seat].cash)
            return false;
        QSet<int> seen;
        for (int pos : part.lots) {
            if (pos < 0 || pos >= size() || !map()[pos].price || deeds[pos].owner != seat ||
                seen.contains(pos))
                return false;
            seen.insert(pos);
        }
        return true;
    };
    return phase != Phase::Finished && t.from != t.to && valid(t.from, t.give) && valid(t.to, t.want) &&
           !players[t.from].bot &&
           (t.give.cash != t.want.cash || !t.give.lots.empty() || !t.want.lots.empty());
}

bool Game::propose(Trade t) {
    if (t.id <= 0 || !validTrade(t) ||
        std::any_of(trades.cbegin(), trades.cend(), [&](const Trade &pending) { return pending.id == t.id; }))
        return false;
    trades.removeIf([&](const Trade &pending) { return pending.from == t.from; });
    trades.append(t);
    if (players[t.to].bot)
        return answer(t.to, t.id, botAccepts(*this, t));
    record(players[t.from].name + "  向 " + players[t.to].name + " 发起交易");
    return true;
}

bool Game::answer(int actor, int id, bool accept) {
    auto it = std::find_if(trades.begin(), trades.end(), [id](const Trade &t) { return t.id == id; });
    if (it == trades.end() || it->to != actor || !validTrade(*it))
        return false;
    const Trade t = *it;
    trades.erase(it);
    if (!accept) {
        record(players[actor].name + "  拒绝了 " + players[t.from].name + " 的交易");
        return true;
    }
    transfer(*this, t);
    updateAssets(t.from);
    updateAssets(t.to);
    ++revision;
    record(players[actor].name + "  与 " + players[t.from].name + " 交易成功");
    return true;
}

void Game::invalidateOffers(int seat) {
    ++players[seat].assetVersion;
    if (trades.removeIf([seat](const Trade &t) { return t.from == seat || t.to == seat; }))
        record(players[seat].name + "  相关交易已失效");
}

void Game::updateAssets(int seat) {
    invalidateOffers(seat);
    if (current == seat && phase == Phase::Decide) {
        // Selling or trading away the current tile ends its upgrade opportunity.
        if (!offer()) {
            phase = Phase::End;
            result = "地产已转让";
        } else
            describeOffer();
    }
}
} // namespace rich
