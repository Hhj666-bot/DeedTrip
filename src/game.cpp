#include "game.h"
#include <algorithm>

namespace rich {
void Game::record(const QString &line) {
    log << line;
    if (log.size() > 50)
        log.removeFirst();
}

int Game::count(int seat, Kind kind) const {
    int n = 0;
    for (int i = 0; i < size(); ++i)
        if (deeds[i].owner == seat && map()[i].kind == kind)
            ++n;
    return n;
}

int Game::assets(int seat) const {
    int value = players[seat].cash - players[seat].principal;
    for (int i = 0; i < size(); ++i)
        if (deeds[i].owner == seat)
            value += map()[i].price + map()[i].build * deeds[i].level;
    return value;
}

bool Game::ranksBefore(int a, int b) const {
    if ((players[a].cash > 0) != (players[b].cash > 0))
        return players[a].cash > 0;
    return assets(a) > assets(b);
}

int CitySet::rent(int base) const {
    // Round to whole dollars and keep the bonus visible on $2 cities.
    return complete() ? base + std::max(1, (base * bonusPercent() + 50) / 100) : base;
}

CitySet Game::citySet(int pos) const {
    CitySet set;
    const auto &board = map();
    if (board[pos].kind != Kind::City)
        return set;
    // On an unowned city, show the current buyer's progress before purchase.
    const int seat = deeds[pos].owner < 0 ? current : deeds[pos].owner;
    for (int i = 0; i < size(); ++i) {
        if (board[i].kind != Kind::City || board[i].group != board[pos].group)
            continue;
        ++set.total;
        if (deeds[i].owner == seat)
            ++set.held;
    }
    return set;
}

int Game::rent(int pos) const {
    const auto &d = deeds[pos];
    if (d.owner < 0)
        return 0;
    const auto &t = map()[pos];
    if (t.kind == Kind::Airport)
        return count(d.owner, t.kind) * 25;
    if (t.kind == Kind::Utility)
        return dice * (count(d.owner, t.kind) == 2 ? 10 : 4);
    return citySet(pos).rent(t.rates[d.level]);
}

int Game::offer() const {
    int pos = players[current].position;
    const auto &d = deeds[pos];
    if (d.owner < 0)
        return map()[pos].price;
    return d.owner == current && d.level < 5 ? map()[pos].build : 0;
}

bool Game::canInvest() const {
    return phase == Phase::Decide && offer() > 0 && players[current].cash > offer();
}

bool Game::canBank(int seat, Action action, int amount) const {
    if (phase == Phase::Finished || seat < 0 || seat >= int(players.size()) || amount <= 0 ||
        amount > LoanLimit || amount % LoanStep != 0 || !players[seat].cash)
        return false;
    const auto &p = players[seat];
    if (action == Action::Borrow)
        return seat == current && p.principal + amount <= LoanLimit;
    return action == Action::Repay && amount <= p.principal && p.cash > amount;
}

Action Game::strategy() const {
    if (phase == Phase::Roll)
        return Action::Roll;
    const auto &p = players[current];
    const int reserve = (round < 5 ? 50 : 125) + interest(p.principal);
    if (canInvest() && p.cash - offer() >= reserve)
        return Action::Invest;
    // Only bridge a small shortfall on the last city of a set.
    if (phase == Phase::Decide && deeds[p.position].owner < 0 &&
        p.cash + LoanStep - offer() >= reserve + interest(LoanStep) &&
        canBank(current, Action::Borrow, LoanStep)) {
        const auto set = citySet(p.position);
        if (set.held + 1 == set.total)
            return Action::Borrow;
    }
    if (p.cash - LoanStep >= reserve && canBank(current, Action::Repay, LoanStep))
        return Action::Repay;
    return Action::End;
}

bool Game::act(int seat, Action action, std::mt19937 &random, int amount) {
    if (action == Action::Borrow || action == Action::Repay) {
        if (!canBank(seat, action, amount))
            return false;
        auto &p = players[seat];
        const int change = action == Action::Borrow ? amount : -amount;
        p.cash += change;
        p.principal += change;
        record(QString("%1  %2 $%3  ·  剩余本金 $%4")
                   .arg(p.name, change > 0 ? "借入" : "还款")
                   .arg(amount)
                   .arg(p.principal));
        if (seat == current && phase == Phase::Decide)
            describeOffer();
        ++revision;
        return true;
    }
    if (seat != current || seat < 0 || seat >= int(players.size()) || phase == Phase::Finished)
        return false;
    auto &p = players[current];
    switch (action) {
    case Action::Roll: {
        if (phase != Phase::Roll)
            return false;
        std::uniform_int_distribution<int> die(1, 6);
        int roll = die(random);
        land(roll, die(random));
        break;
    }
    case Action::Invest: {
        if (!canInvest())
            return false;
        auto &d = deeds[p.position];
        bool buy = d.owner < 0;
        int cost = offer();
        p.cash -= cost;
        if (buy)
            d.owner = current;
        else
            ++d.level;
        const auto &tile = map()[p.position];
        result = QString("%1%2  ·  −$%3").arg(buy ? "购入" : "升级", tile.label()).arg(cost);
        if (buy) {
            const auto set = citySet(p.position);
            if (set.complete())
                result += QString("  ·  集齐%1，租金 +%2%")
                              .arg(map().countries[tile.group])
                              .arg(set.bonusPercent());
        }
        record(p.name + "  " + result);
        phase = Phase::End;
        break;
    }
    case Action::End:
        if (phase == Phase::Roll)
            return false;
        next();
        break;
    default:
        return false;
    }
    ++revision;
    return true;
}

void Game::land(int roll, int event) {
    auto &p = players[current];
    dice = roll;
    p.position = (p.position + dice) % size();
    const int pos = p.position;
    const auto &t = map()[pos];
    const auto &d = deeds[pos];
    phase = Phase::End;
    if (pos < dice && pos != 0) {
        p.cash += 200;
        record(p.name + "  经过起点  +$200");
    }
    record(QString("%1  掷出 %2 点，抵达%3").arg(p.name).arg(dice).arg(t.label()));
    int change = 0;
    result.clear();
    switch (t.kind) {
    case Kind::Start:
        change = 300;
        result = "抵达起点";
        break;
    case Kind::Holiday:
        change = 300;
        result = "度假津贴";
        break;
    case Kind::Treasure:
        change = 15 * event;
        result = "宝箱奖励";
        break;
    case Kind::Chance:
        change = event <= 3 ? 50 * event : -50 * (event - 3);
        result = change > 0 ? "投资分红" : "旅行开销";
        break;
    case Kind::Tax:
        change = -(p.cash / 10);
        result = "缴纳所得税";
        break;
    case Kind::Luxury:
        change = -75;
        result = "缴纳奢侈税";
        break;
    case Kind::Visit:
        result = "探监结束，自由通行";
        break;
    case Kind::Detain:
        p.position = map().jail();
        p.skip = true;
        result = "入狱，暂停下一回合";
        break;
    default:
        if (d.owner >= 0 && d.owner != current) {
            auto &owner = players[d.owner];
            change = -std::min(p.cash, rent(pos));
            owner.cash -= change;
            result = "支付租金给 " + owner.name;
        } else if (offer() > 0) {
            phase = Phase::Decide;
            describeOffer();
            return;
        } else
            result = "自己的地产，无需付租";
    }
    p.cash += change;
    if (change)
        result += QString("  %1$%2").arg(change > 0 ? "+" : "−").arg(std::abs(change));
    record(p.name + "  " + result);
    if (p.cash <= 0) {
        bankrupt(current);
        next();
    }
}

void Game::describeOffer() {
    const auto &p = players[current];
    const int pos = p.position;
    const auto &t = map()[pos];
    const auto &d = deeds[pos];
    const auto set = citySet(pos);
    if (!canInvest())
        result = p.cash + LoanLimit - p.principal > offer() ? "现金不足，可在银行借款后购买或升级"
                                                            : "现金不足，需至少保留 $1";
    else if (d.owner < 0)
        result =
            set.held + 1 == set.total
                ? QString("购入即可集齐%1，租金 +%2%").arg(map().countries[t.group]).arg(set.bonusPercent())
                : "可购入此处地产";
    else
        result =
            QString("租金 $%1  →  $%2").arg(set.rent(t.rates[d.level])).arg(set.rent(t.rates[d.level + 1]));
}

void Game::bankrupt(int seat) {
    auto &p = players[seat];
    p.cash = p.principal = 0;
    p.skip = false;
    for (auto &deed : deeds)
        if (deed.owner == seat)
            deed = {};
    record(p.name + "  已破产，地产已归还");
}

void Game::chargeInterest() {
    if (!interestRate)
        return;
    for (int i = 0; i < int(players.size()); ++i) {
        auto &p = players[i];
        if (!p.principal)
            continue;
        const int paid = std::min(p.cash, interest(p.principal));
        p.cash -= paid;
        record(QString("%1  第 %2 轮银行利息  −$%3").arg(p.name).arg(round).arg(paid));
        if (!p.cash)
            bankrupt(i);
    }
}

void Game::next() {
    auto gameOver = [this] {
        return std::count_if(players.begin(), players.end(), [](const auto &p) { return p.cash > 0; }) <= 1;
    };
    if (gameOver())
        return finish();
    // Consume each skipped seat once, even if everyone in a round was detained.
    for (;;) {
        current = (current + 1) % int(players.size());
        if (current == 0) {
            chargeInterest();
            if (gameOver() || (limit && round == limit))
                return finish();
            ++round;
        }
        auto &p = players[current];
        if (!p.cash)
            continue;
        if (!p.skip)
            break;
        p.skip = false;
        record(p.name + "  服刑，暂停本回合");
    }
    phase = Phase::Roll;
    result.clear();
    dice = 0;
}

void Game::finish() {
    phase = Phase::Finished;
    int best = -1;
    QStringList winners;
    for (int i = 0; i < int(players.size()); ++i) {
        if (!players[i].cash)
            continue;
        if (best < 0 || ranksBefore(i, best)) {
            winners.clear();
            best = i;
        }
        if (assets(i) == assets(best))
            winners << players[i].name;
    }
    result = winners.isEmpty() ? "全员破产，平局"
                               : winners.join("、") + (winners.size() > 1 ? " 并列获胜" : " 获胜");
    record(result);
}
} // namespace rich
