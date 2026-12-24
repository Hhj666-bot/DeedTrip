#include "game.h"
#include <algorithm>

namespace rich {
namespace {
// Only public board state is used. No roll is sampled while choosing an action.
int turnsLeft(const Game &g) {
    return g.limit ? g.limit - g.round + 1 : 20;
}

int rentEstimate(const Game &g, int pos, int roll) {
    if (g.deeds[pos].owner < 0)
        return 0;
    if (g.map()[pos].kind == Kind::Utility)
        return roll * (g.count(g.deeds[pos].owner, Kind::Utility) == 2 ? 10 : 4);
    return g.rent(pos);
}

// Cash needed for the next roll, allowing for passing Start and the six possible landings.
int exposure(const Game &g, int seat) {
    const auto &p = g.players[seat];
    if (p.skip || (turnsLeft(g) == 1 && seat <= g.current))
        return 0;
    int total = 0;
    for (int roll = 1; roll <= 6; ++roll) {
        const int pos = (p.position + roll) % g.size();
        const int owner = g.deeds[pos].owner;
        int bill = owner >= 0 && owner != seat ? rentEstimate(g, pos, roll) : 0;
        if (g.map()[pos].kind == Kind::Luxury)
            bill = 75;
        if (g.map()[pos].kind == Kind::Chance)
            bill = 50;
        total += std::max(0, bill - (pos < p.position ? 200 : 0));
    }
    return total / 6;
}

// Enumerate the next two rolls, then use a uniform long-run estimate.
double visits(const Game &g, int seat, int pos) {
    double hits = 0;
    for (int i = 0; i < int(g.players.size()); ++i) {
        const auto &other = g.players[i];
        if (i == seat || other.out)
            continue;
        const bool rolled = i < g.current || (i == g.current && g.phase != Phase::Roll);
        int turns = turnsLeft(g) - rolled - other.skip;
        if (turns <= 0)
            continue;
        const int distance = (pos + g.size() - other.position) % g.size();
        if (distance >= 1 && distance <= 6)
            hits += 1.0 / 6;
        if (turns < 2)
            continue;
        for (int first = 1; first <= 6; ++first) {
            if (distance - first >= 1 && distance - first <= 6 &&
                g.map()[(other.position + first) % g.size()].kind != Kind::Detain)
                hits += 1.0 / 36;
        }
        hits += double(std::min(12, turns - 2)) / g.size();
    }
    return hits;
}

int portfolio(const Game &g, int seat, Difficulty skill) {
    int value = g.assets(seat);
    if (skill == Difficulty::Easy)
        return value;
    for (int pos = 0; pos < g.size(); ++pos) {
        if (g.deeds[pos].owner != seat)
            continue;
        const auto set = g.citySet(pos);
        if (set.complete() && (skill == Difficulty::Medium || turnsLeft(g) > 1))
            value += g.cost(pos) * set.bonusPercent() / 100;
        if (skill == Difficulty::Hard)
            value += int(visits(g, seat, pos) * rentEstimate(g, pos, 4));
    }
    return value;
}

bool completes(const Game &g, int pos) {
    const auto set = g.citySet(pos);
    return set.total && set.held + 1 == set.total;
}

// A new deed can increase rent on other tiles, each with its own chance of a visit.
double extraRent(const Game &g, int pos) {
    auto after = g;
    if (g.deeds[pos].owner == g.current)
        ++after.deeds[pos].level;
    else
        after.deeds[pos].owner = g.current;
    double income = 0;
    for (int i = 0; i < g.size(); ++i) {
        if (after.deeds[i].owner != g.current || g.map()[i].kind != g.map()[pos].kind)
            continue;
        int gain = rentEstimate(after, i, 4) - rentEstimate(g, i, 4);
        if (gain > 0)
            income += visits(g, g.current, i) * gain;
    }
    return income;
}

Action hardTurn(const Game &g) {
    const int seat = g.current;
    const auto &p = g.players[seat];
    const int risk = exposure(g, seat);
    const int buffer = std::min(200, risk) + g.interest(p.principal);
    if (g.phase == Phase::Decide) {
        const int pos = p.position, cost = g.offer();
        const auto &tile = g.map()[pos];
        const bool upgrade = g.deeds[pos].owner == seat;
        const bool key = upgrade || completes(g, pos) || tile.kind == Kind::Airport ||
                         (tile.kind == Kind::Utility && g.count(seat, Kind::Utility));
        if (g.canInvest() && (p.cash - cost >= buffer || key))
            return Action::Invest;
        const double income = extraRent(g, pos);
        const int shortage = std::max(0, cost - p.cash);
        const int loan = (shortage + LoanStep - 1) / LoanStep * LoanStep;
        const int financing = g.interest(loan) * std::min(5, turnsLeft(g));
        if (g.canInvest() && income >= 10)
            return Action::Invest;
        if (loan && loan + p.principal <= LoanLimit && g.canBank(seat, Action::Borrow, LoanStep) &&
            (g.interestRate == 0 || income > financing + (key ? 0 : 8)) &&
            (key || (p.principal + loan <= 400 &&
                     (income >= 10 || p.cash + loan - cost >= buffer + g.interest(loan)))))
            return Action::Borrow;
        // Declining an investment must not trigger a repay/borrow cycle on the same tile.
        return Action::End;
    }
    if (g.canBank(seat, Action::Repay, LoanStep) && (p.cash - LoanStep >= buffer || g.interestRate > 0))
        return Action::Repay;
    return Action::End;
}
} // namespace

Action Game::strategy() const {
    const auto &p = players[current];
    if (phase == Phase::Rescue)
        return canBank(current, Action::Borrow, LoanStep) ? Action::Borrow : Action::AutoSell;
    if (phase == Phase::Roll)
        return Action::Roll;
    if (p.difficulty == Difficulty::Hard)
        return hardTurn(*this);
    const int due = interest(p.principal);
    if (phase == Phase::Decide) {
        const int cost = offer();
        if (p.difficulty == Difficulty::Easy) {
            // Prefer cheap tiles and keep most of the starting cash available.
            const int reserve = std::min(700, startingCash * 7 / 10);
            if (canInvest() && cost <= std::max(100, p.cash / 6) && p.cash - cost >= reserve + due &&
                deeds[p.position].level < 1)
                return Action::Invest;
        } else {
            const bool upgrade = deeds[p.position].owner == current;
            const bool lastCity = !upgrade && completes(*this, p.position);
            int reserve = std::min(400, startingCash * 4 / 10);
            if (upgrade)
                reserve /= 2;
            if (lastCity || cost >= 350)
                reserve = std::min(reserve, 50);
            if (canInvest() && p.cash - cost >= reserve + due)
                return Action::Invest;
            if (lastCity && p.cash + LoanStep - cost >= reserve + due + interest(LoanStep) &&
                canBank(current, Action::Borrow, LoanStep))
                return Action::Borrow;
        }
    }
    if (p.cash - LoanStep >= 125 + due && canBank(current, Action::Repay, LoanStep))
        return Action::Repay;
    return Action::End;
}

int Game::liquidation(int seat) const {
    int best = -1;
    double loss = 0;
    for (int pos = 0; pos < size(); ++pos) {
        if (deeds[pos].owner != seat)
            continue;
        double score = cost(pos) - resale(pos);
        if (players[seat].difficulty == Difficulty::Hard) {
            auto after = *this;
            after.deeds[pos] = {};
            after.players[seat].cash += resale(pos);
            score = portfolio(*this, seat, Difficulty::Hard) - portfolio(after, seat, Difficulty::Hard);
        }
        if (best < 0 || score < loss) {
            best = pos;
            loss = score;
        }
    }
    return best;
}

bool Game::acceptsTrade(const Game &after, int seat, int rival) const {
    const auto &bot = after.players[seat];
    const auto skill = bot.difficulty;
    const int reserve =
        50 + interest(bot.principal) + (skill == Difficulty::Hard ? exposure(after, seat) : 0);
    if (bot.cash < players[seat].cash && bot.cash <= reserve)
        return false;
    const int improvement = portfolio(after, seat, skill) - portfolio(*this, seat, skill);
    if (skill != Difficulty::Hard)
        return improvement >= 0;
    const int rivalGain = portfolio(after, rival, skill) - portfolio(*this, rival, skill);
    return improvement >= std::max(0, rivalGain / 3);
}

// At the start of a human turn, choose one useful deed to bid on across all eligible bots.
bool Game::requestTrade(int id) {
    auto &seller = players[current];
    if (phase != Phase::Roll || seller.bot || seller.out || round < 3 || round < seller.nextOfferRound ||
        turnsLeft(*this) < 2 || !trades.empty())
        return false;
    Trade best;
    int bestScore = 0;
    for (int i = 0; i < int(players.size()); ++i) {
        const auto &buyer = players[i];
        if (!buyer.bot || buyer.out || buyer.difficulty == Difficulty::Easy || round < buyer.nextOfferRound)
            continue;
        const bool hard = buyer.difficulty == Difficulty::Hard;
        for (int pos = 0; pos < size(); ++pos) {
            if (deeds[pos].owner != current)
                continue;
            const auto &tile = map()[pos];
            auto after = *this;
            after.deeds[pos].owner = i;
            const auto set = after.citySet(pos);
            const bool bundle = set.complete() || (tile.kind != Kind::City && count(i, tile.kind) > 0);
            if (!bundle && !(hard && set.held >= 2))
                continue;
            const int price = cost(pos) * (bundle ? 110 : 100) / 100;
            if (buyer.cash - price < 125 + interest(buyer.principal) + (hard ? exposure(after, i) : 0))
                continue;
            after.players[i].cash -= price;
            after.players[current].cash += price;
            Trade bid{i, current, {price, {}}, {0, {pos}}, id};
            if (hard && !acceptsTrade(after, i, current))
                continue;
            const int score = (bundle ? 100 : 0) + rentEstimate(after, pos, 4);
            if (score > bestScore) {
                best = bid;
                bestScore = score;
            }
        }
    }
    if (!bestScore || !propose(best))
        return false;
    seller.nextOfferRound = players[best.from].nextOfferRound = round + 4;
    return true;
}
} // namespace rich
