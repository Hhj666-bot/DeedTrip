#include "window.h"
#include <QLocale>
#include <algorithm>

using namespace rich;
using namespace art;
namespace {
constexpr int left = Qt::AlignLeft | Qt::AlignVCenter;
constexpr int right = Qt::AlignRight | Qt::AlignVCenter;
QString amount(int n) {
    return "$" + QLocale(QLocale::English).toString(n);
}
} // namespace

void Window::prepareTrade(int actor, int target) {
    const auto &g = session.game;
    tradeActor = actor;
    draft = {};
    draft.from = actor;
    draft.to = target;
    for (int i = 0; i < int(g.players.size()) && draft.to < 0; ++i)
        if (i != actor && !g.players[i].out && g.players[i].cash >= 0 && !session.reserved(i))
            draft.to = i;
    for (auto *e : tradeCash)
        e->clear();
    lotPage = {};
    overlay(Dialog::Trade);
}

void Window::openTrade() {
    const auto &g = session.game;
    const bool shared = session.mode == Session::Shared;
    int actor = session.localSeat();
    for (const auto &t : g.trades)
        if (shared || actor == t.to) {
            tradeActor = t.to;
            draft = t;
            lotPage = {};
            overlay(Dialog::Trade);
            return;
        }
    if (shared && (g.players[actor].bot || g.players[actor].out || g.players[actor].cash < 0)) {
        actor = -1;
        for (int i = 0; i < int(g.players.size()); ++i)
            if (!g.players[i].bot && !g.players[i].out && g.players[i].cash >= 0) {
                actor = i;
                break;
            }
    }
    if (actor >= 0 && !g.players[actor].bot && !g.players[actor].out && g.players[actor].cash >= 0)
        prepareTrade(actor, -1);
}

void Window::tradePanel(QPainter &p) {
    auto &g = session.game;
    const bool shared = session.mode == Session::Shared;
    const bool review = draft.id > 0;
    const bool incoming = review && (shared || draft.to == session.seat);
    auto close = [this] { overlay(Dialog::None); };
    card(p, {232, 88, 856, 644}, 24);
    text(p, {264, 105, 172, 44}, review ? "交易详情" : "发起交易", 23, ink, 700, left);
    link(p, {1024, 106, 40, 40}, {}, close, Close);
    QList<Trade> pending;
    bool sent = false;
    for (const auto &t : g.trades) {
        if (shared || t.to == session.seat || t.from == session.seat)
            pending.append(t);
        if (t.from == tradeActor)
            sent = true;
    }
    if (review)
        link(p, {407, 106, 96, 40}, "新报价", [this] { prepareTrade(tradeActor, -1); });
    if (!pending.empty()) {
        text(p, {506, 106, 110, 40}, "待处理报价", 14, muted, 600, right);
        for (int i = 0; i < pending.size(); ++i) {
            const auto t = pending[i];
            const QRectF tab(630 + i * 47, 109, 41, 34);
            art::rect(p, tab, 10, t.id == draft.id ? gold : cream);
            token(p, t.from, tab.center(), 19);
            hit(tab, [this, t] {
                draft = t;
                tradeActor = session.mode == Session::Shared ? t.to : session.seat;
                lotPage = {};
                overlay(Dialog::Trade);
            });
        }
    }
    if (review) {
        text(p, {266, 162, 788, 40},
             g.players[draft.from].name + "  向  " + g.players[draft.to].name + "  发起交易", 19, ink, 700);
        text(p, {266, 205, 788, 30},
             incoming ? "请接收方核对以下条件。接受后立即交换，不能修改报价。"
                      : "等待对方答复，双方资产变化时自动失效。",
             14, muted, 500);
    } else {
        auto seats = [&](bool sender, double y) {
            text(p, {266, y, 83, 36}, sender ? "发起人" : "交易对象", 14, muted, 600, left);
            int n = 0;
            for (int i = 0; i < int(g.players.size()); ++i) {
                const auto &a = g.players[i];
                if (a.out || a.cash < 0 || session.reserved(i) ||
                    (sender ? (a.bot || (!shared && i != session.seat)) : i == draft.from))
                    continue;
                QRectF chip(347 + n++ * 89, y, 84, 36);
                bool on = (sender ? draft.from : draft.to) == i;
                art::rect(p, chip, 10, on ? mix(paper, colors[i], .12) : cream,
                          on ? colors[i] : Qt::transparent, 1.5);
                text(p, chip.adjusted(2, 0, -2, 0), a.name, 13, on ? ink : muted, 600);
                if (!on)
                    hit(chip, [this, sender, i] { prepareTrade(sender ? i : tradeActor, sender ? -1 : i); });
            }
        };
        seats(true, 157);
        seats(false, 201);
    }
    if (draft.to < 0) {
        text(p, {266, 320, 788, 80}, "暂无可交易的玩家", 18, muted);
        return;
    }
    for (int side = 0; side < 2; ++side) {
        const int id = side ? draft.to : draft.from;
        const auto &a = g.players[id];
        const Bundle &part = side ? draft.want : draft.give;
        const double x = 266 + 402 * side;
        art::rect(p, {x, 255, 386, 354}, 16, QColor("#F8F4EA"), edge);
        token(p, id, {x + 28, 282}, 21);
        text(p, {x + 49, 263, 200, 38}, a.name + "  付出", 16, ink, 700, left);
        text(p, {x + 208, 263, 160, 38}, "持有 " + amount(a.cash), 13, muted, 500, right);
        text(p, {x + 18, 313, 72, 36}, "现金  $", 14, ink, 600, left);
        if (review)
            text(p, {x + 90, 313, 128, 36}, QString::number(part.cash), 18, brand, 700, left);
        const int received = side ? draft.give.cash : draft.want.cash;
        text(p, {x + 220, 313, 148, 36},
             part.cash > a.cash ? "余额不足" : "成交后 " + amount(a.cash - part.cash + received), 13,
             part.cash > a.cash ? loss : muted, 500, right);
        QList<int> lots;
        for (int i = 0; i < g.size(); ++i)
            if (g.deeds[i].owner == id && (!review || part.lots.contains(i)))
                lots.append(i);
        text(p, {x + 18, 359, 208, 31}, QString("地产  ·  %1 张").arg(part.lots.size()), 14, ink, 600, left);
        const int page = lotPage[side];
        if (lots.size() > 8) {
            link(
                p, {x + 228, 357, 50, 32}, "上页",
                [this, side] { lotPage[side] = std::max(0, lotPage[side] - 1); }, -1, false, 13);
            text(p, {x + 278, 357, 44, 32}, QString("%1/%2").arg(page + 1).arg((lots.size() + 7) / 8), 13);
            link(
                p, {x + 322, 357, 50, 32}, "下页",
                [this, side, last = int(lots.size() - 1) / 8] {
                    lotPage[side] = std::min(last, lotPage[side] + 1);
                },
                -1, false, 13);
        }
        if (lots.empty())
            text(p, {x + 12, 427, 362, 80}, review ? "不转让地产" : "暂无地产", 15, muted, 500);
        for (int j = 0; j < 8 && page * 8 + j < lots.size(); ++j) {
            int pos = lots[page * 8 + j];
            QRectF row(x + 16 + (j % 2) * 181, 396 + j / 2 * 51, 173, 45);
            bool on = part.lots.contains(pos);
            art::rect(p, row, 9, on ? QColor("#DAEEE6") : paper, on ? brand : edge);
            text(p, row.adjusted(10, 1, -8, -21), g.map()[pos].label(), 14, ink, 700, left);
            text(p, row.adjusted(10, 21, -10, -2), QString("投入 %1").arg(amount(g.cost(pos))), 12, muted,
                 500, left);
            if (g.deeds[pos].level)
                text(p, row.adjusted(0, 21, -10, -2), QString("%1 级").arg(g.deeds[pos].level), 12, brand,
                     600, right);
            if (on)
                text(p, row.adjusted(0, 1, -10, -21), "✓", 15, brand, 700, right);
            if (!review)
                hit(row, [this, side, pos] {
                    auto &list = (side ? draft.want : draft.give).lots;
                    if (!list.removeOne(pos))
                        list.append(pos);
                });
        }
    }
    if (incoming) {
        text(p, {266, 629, 380, 58}, g.players[draft.to].name + "  请确认交易", 16, ink, 600, left);
        button(p, {688, 632, 170, 54}, "拒绝", [this, close, t = draft] {
            close();
            session.answer(t.to, t.id, false);
        });
        button(
            p, {872, 632, 182, 54}, "接受交易",
            [this, close, t = draft] {
                close();
                session.answer(t.to, t.id, true);
            },
            true);
    } else if (review)
        button(p, {542, 632, 236, 54}, "返回棋盘", close, true);
    else {
        text(p, {266, 625, 546, 34},
             sent ? "发送后将替换你上一笔未成交的报价。" : "可同时选择多张地契，升级等级会随地产转让。", 15,
             ink, 600, left);
        text(p, {266, 660, 546, 28}, "对局照常进行。任何一方资产变化，报价自动失效。", 13, muted, 500, left);
        button(
            p, {813, 632, 241, 54}, g.players[draft.to].bot ? "向电脑报价" : "发送报价",
            [this, close, t = draft] {
                close();
                session.propose(t);
            },
            true, -1, g.validTrade(draft));
    }
}

void Window::portfolio(QPainter &p) {
    const auto &g = session.game;
    const int actor = session.localSeat();
    QList<int> lots;
    for (int i = 0; i < g.size(); ++i)
        if (g.deeds[i].owner == actor)
            lots.append(i);
    card(p, {337, 134, 646, 552}, 22);
    text(p, {369, 156, 456, 42}, g.players[actor].name + "  ·  地产回收", 22, ink, 700, left);
    link(p, {923, 156, 40, 40}, {}, [this] { overlay(Dialog::None); }, Close);
    text(p, {369, 206, 578, 32}, "回收价为原价加升级费的 70%。选择地产后确认出售。", 15, muted, 500, left);
    if (lots.empty())
        text(p, {369, 313, 582, 80}, "暂无可回收的地产", 17, muted);
    for (int i = 0; i < 12 && offset * 12 + i < lots.size(); ++i) {
        const int pos = lots[offset * 12 + i];
        const QRectF row(369 + i % 2 * 296, 257 + i / 2 * 55, 283, 46);
        art::rect(p, row, 10, row.contains(mouse) ? QColor("#FFF1D2") : cream);
        text(p, row.adjusted(14, 0, -108, 0),
             g.map()[pos].label() + (g.deeds[pos].level ? QString("  ·  %1 级").arg(g.deeds[pos].level) : ""),
             15, ink, 600, left);
        text(p, row.adjusted(160, 0, -14, 0), "+" + amount(g.resale(pos)), 16, brand, 700, right);
        hit(row, [this, actor, pos] {
            selected = pos;
            saleOwner = actor;
            saleVersion = session.game.players[actor].assetVersion;
            overlay(Dialog::Sell);
        });
    }
    if (lots.size() > 12) {
        link(p, {370, 608, 100, 42}, "上一页", [this] { offset = std::max(0, offset - 1); });
        link(p, {850, 608, 100, 42}, "下一页",
             [this, last = int(lots.size() - 1) / 12] { offset = std::min(last, offset + 1); });
    }
    text(p, {475, 608, 370, 42}, QString("共 %1 张地契").arg(lots.size()), 15, muted);
}

void Window::salePanel(QPainter &p) {
    const auto &g = session.game;
    card(p, {408, 251, 504, 318}, 22);
    text(p, {430, 277, 460, 48}, "将" + g.map()[selected].label() + "卖给银行？", 22, ink, 700);
    text(p, {430, 331, 460, 36},
         QString("原价 %1  +  升级费 %2")
             .arg(amount(g.map()[selected].price), amount(g.cost(selected) - g.map()[selected].price)),
         15, muted);
    text(p, {430, 370, 460, 42}, "回收价  " + amount(g.resale(selected)) + "  (70%)", 21, brand, 700);
    text(p, {430, 420, 460, 34}, "售出后地产变为无主，升级清零，相关交易失效。", 14, muted);
    button(p, {438, 479, 216, 54}, "取消", [this] { overlay(Dialog::Tile); });
    button(
        p, {666, 479, 216, 54}, "确认回收",
        [this] {
            overlay(Dialog::None);
            session.play(Action::Sell, selected);
        },
        true);
}
