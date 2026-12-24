#include "window.h"
#include <QApplication>
#include <QClipboard>
#include <QMouseEvent>
#include <QPainterPath>
#include <QIntValidator>
#include <QRegularExpressionValidator>
#include <QLocale>
#include <cmath>
#include <numeric>

using namespace rich;
using namespace art;
namespace {
constexpr int left = Qt::AlignLeft | Qt::AlignVCenter, right = Qt::AlignRight | Qt::AlignVCenter;
constexpr qint64 FloatLife = 1500;
// The board fills the canvas below the header; everything else sits inside its ring of tiles.
const QRectF BoardArea(20, 64, 1280, 738);
QRectF interior(const rich::Board &map) {
    double w = BoardArea.width() / map.columns + 2.5, h = BoardArea.height() / map.rows + 2.5;
    return BoardArea.adjusted(w, h, -w, -h);
}
QString money(int n) {
    return (n < 0 ? "−$" : "$") + QLocale(QLocale::English).toString(std::abs(n));
}
QString signedMoney(int n) {
    return (n > 0 ? "+" : "−") + money(std::abs(n));
}
QString duration(int n) {
    return n ? QString("%1 轮").arg(n) : "不限轮数";
}
QString difficultyName(Difficulty level) {
    return level == Difficulty::Easy ? "低" : level == Difficulty::Hard ? "高" : "中";
}
QString difficultySummary(const std::vector<Difficulty> &levels, int count) {
    bool same = std::all_of(levels.begin(), levels.begin() + count,
                            [&](Difficulty v) { return v == levels.front(); });
    return "电脑难度  ·  " + (same ? difficultyName(levels.front()) : QString("混合"));
}
void rule(QPainter &p, double x, double y, double w) {
    p.setPen(QPen(edge, 1));
    p.drawLine(QPointF(x, y), QPointF(x + w, y));
}
QColor resultColor(const QString &s) {
    if (s.contains("−$"))
        return loss;
    if (s.contains("+$"))
        return gain;
    return muted;
}
QColor lineColor(const Game &g, const QString &line) {
    for (int j = 0; j < int(g.players.size()); ++j)
        if (line.startsWith(g.players[j].name + "  "))
            return colors[j];
    return brand;
}
QFont typeface(int size, int weight = 400) {
    QFont f("Microsoft YaHei UI");
    f.setPixelSize(size);
    f.setWeight(QFont::Weight(weight));
    return f;
}
} // namespace

QRectF Window::seatRect(int seat) const {
    // Fill the four corners first, then the spaces between them.
    constexpr double positions[]{3, 0, 0, 3, 1, 2, 2, 1};
    const bool rightSide = seat == 1 || seat == 3 || seat == 5 || seat == 7;
    bool small = session.game.map().id == MapId::Small;
    double w = small ? 212 : 236;
    double x = small ? 181 : 158;
    return {rightSide ? 1320 - x - w : x, (small ? 198 : 186) + positions[seat] * (small ? 125 : 130), w,
            w * 104 / 236};
}

QPointF Window::marker(int pos) const {
    const auto &map = session.game.map();
    auto cell = tileRect(BoardArea, map, pos);
    QPointF point = cell.center();
    switch (side(map, pos)) {
    case -1:
        return point - QPointF(0, map.id == MapId::Large ? 9 : 12);
    case 0:
        point.setY(cell.top() - 13);
        break;
    case 1:
        point.setX(cell.right() + 15);
        break;
    case 2:
        point.setY(cell.bottom() + 13);
        break;
    default:
        point.setX(cell.left() - 15);
    }
    return point;
}

Window::Window(QWidget *parent)
    : QWidget(parent), session(this), ip(new QLineEdit(this)), port(new QLineEdit(this)),
      input(new QLineEdit(this)), nick(new QLineEdit(this)), atlas(map(1100, 580)) {
    session.rememberSeat = true;
    setWindowTitle("DeedTrip  ·  地契之旅  " DEEDTRIP_VERSION);
    setMinimumSize(880, 547);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    clock.start();
    QPixmap logo(64, 64);
    logo.fill(Qt::transparent);
    QPainter p(&logo);
    p.setRenderHint(QPainter::Antialiasing);
    art::rect(p, {0, 0, 64, 64}, 14, felt);
    icon(p, Logo, {32, 32}, 46, gold);
    p.end();
    setWindowIcon(QIcon(logo));
    nick->setObjectName("nickname");
    nick->setMaxLength(6);
    nick->setPlaceholderText("选填，最多 6 个字");
    ip->setObjectName("hostAddress");
    ip->setPlaceholderText("房主 IP 或 IP:端口");
    ip->setMaxLength(64);
    port->setText("3002");
    port->setValidator(new QIntValidator(1, 65535, port));
    input->setMaxLength(80);
    input->setPlaceholderText("输入消息，回车发送");
    for (int i = 0; i < 2; ++i) {
        auto *e = tradeCash[i] = new QLineEdit(this);
        e->setObjectName(i ? "wantCash" : "giveCash");
        e->setPlaceholderText("0");
        e->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{0,8}"), e));
        connect(e, &QLineEdit::textChanged, this, [this, i](const QString &s) {
            (i ? draft.want : draft.give).cash = s.isEmpty() ? 0 : s.toInt();
            update();
        });
    }
    for (auto edit : {nick, ip, port, input, tradeCash[0], tradeCash[1]}) {
        edit->setStyleSheet("QLineEdit {border:1px solid #DDD2BA; background:#FFFFFF; color:#1E2B2A; "
                            "border-radius:10px; padding:0 10px; selection-background-color:#13766A;} "
                            "QLineEdit:focus {border:2px solid #13766A;}");
    }
    connect(input, &QLineEdit::returnPressed, this, [this] {
        session.say(input->text());
        input->clear();
        offset = 0;
    });
    connect(&session, &Session::changed, this, &Window::changed);
    connect(&finder, &Finder::changed, this, [this] { update(); });
    connect(&session, &Session::error, this, [this](QString error) {
        const bool joining = page == Page::Connecting && !session.playing;
        home();
        if (joining)
            showPage(Page::Lan);
        problem = error;
        overlay(Dialog::Error);
    });
    connect(&frames, &QTimer::timeout, this, [this] {
        if (moving >= 0 && motion.elapsed() >= 420 + steps * 115)
            moving = -1;
        const qint64 now = clock.elapsed();
        std::erase_if(floats, [now](const Float &f) { return now - f.born > FloatLife; });
        if (!animating())
            frames.stop();
        update();
    });
    // Slow tick for the "waiting…" dots; skipped while a smoother animation runs.
    connect(&ticker, &QTimer::timeout, this, [this] {
        bool waiting = session.waiting() || page == Page::Connecting || page == Page::Lan ||
                       (page == Page::Match && session.game.phase != Phase::Finished && !session.myTurn());
        if (waiting && !frames.isActive())
            update();
    });
    ticker.start(400);
    fields();
}

double Window::factor() const {
    return std::min(width() / 1320., height() / 820.);
}
QPointF Window::delta() const {
    return {(width() - 1320 * factor()) / 2, (height() - 820 * factor()) / 2};
}
bool Window::animating() const {
    return moving >= 0 || !floats.empty() || clock.elapsed() < effectsUntil || pulsing();
}
// A soft ring around your token while the game waits for you to roll.
bool Window::pulsing() const {
    return page == Page::Match && popup == Dialog::None && moving < 0 && session.game.phase == Phase::Roll &&
           session.myTurn() && isActiveWindow();
}
void Window::kick() {
    if (animating() && !frames.isActive())
        frames.start(16);
}
void Window::effect(qint64 until) {
    effectsUntil = std::max(effectsUntil, until);
}
double Window::cashAt(int seat, qint64 now) const {
    const auto &g = session.game;
    if (g.phase == Phase::Finished || g.phase == Phase::Rescue || seat >= int(shownCash.size()))
        return g.players[seat].cash;
    const auto &t = shownCash[seat];
    if (now <= t.start)
        return t.from;
    double k = std::min(1., (now - t.start) / 600.);
    return t.from + (t.to - t.from) * (1 - std::pow(1 - k, 3));
}

void Window::fields() {
    auto position = [this](QLineEdit *e, QRectF r, bool visible) {
        double s = factor();
        e->setGeometry(QRectF(delta() + r.topLeft() * s, r.size() * s).toRect());
        e->setFont(typeface(qRound(15 * s)));
        e->setVisible(visible);
    };
    position(nick, {550, 212, 296, 36}, page == Page::Lan && popup == Dialog::None);
    position(ip, {474, 448, 214, 42}, page == Page::Lan && popup == Dialog::None);
    position(port, {696, 448, 72, 42}, page == Page::Lan && popup == Dialog::None);
    position(input, {424, 642, 472, 44}, popup == Dialog::Chat);
    for (int i = 0; i < 2; ++i)
        position(tradeCash[i], {356. + i * 402, 313, 134, 36},
                 popup == Dialog::Trade && !draft.id && draft.to >= 0);
}

void Window::resizeEvent(QResizeEvent *) {
    backdrop = {};
    fields();
}
void Window::changeEvent(QEvent *e) {
    if (e->type() == QEvent::ActivationChange) {
        kick();
        update();
    }
    QWidget::changeEvent(e);
}
void Window::showPage(Page target) {
    page = target;
    // Only listen for rooms while someone is looking for one.
    if (page == Page::Lan) {
        finderFailed = !finder.start();
        localIp = ownAddress();
    } else
        finder.stop();
    overlay(Dialog::None);
}
void Window::overlay(Dialog d) {
    popup = d;
    if (d == Dialog::Bank)
        bankAmount = LoanStep;
    pressed = {};
    hits.clear();
    offset = 0;
    if (d == Dialog::Chat)
        readCount = int(session.chat.size());
    fields();
    if (d == Dialog::Chat)
        input->setFocus();
    else if (!ip->hasFocus() && !port->hasFocus() && !nick->hasFocus())
        setFocus();
    kick();
    update();
}
void Window::home() {
    session.reset();
    session.game = Game(preferred);
    previous = {};
    moving = -1;
    floats.clear();
    frames.stop();
    input->clear();
    readCount = 0;
    shownCash.clear();
    worth.clear();
    worthAt.clear();
    worthRound = 0;
    landedAt = turnAt = confettiAt = -1;
    showPage(Page::Main);
}
void Window::escape() {
    if (popup != Dialog::None)
        overlay(Dialog::None);
    else if (page == Page::Match && session.game.phase != Phase::Finished)
        overlay(Dialog::Leave);
    else if (page != Page::Main)
        home();
    else if (isFullScreen())
        full();
}
void Window::full() {
    isFullScreen() ? showNormal() : showFullScreen();
}
void Window::changed() {
    auto &g = session.game;
    const qint64 now = clock.elapsed();
    auto target = session.reconnecting ? Page::Connecting
                  : session.choosing   ? Page::Choose
                  : session.playing    ? Page::Match
                                       : Page::Lobby;
    if (g.map().id != previous.map().id && popup == Dialog::Tile)
        overlay(Dialog::None);
    if (page != target)
        showPage(target);
    if (g.phase == Phase::Rescue && (previous.phase != Phase::Rescue || previous.current != g.current) &&
        session.myTurn() && popup != Dialog::Leave)
        overlay(Dialog::None);
    if (popup == Dialog::Portfolio && (g.phase == Phase::Finished || g.players[session.localSeat()].out ||
                                       (session.mode == Session::Shared && g.current != previous.current)))
        overlay(Dialog::None);
    if (popup == Dialog::Trade) {
        auto changedSeat = [&](int i) {
            return i >= 0 && (i >= int(g.players.size()) || i >= int(previous.players.size()) ||
                              g.players[i].assetVersion != previous.players[i].assetVersion);
        };
        if (g.phase == Phase::Finished || changedSeat(draft.from) || changedSeat(draft.to) ||
            (draft.id && std::none_of(g.trades.cbegin(), g.trades.cend(),
                                      [this](const Trade &t) { return t.id == draft.id; })))
            overlay(Dialog::None);
    }
    if (popup == Dialog::Sell && (g.phase == Phase::Finished || session.localSeat() != saleOwner ||
                                  g.players[saleOwner].assetVersion != saleVersion))
        overlay(Dialog::None);
    // Keep the bank open until the host confirms the balance change.
    if (popup == Dialog::Bank) {
        const int seat = session.localSeat();
        if (g.phase == Phase::Finished || g.players[seat].out ||
            (session.mode == Session::Shared && g.current != previous.current) ||
            g.players[seat].principal != previous.players[seat].principal)
            overlay(Dialog::None);
    }
    const bool restarted = !g.revision && previous.revision;
    if (restarted) {
        moving = -1;
        floats.clear();
        confettiAt = -1;
        overlay(Dialog::None);
    }
    if (g.revision != previous.revision && g.phase == Phase::Roll)
        moving = -1;
    bool skipMotion = page != Page::Match ||
                      (!session.online() && session.fast && !g.players.empty() && g.players[g.current].bot);
    bool moved = false;
    if (!skipMotion && g.revision != previous.revision && g.phase != Phase::Roll && g.dice &&
        previous.phase == Phase::Roll && previous.players.size() == g.players.size() &&
        previous.current == g.current) {
        moving = g.current;
        origin = previous.players[moving].position;
        steps = g.dice;
        motion.start();
        moved = true;
    }
    if (g.phase == Phase::Finished)
        moving = -1;
    // Effects wait until the token that caused them has arrived.
    const qint64 born = now + (moved ? 420 + steps * 115 : 0);
    if (shownCash.size() != g.players.size() || restarted) {
        shownCash.assign(g.players.size(), {});
        for (int i = 0; i < int(g.players.size()); ++i)
            shownCash[i] = {double(g.players[i].cash), g.players[i].cash, 0};
    }
    if (!previous.players.empty() && previous.players.size() == g.players.size() &&
        g.revision > previous.revision) {
        for (int i = 0; i < int(g.players.size()); ++i)
            if (int d = g.players[i].cash - previous.players[i].cash) {
                // A newer change replaces one that has barely started, so fast play does not stack them.
                std::erase_if(floats, [&](const Float &f) { return f.seat == i && born - f.born < 500; });
                floats.push_back({i, d, born});
                shownCash[i] = {cashAt(i, now), g.players[i].cash, born};
                effect(born + 650);
            }
    }
    for (int i = 0; i < int(g.players.size()); ++i)
        if (shownCash[i].to != g.players[i].cash)
            shownCash[i] = {double(g.players[i].cash), g.players[i].cash, 0};
    if (g.revision != previous.revision && g.dice && previous.phase == Phase::Roll &&
        g.phase != Phase::Roll) {
        landedAt = born;
        effect(born + 300);
    }
    if (!g.players.empty() && (previous.current != g.current || restarted || previous.players.empty())) {
        turnAt = now;
        effect(now + 360);
    }
    if (g.phase == Phase::Finished && previous.phase != Phase::Finished && !previous.players.empty()) {
        floats.clear();
        confettiAt = now;
        effect(now + 3700);
    }
    if (page == Page::Match)
        track();
    if (popup == Dialog::Chat)
        readCount = int(session.chat.size());
    previous = g;
    kick();
    update();
}

// Samples everyone's assets once per round for the end-of-game chart.
void Window::track() {
    const auto &g = session.game;
    if (!session.playing || g.players.empty())
        return;
    if (!g.revision || (!worth.empty() && worth.back().size() != g.players.size())) {
        worth.clear();
        worthAt.clear();
        worthRound = 0;
    }
    auto sample = [&](int round) {
        std::vector<int> v;
        for (int i = 0; i < int(g.players.size()); ++i)
            v.push_back(g.assets(i));
        worth.push_back(v);
        worthAt.push_back(round);
    };
    if (worth.empty() || (g.round > worthRound && g.phase != Phase::Finished)) {
        sample(g.round);
        worthRound = g.round;
    }
    if (g.phase == Phase::Finished && previous.phase != Phase::Finished)
        sample(0);
}
void Window::action(Action a) {
    if (moving < 0 && popup == Dialog::None)
        session.play(a);
}

void Window::hit(QRectF r, Callback callback) {
    hits.push_back({r, std::move(callback)});
}
void Window::mouseMoveEvent(QMouseEvent *e) {
    mouse = (e->position() - delta()) / factor();
    bool clickable = std::any_of(hits.begin(), hits.end(), [&](auto &h) { return h.r.contains(mouse); });
    setCursor(clickable ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}
void Window::leaveEvent(QEvent *) {
    mouse = {-1, -1};
    update();
}
void Window::mousePressEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    mouseMoveEvent(e);
    for (auto &h : hits)
        if (h.r.contains(mouse)) {
            pressed = h.r;
            break;
        }
}
void Window::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    mouseMoveEvent(e);
    auto before = pressed;
    pressed = {};
    for (auto &h : hits)
        if (h.r == before && h.r.contains(mouse)) {
            auto callback = h.run;
            callback();
            break;
        }
    update();
}
void Window::keyPressEvent(QKeyEvent *e) {
    if (e->isAutoRepeat())
        return;
    if (e->key() == Qt::Key_Escape)
        escape();
    if (e->key() == Qt::Key_F11)
        full();
    if (popup != Dialog::None || page != Page::Match)
        return;
    if (e->key() == Qt::Key_T && session.game.phase != Phase::Finished) {
        openTrade();
        return;
    }
    if (e->key() == Qt::Key_L && session.game.phase != Phase::Finished && moving < 0) {
        const auto &player = session.game.players[session.localSeat()];
        if (!player.out && !player.bot)
            overlay(Dialog::Bank);
        return;
    }
    if (!session.myTurn())
        return;
    if (e->key() == Qt::Key_Space) {
        if (session.game.phase == Phase::Roll)
            action(Action::Roll);
        else if (session.game.phase == Phase::End)
            action(Action::End);
    }
    if (e->key() == Qt::Key_B && session.game.canInvest())
        action(Action::Invest);
    if (e->key() == Qt::Key_E && session.game.phase != Phase::Roll)
        action(Action::End);
}
void Window::wheelEvent(QWheelEvent *e) {
    if (popup != Dialog::History && popup != Dialog::Chat)
        return;
    int count = int(popup == Dialog::Chat ? session.chat.size() : session.game.log.size());
    offset = std::clamp(offset + (e->angleDelta().y() > 0 ? 1 : -1), 0, std::max(0, count - 1));
    update();
}

// ---------------------------------------------------------------- controls

void Window::card(QPainter &p, QRectF r, double radius) {
    shadow(p, r, radius, 14, 8, 34);
    art::rect(p, r, radius, paper, edge);
}

void Window::button(QPainter &p, QRectF r, QString label, Callback run, bool primary, int ic, bool enabled,
                    QString key) {
    bool hover = enabled && r.contains(mouse);
    if (enabled)
        hit(r, std::move(run));
    QColor bg, fg, border;
    if (!enabled) {
        bg = border = "#ECE5D6";
        fg = "#A39B8A";
    } else if (primary) {
        bg = border = hover ? QColor("#F7C55E") : gold;
        fg = "#33260A";
    } else {
        bg = hover ? QColor("#FFF6E2") : paper;
        border = hover ? QColor("#D8C59C") : edge;
        fg = ink;
    }
    if (pressed == r)
        r.translate(0, 2);
    else
        art::rect(p, r.translated(0, 3), 12, primary && enabled ? goldDeep : QColor(70, 52, 20, 32));
    art::rect(p, r, 12, bg, border);
    if (primary && enabled) {
        QLinearGradient shine(r.topLeft(), r.bottomLeft());
        shine.setColorAt(0, QColor(255, 255, 255, 80));
        shine.setColorAt(0.55, QColor(255, 255, 255, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(shine);
        p.drawRoundedRect(r, 12, 12);
    }
    int size = r.height() >= 52 ? 18 : 16;
    if (ic >= 0) {
        icon(p, Icon(ic),
             r.center() - QPointF(QFontMetricsF(typeface(size, 700)).horizontalAdvance(label) / 2 + 6, 0), 20,
             fg);
        r.adjust(27, 0, 0, 0);
    }
    text(p, r, label, size, fg, 700);
    // Keyboard shortcut as a small keycap at the right edge.
    if (!key.isEmpty() && enabled) {
        double kw = QFontMetricsF(typeface(11, 700)).horizontalAdvance(key) + 12;
        QRectF k(r.right() - 12 - kw, r.center().y() - 10, kw, 20);
        art::rect(p, k, 5, primary ? QColor(255, 255, 255, 110) : QColor("#F1EADB"),
                  primary ? QColor(120, 80, 0, 60) : edge);
        text(p, k, key, 11, primary ? QColor("#6B4E0E") : muted, 700);
    }
}

void Window::link(QPainter &p, QRectF r, QString label, Callback run, int ic, bool dark, int size) {
    hit(r, std::move(run));
    bool hover = r.contains(mouse);
    QColor fg = dark ? (hover ? onDark : onDarkMuted) : (hover ? brand : muted);
    if (hover)
        art::rect(p, r, 9, dark ? QColor(255, 255, 255, 22) : QColor(19, 118, 106, 20));
    if (ic >= 0) {
        icon(p, Icon(ic), {label.isEmpty() ? r.center().x() : r.left() + 18, r.center().y()}, size + 4, fg);
        r.adjust(26, 0, 0, 0);
    }
    text(p, r, label, size, fg, 500);
}

void Window::choice(QPainter &p, QRectF track, QStringList labels, std::vector<int> values, int *value,
                    int minimum, int maximum, Callback changed) {
    art::rect(p, track, 12, "#EDE5D3");
    const int n = int(values.size());
    const double w = (track.width() - 6) / n;
    for (int i = 0; i < n; ++i) {
        QRectF r(track.left() + 3 + i * w, track.top() + 3, w, track.height() - 6);
        if (values[i] < minimum || values[i] > maximum) {
            text(p, r, labels[i], 15, QColor("#BEB5A4"), 500);
            continue;
        }
        bool on = values[i] == *value, hover = r.contains(mouse);
        if (on) {
            art::rect(p, r.translated(0, 2), 10, QColor(70, 52, 20, 30));
            art::rect(p, r, 10, paper, gold, 1.6);
        } else if (hover)
            art::rect(p, r, 10, QColor(255, 255, 255, 140));
        text(p, r, labels[i], 15, on ? QColor("#7A5208") : ink, on ? 700 : 500);
        hit(r, [value, v = values[i], changed] {
            *value = v;
            if (changed)
                changed();
        });
    }
}

// ---------------------------------------------------------------- frame

// Table, board frame and map never change for a given window size, so they are painted once.
void Window::paintBackdrop() {
    painted = session.game.map().id;
    const qreal dpr = devicePixelRatioF();
    backdrop = QPixmap((QSizeF(size()) * dpr).toSize());
    backdrop.setDevicePixelRatio(dpr);
    QPainter p(&backdrop);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QRadialGradient table(rect().center(), std::max(width(), height()) * 0.75);
    table.setColorAt(0, felt);
    table.setColorAt(1, feltDeep);
    p.fillRect(rect(), table);
    p.translate(delta());
    p.scale(factor(), factor());
    const QRectF frame = BoardArea.adjusted(-7, -7, 7, 7);
    shadow(p, frame, 20, 20, 12, 150);
    art::rect(p, frame, 20, slab);
    const QRectF area = interior(session.game.map());
    p.save();
    QPainterPath clip;
    clip.addRoundedRect(area, 14, 14);
    p.setClipPath(clip);
    p.drawPixmap(area, atlas, atlas.rect());
    p.restore();
    art::rect(p, area, 14, Qt::transparent, QColor(90, 70, 30, 40));
}

void Window::paintEvent(QPaintEvent *) {
    if (painted != session.game.map().id || backdrop.isNull() ||
        backdrop.devicePixelRatio() != devicePixelRatioF() ||
        backdrop.deviceIndependentSize().toSize() != size())
        paintBackdrop();
    QPainter p(this);
    p.drawPixmap(0, 0, backdrop);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    p.translate(delta());
    p.scale(factor(), factor());
    hits.clear();
    hoverSeat = -1;
    if (page == Page::Match && popup == Dialog::None)
        for (int i = 0; i < int(session.game.players.size()); ++i)
            if (seatRect(i).contains(mouse))
                hoverSeat = i;
    header(p);
    board(p);
    switch (page) {
    case Page::Main:
        start(p);
        break;
    case Page::SharedSetup:
        sharedSetup(p);
        break;
    case Page::Choose:
        takeover(p);
        break;
    case Page::Match:
        players(p);
        turn(p);
        drawPlayers(p);
        drawFloats(p);
        confetti(p);
        break;
    default:
        lobby(p);
    }
    if (popup != Dialog::None) {
        hits.clear();
        p.fillRect(QRectF(-1000, -1000, 3320, 2820), QColor(5, 18, 17, 150));
        dialog(p);
    }
}

void Window::header(QPainter &p) {
    icon(p, Logo, {38, 32}, 28, gold);
    text(p, {60, 9, 130, 46}, "DeedTrip", 23, onDark, 700, left);
    p.setPen(QColor(255, 255, 255, 40));
    p.drawLine(QPointF(189, 21), QPointF(189, 43));
    const bool match = page == Page::Match;
    QString mode = "地契之旅";
    if (match)
        mode = session.online() ? "局域网对战" : session.mode == Session::Solo ? "人机对战" : "同屏对战";
    text(p, {205, 12, 350, 40},
         mode + "    ·    " + session.game.map().name + QString("  %1 格").arg(session.game.size()), 15,
         onDarkMuted, 500, left);
    auto &g = session.game;
    if (match) {
        QRectF pill(560, 12, 200, 40);
        art::rect(p, pill, 20, QColor(255, 255, 255, 16), QColor(255, 255, 255, 34));
        QString n =
            g.limit ? QString("第 %1 / %2 轮").arg(g.round).arg(g.limit) : QString("第 %1 轮").arg(g.round);
        if (g.limit) {
            text(p, {560, 13, 200, 27}, n, 15, onDark, 700);
            art::rect(p, {605, 41, 110, 3}, 1.5, QColor(255, 255, 255, 34));
            art::rect(p, {605, 41, 110. * std::min(g.round, g.limit) / g.limit, 3}, 1.5, gold);
        } else
            text(p, pill, n, 15, onDark, 700);
    }
    // Right-hand controls, laid out from the right edge.
    double x = 1300;
    auto slot = [&x](double w) {
        x -= w;
        QRectF r(x, 12, w, 40);
        x -= 6;
        return r;
    };
    if (page != Page::Main)
        link(p, slot(108), match ? "离开对局" : "返回主页", [this] { escape(); }, Back, true);
    link(p, slot(44), {}, [this] { full(); }, Expand, true);
    link(p, slot(108), "游戏规则", [this] { overlay(Dialog::Rules); }, Book, true);
    if (match && session.online()) {
        QRectF r = slot(84);
        link(p, r, "聊天", [this] { overlay(Dialog::Chat); }, Chat, true);
        if (session.chat.size() > readCount)
            art::rect(p, {r.left() + 24, r.top() + 8, 8, 8}, 4, loss);
    }
    if (match && !session.online() && session.bots() > 0 && g.phase != Phase::Finished) {
        QRectF r = slot(150);
        bool hover = r.contains(mouse);
        hit(r, [this] {
            session.fast = !session.fast;
            if (session.fast && moving >= 0 && session.game.players[moving].bot)
                moving = -1;
        });
        if (hover)
            art::rect(p, r, 9, QColor(255, 255, 255, 22));
        QColor fg = hover ? onDark : onDarkMuted;
        icon(p, Clock, {r.left() + 20, r.center().y()}, 18, fg);
        text(p, {r.left() + 35, r.top(), 66, 40}, "电脑快进", 15, fg, 500, left);
        bool on = session.fast;
        art::rect(p, {r.left() + 107, r.top() + 11, 34, 18}, 9, on ? gold : QColor(255, 255, 255, 46));
        art::rect(p, {r.left() + (on ? 125. : 109.), r.top() + 13, 14, 14}, 7, Qt::white);
    }
    if (match && g.phase != Phase::Finished) {
        const int pending = std::count_if(g.trades.cbegin(), g.trades.cend(), [this](const Trade &t) {
            return session.mode == Session::Shared || t.to == session.seat;
        });
        QRectF deals(450, 12, 96, 40);
        art::rect(p, deals, 12, pending ? gold : QColor(255, 255, 255, 20));
        text(p, deals, pending ? QString("待交易  %1").arg(pending) : QString("交易  T"), 15,
             pending ? ink : onDark, 600);
        hit(deals, [this] { openTrade(); });
        auto r = slot(84);
        const auto &player = g.players[session.localSeat()];
        if (!player.out && !player.bot && moving < 0)
            link(p, r, "银行", [this] { overlay(Dialog::Bank); }, Bank, true);
        else {
            icon(p, Bank, {r.left() + 18, r.center().y()}, 19, muted);
            text(p, r.adjusted(26, 0, 0, 0), "银行", 15, muted, 500);
        }
    }
}

void Window::board(QPainter &p) {
    const bool match = page == Page::Match;
    // Tiles the moving token has already passed this turn.
    std::vector<bool> trail(session.game.size());
    if (moving >= 0) {
        double t = std::clamp((motion.elapsed() - 420) / 115., 0., double(steps));
        for (int k = 1; k <= int(std::ceil(t)); ++k)
            trail[(origin + k) % session.game.size()] = true;
    }
    const auto &g = session.game;
    for (int i = 0; i < g.size(); ++i) {
        QRectF cell = tileRect(BoardArea, g.map(), i);
        TileState s;
        s.hover = cell.contains(mouse) && popup == Dialog::None;
        s.active = match && g.phase != Phase::Finished && g.players[g.current].position == i && moving < 0;
        s.occupied = match && std::any_of(g.players.begin(), g.players.end(),
                                          [i](const Player &a) { return !a.out && a.position == i; });
        s.trail = trail[i];
        if (g.deeds[i].owner >= 0 && g.map()[i].kind != Kind::Utility)
            s.rent = g.rent(i);
        tile(p, cell, g.map(), i, g.deeds[i], s);
        // Hovering a player card spotlights that player's properties.
        if (hoverSeat >= 0) {
            if (g.deeds[i].owner == hoverSeat)
                art::rect(p, cell.adjusted(-1.5, -1.5, 1.5, 1.5), 10, Qt::transparent, colors[hoverSeat],
                          2.6);
            else
                art::rect(p, cell.adjusted(-1, -1, 1, 3), 10, QColor(238, 231, 214, 200));
        }
        hit(cell, [this, i] {
            selected = i;
            overlay(Dialog::Tile);
        });
    }
}

void Window::drawPlayers(QPainter &p) {
    auto &g = session.game;
    for (int i = 0; i < int(g.players.size()); ++i) {
        const auto &a = g.players[i];
        if (a.out || i == moving)
            continue;
        int n = 0, k = 0;
        for (int j = 0; j < int(g.players.size()); ++j)
            if (j != moving && !g.players[j].out && g.players[j].position == a.position) {
                if (j < i)
                    ++k;
                ++n;
            }
        auto pos = marker(a.position);
        double diameter = n == 1 ? 30 : 23;
        if (n > 1) {
            int sd = side(g.map(), a.position);
            const bool horizontal = sd == 0 || sd == 2;
            auto cell = tileRect(BoardArea, g.map(), a.position);
            int columns = sd < 0 ? (n <= 4 ? 2 : n <= 6 ? 3 : 4) : (n <= 4 ? n : (n + 1) / 2);
            int rows = (n + columns - 1) / columns;
            double along = horizontal || sd < 0 ? cell.width() : cell.height();
            double spacing = std::min(23., (along - 3) / columns);
            if (sd < 0 && g.map().id == MapId::Large)
                spacing = std::min(17., spacing);
            if (rows > 1 && sd >= 0)
                spacing = std::min(16., spacing);
            diameter = spacing;
            double u = (k % columns - (std::min(columns, n - k / columns * columns) - 1) * 0.5) * spacing;
            double v = (k / columns - (rows - 1) * 0.5) * spacing;
            pos += horizontal || sd < 0 ? QPointF(u, v) : QPointF(v, u);
        }
        if (i == g.current && pulsing()) {
            const double phase = (clock.elapsed() % 1400) / 1400.;
            p.setBrush(Qt::NoBrush);
            for (double k : {phase, std::fmod(phase + 0.5, 1.)}) {
                QColor ring = colors[i];
                ring.setAlphaF(float(0.6 * (1 - k)));
                p.setPen(QPen(ring, 2.4));
                p.drawEllipse(pos, 15 + 17 * k, 15 + 17 * k);
            }
        }
        token(p, i, pos, diameter);
    }
    if (moving >= 0) {
        double t = std::clamp((motion.elapsed() - 420) / 115., 0., double(steps));
        int start = (origin + int(t)) % session.game.size();
        t -= int(t);
        auto a = marker(start), b = marker((start + 1) % session.game.size());
        const double lift = std::sin(t * 3.14159);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(10, 25, 20, int(70 - 35 * lift)));
        p.drawEllipse(a + (b - a) * t + QPointF(0, 14), 12 - 4 * lift, 3.4 - lift);
        token(p, moving, a + (b - a) * t - QPointF(0, 16 * lift), 34);
    }
}

void Window::drawFloats(QPainter &p) {
    const qint64 now = clock.elapsed();
    const auto &g = session.game;
    const QFont f = typeface(15, 700);
    for (auto &fl : floats) {
        if (now < fl.born || fl.seat >= int(g.players.size()))
            continue;
        double t = double(now - fl.born) / FloatLife;
        double rise = 26 * (1 - std::pow(1 - t, 3));
        double alpha = t < 0.65 ? 1 : std::max(0., (1 - t) / 0.35);
        QColor c = fl.amount > 0 ? gain : loss;
        QString label = signedMoney(fl.amount);
        double w = QFontMetricsF(f).horizontalAdvance(label) + 18;
        p.save();
        p.setOpacity(alpha);
        auto pill = [&](QPointF at) {
            QRectF r(at.x() - w / 2, at.y() - 12, w, 24);
            art::rect(p, r.translated(0, 2), 12, QColor(0, 0, 0, 40));
            art::rect(p, r, 12, paper, c, 1.4);
            text(p, r, label, 15, c, 700);
        };
        // Under the cash on the player's card…
        QRectF seat = seatRect(fl.seat);
        const int cash = g.players[fl.seat].cash;
        pill({seat.right() - 14 - w / 2, seat.top() + 80 - rise * 0.5});
        // …and above the token on the board.
        if (cash || fl.amount < 0)
            pill(marker(g.players[fl.seat].position) - QPointF(0, 32 + rise));
        p.restore();
    }
}

// ---------------------------------------------------------------- home & lobby

void Window::start(QPainter &p) {
    for (int i = 0; i < seats; ++i)
        token(p, i, {660 + (i - (seats - 1) * 0.5) * 34., 210}, 24);
    QFont f("Segoe UI");
    f.setWeight(QFont::Bold);
    f.setPixelSize(86);
    f.setLetterSpacing(QFont::AbsoluteSpacing, -4);
    QFontMetricsF fm(f);
    double x = 660 - fm.horizontalAdvance("DeedTrip") / 2;
    p.setFont(f);
    p.setPen(QColor(90, 70, 30, 40));
    p.drawText(QPointF(x, 302), "DeedTrip");
    p.setPen(ink);
    p.drawText(QPointF(x, 298), "Deed");
    p.setPen(brand);
    p.drawText(QPointF(x + fm.horizontalAdvance("Deed"), 298), "Trip");
    text(p, {552, 314, 216, 34}, "地  契  之  旅", 20, ink, 600);
    p.setPen(QPen(QColor("#CDBB92"), 1.4));
    p.drawLine(QPointF(548, 331), QPointF(578, 331));
    p.drawLine(QPointF(742, 331), QPointF(772, 331));

    struct Mode {
        QString title, about;
        Icon ic;
        Callback run;
    };
    const Mode modes[] = {
        {"人机对战", QString("你与 %1 名电脑对手").arg(seats - 1), Play,
         [this] {
             session.local(Session::Solo, 1, seats - 1, rounds, preferred, rate, startingCash, soloLevels);
         }},
        {"同屏对战", "设置真人与电脑人数", Users,
         [this] {
             if (sharedHumans + sharedBots != seats) {
                 sharedHumans = seats;
                 sharedBots = 0;
             }
             showPage(Page::SharedSetup);
         }},
        {"局域网", "与同一网络的朋友联机", Network, [this] { showPage(Page::Lan); }},
    };
    for (int i = 0; i < 3; ++i) {
        const auto &m = modes[i];
        QRectF c(318 + i * 234, 380, 216, 144);
        const bool primary = i == 0, hover = c.contains(mouse);
        hit(c, m.run);
        if (pressed == c)
            c.translate(0, 2);
        else
            art::rect(p, c.translated(0, 4), 16, primary ? goldDeep : QColor(70, 52, 20, 36));
        if (hover && pressed != c)
            c.translate(0, -2);
        art::rect(p, c, 16,
                  primary ? (hover ? QColor("#F7C55E") : gold)
                  : hover ? QColor("#FFF8E8")
                          : paper,
                  primary ? QColor(Qt::transparent)
                  : hover ? QColor("#D8C59C")
                          : edge);
        if (primary) {
            QLinearGradient shine(c.topLeft(), c.bottomLeft());
            shine.setColorAt(0, QColor(255, 255, 255, 80));
            shine.setColorAt(0.6, QColor(255, 255, 255, 0));
            p.setPen(Qt::NoPen);
            p.setBrush(shine);
            p.drawRoundedRect(c, 16, 16);
        }
        QColor fg = primary ? QColor("#33260A") : ink;
        art::rect(p, {c.left() + 20, c.top() + 20, 44, 44}, 22,
                  primary ? QColor(255, 255, 255, 110) : QColor("#EEF5F2"));
        icon(p, m.ic, {c.left() + 42, c.top() + 42}, 22, primary ? fg : brand);
        icon(p, Arrow, {c.right() - 26, c.top() + 42}, 18, primary ? fg : muted);
        text(p, {c.left() + 22, c.top() + 76, 180, 30}, m.title, 20, fg, 700, left);
        text(p, {c.left() + 22, c.top() + 106, 180, 22}, m.about, 13, primary ? QColor("#6B5212") : muted,
             500, left);
    }
    // Match settings shared by the two local modes.
    const double y = 548;
    text(p, {318, y, 44, 44}, "人数", 14, muted, 600, left);
    choice(p, {363, y, 334, 44}, {"2", "3", "4", "5", "6", "7", "8"}, {2, 3, 4, 5, 6, 7, 8}, &seats);
    text(p, {741, y, 44, 44}, "轮数", 14, muted, 600, left);
    choice(p, {786, y, 216, 44}, {"20", "40", "不限"}, {20, 40, 0}, &rounds);
    text(p, {318, 608, 44, 46}, "地图", 14, muted, 600, left);
    maps(p, {363, 605, 639, 52});
    rateControl(p, 318, 663);
    button(p, {564, 663, 155, 32}, difficultySummary(soloLevels, seats - 1),
           [this] { overlay(Dialog::Bots); });
    cashControl(p, 740, 663);
}

void Window::difficultyChoice(QPainter &p, QRectF track, Difficulty value,
                              std::function<void(Difficulty)> select) {
    const bool compact = track.height() < 36;
    art::rect(p, track, 9, "#EDE5D3");
    const double w = (track.width() - 6) / 3;
    for (int i = 0; i < 3; ++i) {
        const auto level = Difficulty(i);
        QRectF cell(track.left() + 3 + i * w, track.top() + 3, w, track.height() - 6);
        const bool on = value == level;
        if (on || cell.contains(mouse))
            art::rect(p, cell, 7, paper, on ? gold : edge, 1.3);
        text(p, cell, difficultyName(level), compact ? 13 : 15, on ? QColor("#7A5208") : muted,
             on ? 700 : 500);
        hit(cell, [select, level] { select(level); });
    }
}

void Window::difficultyPanel(QPainter &p) {
    const bool shared = page == Page::SharedSetup;
    const int count = shared ? sharedBots : seats - 1;
    auto &levels = shared ? sharedLevels : soloLevels;
    const double height = 260 + 48 * count, top = (820 - height) / 2;
    card(p, {368, top, 584, height}, 22);
    auto close = [this] { overlay(Dialog::None); };
    text(p, {400, top + 20, 396, 40}, "电脑难度", 23, ink, 700, left);
    link(p, {890, top + 20, 40, 40}, {}, close, Close);
    const QString tips[] = {"低   偏爱低价地，最多升一级，只回应报价",
                            "中   预留周转金，优先凑齐同国城市，主动报价",
                            "高   预测两次掷骰的落点，权衡租金和利息，主动报价"};
    for (int i = 0; i < 3; ++i)
        text(p, {400, top + 66 + 24 * i, 506, 24}, tips[i], 14, muted, 500, left);
    rule(p, 400, top + 151, 520);
    for (int i = 0; i < count; ++i) {
        const double y = top + 164 + i * 48;
        token(p, (shared ? sharedHumans : 1) + i, {416, y + 19}, 22);
        text(p, {440, y, 132, 38}, QString("电脑 %1").arg(i + 1), 16, ink, 600, left);
        difficultyChoice(p, {579, y, 341, 38}, levels[i], [&levels, i](Difficulty d) { levels[i] = d; });
    }
    const double bottom = top + height - 70;
    link(p, {396, bottom, 173, 44}, "全部恢复中档",
         [&levels, count] { std::fill_n(levels.begin(), count, Difficulty::Medium); });
    button(p, {584, bottom, 336, 46}, "完成", close, true);
}

void Window::cashControl(QPainter &p, double x, double y) {
    const bool host = session.mode == Session::Host;
    const int value = host ? session.game.startingCash : startingCash;
    auto change = [this, host](int cash) {
        startingCash = cash;
        if (host)
            session.setCash(cash);
    };
    text(p, {x, y, 78, 32}, "初始金额", 14, ink, 600, left);
    button(p, {x + 80, y, 39, 32}, "−", [=] { change(value - CashStep); }, false, -1, value > CashStep);
    text(p, {x + 119, y, 104, 32}, money(value), 16, brand, 700);
    button(p, {x + 223, y, 39, 32}, "+", [=] { change(value + CashStep); }, false, -1, value < MaxCash);
}

void Window::rateControl(QPainter &p, double x, double y) {
    const bool host = session.mode == Session::Host;
    const int value = host ? session.game.interestRate : rate;
    auto change = [this, host](int next) {
        rate = next;
        if (host)
            session.setRate(next);
    };
    text(p, {x, y, 86, 32}, "贷款利率", 14, ink, 600, left);
    button(p, {x + 87, y, 39, 32}, "−", [=] { change(value - 1); }, false, -1, value > 0);
    text(p, {x + 126, y, 60, 32}, QString("%1%").arg(value), 16, brand, 700);
    button(p, {x + 186, y, 39, 32}, "+", [=] { change(value + 1); }, false, -1, value < MaxRate);
}

void Window::sharedSetup(QPainter &p) {
    card(p, {370, 179, 580, 508}, 22);
    text(p, {400, 200, 520, 41}, "同屏对战", 26, ink, 700);
    const int total = sharedHumans + sharedBots;
    text(p, {400, 246, 520, 26},
         QString("%1 名真人  ·  %2 名电脑  ·  共 %3 / %4 人")
             .arg(sharedHumans)
             .arg(sharedBots)
             .arg(total)
             .arg(MaxSeats),
         15, brand, 600);
    for (int i = 0; i < total; ++i)
        token(p, i, {660 + (i - (total - 1) * 0.5) * 33, 293}, 23);

    auto label = [&](double y, QString title) { text(p, {404, y, 88, 44}, title, 15, ink, 600, left); };
    label(327, "真人人数");
    choice(p, {493, 327, 423, 44}, {"1", "2", "3", "4", "5", "6", "7", "8"}, {1, 2, 3, 4, 5, 6, 7, 8},
           &sharedHumans, 1, MaxSeats, [this] {
               sharedBots = std::clamp(sharedBots, std::max(0, 2 - sharedHumans), MaxSeats - sharedHumans);
           });
    label(386, "电脑人数");
    choice(p, {493, 386, 423, 44}, {"0", "1", "2", "3", "4", "5", "6", "7"}, {0, 1, 2, 3, 4, 5, 6, 7},
           &sharedBots, std::max(0, 2 - sharedHumans), MaxSeats - sharedHumans);
    label(445, "对局轮数");
    choice(p, {493, 445, 423, 44}, {"20 轮", "40 轮", "不限"}, {20, 40, 0}, &rounds);
    maps(p, {404, 506, 512, 52});
    rateControl(p, 404, 566);
    cashControl(p, 654, 566);
    if (sharedBots)
        button(p, {404, 609, 165, 52}, difficultySummary(sharedLevels, sharedBots),
               [this] { overlay(Dialog::Bots); });
    button(
        p, sharedBots ? QRectF(583, 609, 333, 52) : QRectF(404, 609, 512, 52), "开始对局",
        [this] {
            seats = sharedHumans + sharedBots;
            session.local(Session::Shared, sharedHumans, sharedBots, rounds, preferred, rate, startingCash,
                          sharedLevels);
        },
        true, Play);
}

void Window::maps(QPainter &p, QRectF track) {
    art::rect(p, track, 12, "#EDE5D3");
    const double w = (track.width() - 6) / 3;
    for (int i = 0; i < 3; ++i) {
        const auto id = MapId(i);
        const auto &map = rich::layout(id);
        QRectF r(track.left() + 3 + i * w, track.top() + 3, w, track.height() - 6);
        bool on = session.game.map().id == id;
        if (on)
            art::rect(p, r, 10, paper, gold, 1.6);
        else if (r.contains(mouse))
            art::rect(p, r, 10, QColor(255, 255, 255, 130));
        text(p, {r.left(), r.top() + 1, w, 23}, QStringList{"小", "中", "大"}[i] + " · " + map.name, 14,
             on ? goldDeep : ink, 700);
        text(p, {r.left(), r.top() + 22, w, 21},
             QString("%1 格  ·  推荐 %2").arg(map.size()).arg(map.recommended), 12, muted, 500);
        hit(r, [this, id] {
            preferred = id;
            if (session.mode == Session::Host)
                session.setMap(id);
            else
                session.game = Game(id);
        });
    }
}

void Window::lobby(QPainter &p) {
    if (page == Page::Lan) {
        card(p, {435, 162, 450, 492}, 22);
        text(p, {460, 168, 400, 39}, "局域网对战", 23, ink, 700);
        text(p, {474, 212, 75, 36}, "我的昵称", 14, ink, 600, left);
        nearby(p, {474, 254, 372, 180});
        text(p, {474, 420, 150, 24}, "粘贴房主地址直连", 12, muted, 600, left);
        text(p, {646, 420, 200, 24}, "本机 IP  " + (localIp.isEmpty() ? QString("未联网") : localIp), 12,
             localIp.isEmpty() ? muted : brand, 600, right);
        button(p, {776, 448, 70, 42}, "加入", [this] {
            const auto parts = ip->text().trimmed().split(':');
            const auto host = parts.first().trimmed();
            const auto number = (parts.size() == 2 ? parts.last() : port->text()).trimmed().toUShort();
            if (parts.size() > 2 || !number ||
                QHostAddress(host).protocol() != QAbstractSocket::IPv4Protocol) {
                problem = "请输入有效的 IPv4 地址和端口（1–65535）";
                overlay(Dialog::Error);
                return;
            }
            connectTo(host, number);
        });
        rule(p, 474, 512, 372);
        art::rect(p, {644, 502, 32, 20}, 4, paper);
        text(p, {644, 502, 32, 20}, "或", 13, muted, 500);
        text(p, {474, 528, 80, 44}, "对局长度", 14, muted, 600, left);
        choice(p, {556, 528, 290, 44}, {"20 轮", "40 轮", "不限"}, {20, 40, 0}, &rounds);
        button(
            p, {474, 588, 372, 46}, "创建房间",
            [this] {
                addressIndex = 0;
                copiedUntil = 0;
                if (!port->hasAcceptableInput() || !session.host(port->text().toUShort(), rounds, preferred,
                                                                 nick->text(), rate, startingCash)) {
                    problem = "端口不可用，请尝试其他端口";
                    overlay(Dialog::Error);
                }
            },
            true, Network);
    }
    if (page == Page::Connecting) {
        card(p, {470, 320, 380, 200}, 22);
        int dots = int(clock.elapsed() / 400 % 4);
        text(p, {470, 352, 380, 50},
             (session.reconnecting ? "正在自动重连" : "正在连接房主") + QString(".").repeated(dots), 22, ink,
             700);
        button(p, {535, 440, 250, 46}, "取消", [this] { home(); });
    }
    if (page == Page::Lobby) {
        const bool host = session.mode == Session::Host;
        const int total = int(session.game.players.size());
        card(p, {370, 173, 580, 520}, 22);
        text(p, {405, 188, 510, 42}, "等待玩家加入", 25, ink, 700);
        if (host) {
            const auto addresses = session.endpoints();
            const QString endpoint = addresses.at(addressIndex);
            text(p, {404, 230, 284, 32}, (endpoint.startsWith("127.") ? "仅限本机  " : "直连  ") + endpoint,
                 15, brand, 600, left);
            if (addresses.size() > 1)
                link(
                    p, {680, 230, 112, 32}, "切换网卡",
                    [this, count = addresses.size()] {
                        addressIndex = (addressIndex + 1) % count;
                        copiedUntil = 0;
                    },
                    -1, false, 13);
            link(
                p, {800, 230, 116, 32}, clock.elapsed() < copiedUntil ? "已复制" : "复制地址",
                [this, endpoint] {
                    QApplication::clipboard()->setText(endpoint);
                    copiedUntil = clock.elapsed() + 1800;
                    QTimer::singleShot(1850, this, [this] { update(); });
                },
                -1, false, 14);
        } else
            text(p, {386, 234, 548, 24}, session.address, 14, brand, 600);
        text(p, {398, 264, 524, 24},
             QString("%1 位真人  ·  %2 名电脑  ·  共 %3 / 8 人  ·  %4")
                 .arg(session.humans())
                 .arg(session.bots())
                 .arg(total)
                 .arg(duration(session.game.limit)),
             15, muted, 500);
        for (int i = 0; i < MaxSeats; ++i) {
            const double y = 303 + i / 2 * 45;
            const double x = 403 + i % 2 * 264;
            bool present = i < total;
            QRectF slot(x, y, 250, 38);
            if (present) {
                art::rect(p, slot, 10, mix(paper, colors[i], 0.09), mix(edge, colors[i], 0.35));
                token(p, i, {x + 22, y + 18}, 21);
            } else {
                p.setPen(QPen(QColor("#D6CBB2"), 1.2, Qt::DashLine));
                p.setBrush(Qt::NoBrush);
                p.drawRoundedRect(slot, 10, 10);
            }
            text(p, {x + 44, y, 144, 38},
                 present ? session.game.players[i].name + (session.seat == i ? "  (我)" : "") : "空位", 15,
                 present ? ink : muted, present ? 600 : 400, left);
            if (!i)
                text(p, {x + 181, y, 55, 38}, "房主", 13, goldDeep, 700, right);
            if (present && session.game.players[i].bot) {
                const auto level = session.game.players[i].difficulty;
                if (host)
                    difficultyChoice(p, {x + 119, y + 4, 125, 30}, level,
                                     [this, index = i - session.humans()](Difficulty d) {
                                         session.setDifficulty(index, d);
                                     });
                else
                    text(p, {x + 137, y, 101, 38}, difficultyName(level) + "难度", 13, brand, 600, right);
            }
        }
        if (host) {
            rateControl(p, 403, 492);
            cashControl(p, 655, 492);
            text(p, {403, 630, 82, 36}, "电脑人数", 14, ink, 600, left);
            button(
                p, {490, 630, 50, 36}, "−", [this] { session.setBots(session.bots() - 1); }, false, -1,
                session.bots() > 0);
            text(p, {540, 630, 48, 36}, QString::number(session.bots()), 17, ink, 700);
            button(
                p, {588, 630, 50, 36}, "+", [this] { session.setBots(session.bots() + 1); }, false, -1,
                total < MaxSeats);
            maps(p, {403, 549, 514, 52});
        } else {
            text(p, {398, 510, 524, 36},
                 session.game.map().name + QString("  ·  %1 格").arg(session.game.size()), 18, brand, 700);
            text(p, {398, 551, 524, 30},
                 QString("贷款利率 %1% / 轮   ·   初始金额 %2   ·   由房主设置")
                     .arg(session.game.interestRate)
                     .arg(money(session.game.startingCash)),
                 14, muted, 500);
        }
        button(
            p, host ? QRectF(667, 624, 250, 48) : QRectF(403, 624, 514, 48),
            host ? "开始对局" : "等待房主开始", [this] { session.start(); }, true, -1, host && total >= 2);
    }
}

void Window::takeover(QPainter &p) {
    const auto &g = session.game;
    card(p, {378, 177, 564, 512}, 22);
    text(p, {396, 194, 528, 42}, "选择接管的座位", 25, ink, 700);
    text(p, {396, 238, 528, 26}, QString("第 %1 轮  ·  继承现金、贷款、地产、位置和回合进度").arg(g.round),
         14, muted, 500);
    int row = 0;
    for (int i = 1; i < int(g.players.size()); ++i) {
        auto &a = g.players[i];
        if (!session.reserved(i) && (!a.bot || a.out))
            continue;
        const double y = 280 + row++ * 56;
        QRectF r(402, y, 516, 49);
        bool available = a.bot && !session.reserved(i);
        art::rect(p, r, 12, available && r.contains(mouse) ? QColor("#E7F2EE") : cream, edge);
        token(p, i, {427, y + 24}, 22);
        text(p, {448, y + 2, 125, 24},
             a.name + (available ? " · " + difficultyName(a.difficulty) : QString()), 14, ink, 700, left);
        text(p, {448, y + 23, 132, 22}, g.map()[a.position].label(), 12, muted, 500, left);
        text(p, {577, y, 215, a.principal ? 25. : 49.},
             "现金 " + money(a.cash) + "   ·   净资产 " + money(g.assets(i)), 13, ink, 600, left);
        if (a.principal)
            text(p, {577, y + 23, 215, 22},
                 "贷款 " + money(a.principal) + "  ·  每轮利息 " + money(g.interest(a.principal)), 12, loss,
                 500, left);
        if (available) {
            art::rect(p, {810, y + 8, 95, 33}, 10, gold);
            text(p, {810, y + 8, 95, 33}, "接管", 14, ink, 700);
            hit(r, [this, i] { session.take(i); });
        } else
            text(p, {790, y, 117, 49}, QString("保留 %1 秒").arg(session.remaining(i)), 13, muted, 600);
    }
}

void Window::connectTo(QString address, quint16 number) {
    ip->setText(address);
    port->setText(QString::number(number));
    showPage(Page::Connecting);
    session.join(address, number, nick->text());
}

// Rooms announced on the local network, newest first; one click joins.
void Window::nearby(QPainter &p, QRectF box) {
    const int dots = int(clock.elapsed() / 400 % 4);
    text(p, {box.left(), box.top(), 200, 24}, "附近的房间", 14, muted, 600, left);
    if (!finderFailed)
        text(p, {box.right() - 160, box.top(), 160, 24}, "搜索中" + QString("·").repeated(dots), 12, muted,
             500, right);
    const QRectF list(box.left(), box.top() + 30, box.width(), 3 * 46 - 6);
    const auto &rooms = finder.rooms();
    if (rooms.isEmpty()) {
        p.setPen(QPen(QColor("#D6CBB2"), 1.2, Qt::DashLine));
        p.setBrush(QColor(255, 255, 255, 90));
        p.drawRoundedRect(list, 12, 12);
        icon(p, Network, {list.center().x(), list.top() + 44}, 26, QColor("#C9BD9F"));
        text(p, {list.left(), list.top() + 66, list.width(), 24},
             finderFailed            ? "无法监听局域网广播，请手动输入地址"
             : finder.incompatible() ? "发现其他版本的房间，请统一版本"
                                     : "暂未发现房间",
             14, ink, 600);
        text(p, {list.left(), list.top() + 92, list.width(), 22},
             finderFailed ? "可能有其他程序占用了端口 " + QString::number(DiscoveryPort)
                          : "跨网段可能搜不到，请粘贴房主复制的直连地址",
             12, muted, 400);
    }
    for (int i = 0; i < std::min<int>(3, int(rooms.size())); ++i) {
        const Room room = rooms[rooms.size() - 1 - i];
        const QRectF row(list.left(), list.top() + i * 46, list.width(), 40);
        const bool full = !room.playing && room.players >= MaxSeats, hover = !full && row.contains(mouse);
        art::rect(p, row, 12, hover ? QColor("#EEF6F3") : QColor("#F8F4EA"), hover ? brand : edge,
                  hover ? 1.6 : 1);
        art::rect(p, {row.left() + 8, row.top() + 6, 28, 28}, 14, "#E1EFEA");
        icon(p, Network, {row.left() + 22, row.top() + 20}, 16, brand);
        text(p, {row.left() + 44, row.top() + 2, 190, 20},
             (room.name.isEmpty() ? QString("局域网") : room.name) + " 的房间", 14, ink, 700, left);
        text(p, {row.left() + 44, row.top() + 20, 172, 18},
             room.address + ":" + QString::number(room.port) + "  ·  " + QString::number(room.rate) +
                 "% 利率",
             11, muted, 500, left);
        const QString status = room.playing
                                   ? (room.openBots ? QString("%1 可接管").arg(room.openBots) : "等待重连")
                                   : QString("%1/8 · %2 电脑").arg(room.players).arg(room.bots);
        text(p, {row.right() - 155, row.top() + 1, 94, 20}, status, 12, brand, 700, right);
        text(p, {row.right() - 155, row.top() + 20, 94, 18},
             rich::layout(room.map).name + " · " + duration(room.limit), 11, muted, 500, right);
        const QRectF go(row.right() - 54, row.top() + 7, 46, 26);
        art::rect(p, go, 13, full ? QColor("#ECE6D8") : hover ? brand : QColor("#DCEDE7"));
        text(p, go,
             full           ? "已满"
             : room.playing ? (room.openBots ? "选座" : "重连")
                            : "加入",
             12,
             full    ? muted
             : hover ? QColor(Qt::white)
                     : brand,
             700);
        if (!full)
            hit(row, [this, room] { connectTo(room.address, room.port); });
    }
    if (const int n = int(rooms.size()); n && n < 3)
        text(p, {list.left(), list.top() + n * 46, list.width(), list.height() - n * 46},
             "其他房间创建后也会出现在这里", 12, QColor("#B3AA96"), 400);
}

// ---------------------------------------------------------------- match

void Window::players(QPainter &p) {
    auto &g = session.game;
    for (int i = 0; i < int(g.players.size()); ++i) {
        const auto &a = g.players[i];
        const QColor c = colors[i];
        const QRectF slot = seatRect(i);
        const QRectF r(slot.topLeft(), QSizeF(236, 104));
        const bool live = i == g.current && g.phase != Phase::Finished;
        p.save();
        p.translate(slot.topLeft());
        p.scale(slot.width() / 236, slot.width() / 236);
        p.translate(-slot.topLeft());
        if (a.out)
            p.setOpacity(0.5);
        if (live) {
            p.setPen(Qt::NoPen);
            QColor glow = c;
            glow.setAlpha(22);
            p.setBrush(glow);
            for (int k = 4; k >= 1; --k)
                p.drawRoundedRect(r.adjusted(-2 * k, -2 * k, 2 * k, 2 * k), 16 + 2 * k, 16 + 2 * k);
        }
        shadow(p, r, 16, 10, 6, 30);
        art::rect(p, r, 16, paper, live ? c : hoverSeat == i ? mix(edge, c, 0.6) : edge, live ? 2.4 : 1.4);
        art::rect(p, {r.left() + 14, r.top() + 14, 44, 44}, 22, mix(paper, c, 0.18));
        token(p, i, {r.left() + 36, r.top() + 36}, 24);
        text(p, {r.left() + 68, r.top() + 12, 90, 26}, a.name, a.name.size() > 5 ? 14 : 16, ink, 700, left);
        QStringList tags;
        if (session.online() && i == session.seat)
            tags << "我";
        if (session.reserved(i))
            tags << QString("重连 %1s").arg(session.remaining(i));
        else if (a.bot)
            tags << (session.online() && !a.name.startsWith("电脑 ") ? QString("托管")
                                                                     : difficultyName(a.difficulty) + "难度");
        if (a.skip)
            tags << "暂停一轮";
        else if (a.out)
            tags << "已破产";
        else
            tags << "净资产 " + money(g.assets(i));
        text(p, {r.left() + 68, r.top() + 38, r.width() - 78, 20}, tags.join(" · "), 12,
             a.skip ? loss : muted, 500, left);
        text(p, {r.right() - 120, r.top() + 11, 106, 28},
             !a.out ? money(qRound(cashAt(i, clock.elapsed()))) : "破产", 20,
             a.out        ? muted
             : a.cash < 0 ? loss
                          : ink,
             700, right);
        // One chip per property, in board order and in the owner's colour.
        double x = r.left() + 16;
        int shown = 0, owned = 0;
        for (int t = 0; t < g.size(); ++t)
            if (g.deeds[t].owner == i)
                ++owned;
        if (!owned)
            text(p, {x, r.top() + 68, 200, 24}, "尚无地产", 12, muted, 400, left);
        const int capacity = int((r.width() - 28 - (a.principal ? 76 : 0)) / 15);
        if (a.principal)
            text(p, {r.right() - 90, r.top() + 67, 76, 24}, "贷款 " + money(a.principal), 12, loss, 600,
                 right);
        for (int t = 0; t < g.size() && owned; ++t) {
            if (g.deeds[t].owner != i)
                continue;
            if (shown == capacity - 2 && owned > capacity) {
                text(p, {x, r.top() + 70, 40, 20}, QString("+%1").arg(owned - shown), 12, muted, 700, left);
                break;
            }
            art::rect(p, {x, r.top() + 70, 11, 20}, 3, colors[i]);
            if (g.deeds[t].level)
                text(p, {x, r.top() + 70, 11, 20}, QString::number(g.deeds[t].level), 10, Qt::white, 700);
            x += 15;
            ++shown;
        }
        if (live) {
            QRectF tag(r.right() - 74, r.top() - 11, 60, 22);
            art::rect(p, tag, 11, c);
            text(p, tag, "行动中", 12, Qt::white, 700);
        }
        p.restore();
    }
}

void Window::turn(QPainter &p) {
    auto &g = session.game;
    if (g.phase == Phase::Finished)
        return results(p);
    auto &a = g.players[g.current];
    const qint64 now = clock.elapsed();
    const bool mine = session.myTurn(), rolling = g.phase == Phase::Roll, busy = moving >= 0;
    const QColor pc = colors[g.current];
    QString who = mine && session.mode != Session::Shared ? "你的回合" : a.name + " 的回合";
    // The turn label pops when the turn passes to someone else.
    const double pop = turnAt < 0 ? 1 : std::clamp((now - turnAt) / 320., 0., 1.);
    p.save();
    p.translate(660, 210);
    const double scale = 0.85 + 0.15 * (1 - std::pow(1 - pop, 3)) + 0.07 * std::sin(pop * 3.14159);
    p.scale(scale, scale);
    p.translate(-660, -210);
    art::rect(p, {560, 190, 200, 40}, 20, mix(paper, pc, 0.14), mix(edge, pc, 0.55), 1.4);
    token(p, g.current, {586, 210}, 20);
    text(p, {602, 190, 146, 40}, who, who.size() > 9 ? 14 : 16, ink, 700);
    p.restore();
    if (g.phase == Phase::Rescue && !busy) {
        text(p, {417, 257, 486, 50}, "破产保护", 28, loss, 700);
        text(p, {417, 310, 486, 38}, QString("现金 %1   ·   还需 %2").arg(money(a.cash), money(1 - a.cash)),
             20, ink, 700);
        text(p, {417, 356, 486, 34}, g.result + "，现金恢复到正数后继续", 15, muted, 500);
        text(p, {417, 395, 486, 32}, "剩余可借额度  " + money(LoanLimit - a.principal), 15, brand, 600);
    } else if (rolling || busy) {
        const int ms = busy ? int(motion.elapsed()) : 10000;
        const int face = ms < 420 ? (ms / 65) % 6 + 1 : g.dice ? g.dice : 5;
        const double t = std::min(1., ms / 420.);
        const double hop = ms < 420 ? -30 * std::abs(std::sin(t * 3.14159 * 2)) * (1 - t) : 0;
        p.save();
        p.translate(660, 300 + hop);
        if (ms < 420)
            p.rotate(t * 540);
        die(p, face, {0, 0}, 88);
        p.restore();
        QString title = rolling ? (g.round == 1 ? "准备出发" : "继续旅程") : QString("前进 %1 格").arg(steps);
        QString detail = rolling ? QString("当前位置  ·  %1").arg(g.map()[a.position].label()) : "";
        text(p, {410, 364, 500, 42}, title, 28, ink, 700);
        text(p, {410, 414, 500, 26}, detail, 16, muted, 500);
    } else {
        // Landed: the tile's card slides in with the roll tossed on its corner.
        const double appear = landedAt < 0 ? 1 : std::clamp((now - landedAt) / 260., 0., 1.);
        const QRectF card(520, 244, 280, 156);
        miniDeed(p, card, a.position, appear);
        p.save();
        p.setOpacity(appear);
        p.translate(card.left() + 6, card.top() + 4);
        p.rotate(-12);
        die(p, g.dice ? g.dice : 1, {0, 0}, 44);
        p.restore();
        QColor tone = resultColor(g.result);
        text(p, {410, 410, 500, 30}, g.result, 17, tone == muted ? ink : tone, 600);
    }
    if (session.reserved(g.current)) {
        art::rect(p, {508, 458, 304, 48}, 24, paper, edge);
        text(p, {508, 458, 304, 48},
             QString("等待 %1 重连  ·  %2 秒").arg(a.name).arg(session.remaining(g.current)), 16, goldDeep,
             600);
    } else if (busy || !mine) {
        int dots = int(now / 400 % 4);
        art::rect(p, {530, 458, 260, 48}, 24, QColor(255, 255, 255, 150), edge);
        text(p, {530, 458, 260, 48},
             (busy    ? "移动中"
              : a.bot ? "电脑正在行动"
                      : "等待对方操作") +
                 QString("·").repeated(dots),
             16, muted, 600);
    } else if (g.phase == Phase::Rescue) {
        button(
            p, {453, 456, 200, 54}, "银行借款", [this] { overlay(Dialog::Bank); }, true, Bank,
            a.principal < LoanLimit);
        button(
            p, {667, 456, 200, 54}, "选择地产回收", [this] { overlay(Dialog::Portfolio); }, false, House,
            std::any_of(g.deeds.cbegin(), g.deeds.cend(),
                        [&](const Deed &d) { return d.owner == g.current; }));
    } else if (rolling) {
        button(p, {545, 456, 230, 56}, "掷骰子", [this] { action(Action::Roll); }, true, Dice, true, "空格");
    } else if (g.canInvest()) {
        QString label = (g.deeds[a.position].owner < 0 ? "购入  " : "升级  ") + money(g.offer());
        button(p, {446, 456, 226, 56}, label, [this] { action(Action::Invest); }, true, House, true, "B");
        button(p, {684, 456, 190, 56}, "放弃并结束", [this] { action(Action::End); }, false, -1, true, "E");
    } else
        button(
            p, {545, 456, 230, 56}, "结束回合", [this] { action(Action::End); }, true, Arrow, true, "空格");
    feed(p);
}

// A compact deed for the tile the current player just reached.
void Window::miniDeed(QPainter &p, QRectF r, int id, double appear) {
    const auto &t = session.game.map()[id];
    const auto &g = session.game;
    const auto d = g.deeds[id];
    const double ease = 1 - std::pow(1 - appear, 3);
    p.save();
    p.setOpacity(appear);
    p.translate(r.center() + QPointF(0, 12 * (1 - ease)));
    p.scale(0.92 + 0.08 * ease, 0.92 + 0.08 * ease);
    p.translate(-r.center());
    shadow(p, r, 16, 12, 8, 40);
    art::rect(p, r, 16, paper, edge);
    const QColor band = d.owner >= 0 ? colors[d.owner] : slab,
                 fg = band.lightness() > 150 ? ink : QColor(Qt::white);
    QPainterPath clip;
    clip.addRoundedRect(r, 16, 16);
    p.save();
    p.setClipPath(clip);
    QLinearGradient shade(r.topLeft(), r.topRight());
    shade.setColorAt(0, band.lighter(110));
    shade.setColorAt(1, band.darker(106));
    p.fillRect(QRectF(r.left(), r.top(), r.width(), 44), shade);
    p.restore();
    text(p, {r.left() + 36, r.top(), 140, 44}, t.label(), 18, fg, 700, left);
    QColor sub = fg;
    sub.setAlpha(190);
    const auto set = g.citySet(id);
    text(p, {r.right() - 150, r.top(), 136, 44}, deedSubtitle(g, id, set), 12, sub, 500, right);
    const double y = r.top() + 52;
    if (t.price) {
        if (d.owner >= 0) {
            token(p, d.owner, {r.left() + 24, y + 12}, 16);
            text(p, {r.left() + 38, y, 150, 24}, g.players[d.owner].name + " 持有", 13, ink, 700, left);
        } else
            text(p, {r.left() + 16, y, 150, 24}, "无主  ·  售价 " + money(t.price), 13, ink, 700, left);
        if (t.kind == Kind::City)
            text(p, {r.right() - 120, y, 104, 24}, "升级 " + money(t.build), 12, muted, 500, right);
    }
    if (t.kind == Kind::City) {
        // Rent at every level; the current one is filled, the next upgrade is outlined.
        const bool upgrade = d.owner == g.current && g.phase == Phase::Decide && g.offer() > 0;
        const double w = (r.width() - 20 - 15) / 6;
        for (int i = 0; i < 6; ++i) {
            QRectF cell(r.left() + 10 + i * (w + 3), y + 32, w, 62);
            bool now = d.owner >= 0 && i == d.level, next = upgrade && i == d.level + 1;
            art::rect(p, cell, 8, now ? QColor("#FFF1D2") : QColor("#F6F0E3"),
                      now || next ? gold : QColor(Qt::transparent), next ? 1.4 : 1.2);
            text(p, {cell.left(), cell.top() + 6, w, 22}, i ? QString("%1级").arg(i) : "地租", 11,
                 now ? goldDeep : muted, 600);
            text(p, {cell.left(), cell.top() + 28, w, 26}, "$" + QString::number(set.rent(t.rates[i])), 11,
                 ink, 700);
        }
    } else {
        double top = t.price ? y + 30 : y + 8;
        art::rect(p, {r.left() + 14, top + 6, 40, 40}, 20, mix(paper, band, 0.16));
        p.save();
        p.setFont(typeface(13));
        p.setPen(QColor("#4E5A56"));
        QString about = t.description();
        if (d.owner >= 0 && t.kind == Kind::Airport)
            about = QString("当前机票费 %1").arg(money(g.rent(id)));
        p.drawText(QRectF(r.left() + 64, top, r.width() - 78, r.bottom() - top - 8),
                   Qt::TextWrapAnywhere | Qt::AlignVCenter, about);
        p.restore();
    }
    p.restore();
    // Icon drawn last so it sits on top of the clip.
    if (t.kind != Kind::City) {
        double top = t.price ? r.top() + 82 : r.top() + 60;
        p.save();
        p.setOpacity(appear);
        art::Icon glyph = art::Tax;
        switch (t.kind) {
        case Kind::Airport:
            glyph = art::Plane;
            break;
        case Kind::Utility:
            glyph = t.name == "自来水厂" ? art::Water : art::Power;
            break;
        case Kind::Treasure:
            glyph = art::Gift;
            break;
        case Kind::Chance:
            glyph = art::Chance;
            break;
        case Kind::Holiday:
            glyph = art::Palm;
            break;
        case Kind::Visit:
            glyph = art::Jail;
            break;
        case Kind::Detain:
            glyph = art::Lock;
            break;
        case Kind::Start:
            glyph = art::Go;
            break;
        default:
            break;
        }
        icon(p, glyph, {r.left() + 34, top + 26}, 22, band);
        p.restore();
    }
}

void Window::results(QPainter &p) {
    auto &g = session.game;
    art::rect(p, {636, 176, 48, 48}, 24, "#FFF1D2", QColor("#F2D9A0"));
    icon(p, Trophy, {660, 200}, 28, goldDeep);
    text(p, {410, 226, 500, 44}, g.result.size() > 20 ? "多人并列获胜" : g.result, 26, ink, 700);
    std::vector<int> order(g.players.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return g.ranksBefore(a, b); });
    double best = std::max(1, g.assets(order.front()));
    const bool two = order.size() > 4;
    for (int i = 0; i < int(order.size()); ++i) {
        if (two) {
            const int id = order[i];
            double x = 411 + (i / 4) * 254, y = 280 + i % 4 * 40;
            art::rect(p, {x, y, 244, 34}, 10, i == 0 ? QColor("#FFF3D6") : QColor(255, 255, 255, 190));
            text(p, {x + 5, y, 23, 34}, QString::number(i + 1), 14, i == 0 ? goldDeep : muted, 700);
            token(p, id, {x + 44, y + 17}, 19);
            text(p, {x + 63, y, 87, 34}, g.players[id].name, 14, ink, 700, left);
            text(p, {x + 144, y, 90, 34}, !g.players[id].out ? money(g.assets(id)) : "已破产", 15,
                 i == 0 ? goldDeep : ink, 700, right);
            continue;
        }
        double y = 280 + i * 40;
        int id = order[i];
        art::rect(p, {440, y, 440, 34}, 10, i == 0 ? QColor("#FFF3D6") : QColor(255, 255, 255, 170));
        text(p, {448, y, 24, 34}, QString::number(i + 1), 15, i == 0 ? goldDeep : muted, 700);
        token(p, id, {490, y + 17}, 20);
        text(p, {508, y, 110, 34}, g.players[id].name, 15, ink, 700, left);
        art::rect(p, {622, y + 14, 130, 6}, 3, QColor(0, 0, 0, 18));
        art::rect(p, {622, y + 14, std::max(6., 130 * g.assets(id) / best), 6}, 3, colors[id]);
        text(p, {760, y, 110, 34}, !g.players[id].out ? money(g.assets(id)) : "已破产", 15,
             i == 0 ? goldDeep : ink, 700, right);
    }
    bool host = session.mode != Session::Guest;
    double y = 280 + std::min(4, int(order.size())) * 40 + 8;
    button(p, {478, y, 170, 48}, host ? "再来一局" : "等待房主", [this] { session.start(); }, true, -1, host);
    button(p, {672, y, 170, 48}, "返回主页", [this] { home(); });
    chart(p, {402, 526, 516, 150});
}

// Everyone's assets round by round, one line per player, ending in their token.
void Window::chart(QPainter &p, QRectF box) {
    const auto &g = session.game;
    art::rect(p, box, 14, QColor(255, 253, 248, 215), QColor(90, 70, 30, 28));
    text(p, {box.left() + 16, box.top() + 6, 200, 26}, "净资产走势", 13, muted, 700, left);
    if (worth.size() < 2) {
        text(p, box, "对局太短，暂无走势", 13, muted, 400);
        return;
    }
    const QRectF plot(box.left() + 62, box.top() + 38, box.width() - 104, box.height() - 64);
    int peak = 1, low = 0;
    for (auto &row : worth)
        for (int v : row) {
            peak = std::max(peak, v);
            low = std::min(low, v);
        }
    // Three gridlines at a tidy step.
    double raw = (peak - low) / 3., mag = std::pow(10, std::floor(std::log10(raw))), step = mag;
    for (double m : {1., 2., 2.5, 5., 10.})
        if (m * mag >= raw) {
            step = m * mag;
            break;
        }
    const double bottom = std::floor(low / step) * step;
    const int ticks = int(std::ceil((peak - bottom) / step));
    const double span = step * ticks;
    auto short_money = [](double v) {
        return v >= 1000 ? QString("$%1k").arg(v / 1000, 0, 'f', std::fmod(v, 1000) ? 1 : 0)
                         : QString("$%1").arg(v, 0, 'f', 0);
    };
    for (int k = 0; k <= ticks; ++k) {
        double y = plot.bottom() - plot.height() * k / ticks;
        double value = bottom + step * k;
        p.setPen(QPen(value != 0 ? QColor(0, 0, 0, 18) : QColor(0, 0, 0, 45), 1));
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        text(p, {box.left() + 6, y - 9, 50, 18}, (value < 0 ? "−" : "") + short_money(std::abs(value)), 11,
             muted, 500, right);
    }
    const int n = int(worth.size());
    auto at = [&](int k, int v) {
        return QPointF(plot.left() + plot.width() * k / (n - 1),
                       plot.bottom() - plot.height() * (v - bottom) / span);
    };
    text(p, {plot.left() - 20, plot.bottom() + 4, 80, 18},
         QString("第 %1 轮").arg(std::max(1, worthAt.front())), 11, muted, 500, left);
    text(p, {plot.right() - 60, plot.bottom() + 4, 80, 18}, "终局", 11, muted, 500, right);
    for (int i = 0; i < int(g.players.size()); ++i) {
        QPainterPath line;
        for (int k = 0; k < n; ++k)
            k ? line.lineTo(at(k, worth[k][i])) : line.moveTo(at(k, worth[k][i]));
        p.setPen(QPen(colors[i], 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(line);
    }
    for (int i = 0; i < int(g.players.size()); ++i)
        token(p, i, at(n - 1, worth[n - 1][i]) + QPointF(14, 0), 15);
    // Crosshair and values for the round under the pointer.
    if (!plot.adjusted(-8, -8, 8, 8).contains(mouse))
        return;
    int k = std::clamp(int(std::lround((mouse.x() - plot.left()) / plot.width() * (n - 1))), 0, n - 1);
    double x = at(k, 0).x();
    p.setPen(QPen(QColor(0, 0, 0, 60), 1, Qt::DashLine));
    p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    const int m = int(g.players.size());
    QRectF tip(std::clamp(x - 80, box.left(), box.right() - 160), box.top() - 30 - m * 22, 160, 30 + m * 22);
    art::rect(p, tip.translated(0, 2), 10, QColor(0, 0, 0, 40));
    art::rect(p, tip, 10, paper, edge);
    text(p, {tip.left() + 12, tip.top() + 4, 136, 24},
         worthAt[k] ? QString("第 %1 轮开始").arg(worthAt[k]) : "终局", 12, muted, 700, left);
    for (int i = 0; i < m; ++i) {
        double ty = tip.top() + 28 + i * 22;
        p.setPen(QPen(paper, 2));
        p.setBrush(colors[i]);
        p.drawEllipse(at(k, worth[k][i]), 4.5, 4.5);
        token(p, i, {tip.left() + 20, ty + 11}, 13);
        text(p, {tip.left() + 32, ty, 70, 22}, g.players[i].name, 11, ink, 600, left);
        text(p, {tip.right() - 72, ty, 60, 22}, money(worth[k][i]), 12, ink, 700, right);
    }
}

// Paper confetti over the board when a match ends.
void Window::confetti(QPainter &p) {
    if (confettiAt < 0)
        return;
    const double t = (clock.elapsed() - confettiAt) / 1000.;
    if (t > 3.6)
        return;
    const QRectF area = interior(session.game.map());
    auto rnd = [](int k, int salt) {
        double v = std::sin(k * 12.9898 + salt * 78.233) * 43758.5453;
        return v - std::floor(v);
    };
    const QColor tint[] = {colors[0], colors[1], colors[2], colors[3], gold, gold};
    const double fade = std::clamp((3.6 - t) / 0.8, 0., 1.);
    p.save();
    QPainterPath clip;
    clip.addRoundedRect(area, 14, 14);
    p.setClipPath(clip);
    p.setPen(Qt::NoPen);
    for (int k = 0; k < 130; ++k) {
        double life = t - rnd(k, 1) * 0.9;
        if (life < 0)
            continue;
        double x = area.left() + rnd(k, 2) * area.width() + 24 * std::sin(life * (2 + rnd(k, 3) * 3) + k);
        double y = area.top() - 16 + life * (150 + rnd(k, 4) * 170);
        if (y > area.bottom() + 20)
            continue;
        QColor c = tint[k % 6];
        c.setAlphaF(float(fade));
        p.save();
        p.translate(x, y);
        p.rotate(life * (200 + rnd(k, 5) * 300) * (k % 2 ? 1 : -1));
        p.scale(1, std::cos(life * (4 + rnd(k, 6) * 5)));
        p.setBrush(c);
        p.drawRoundedRect(QRectF(-4, -6, 8, 12), 2, 2);
        p.restore();
    }
    p.restore();
}

// The last few log lines under the turn controls; the full log opens in a dialog.
void Window::feed(QPainter &p) {
    const auto &log = session.game.log;
    art::rect(p, {402, 526, 516, 150}, 14, QColor(255, 253, 248, 190), QColor(90, 70, 30, 28));
    text(p, {418, 532, 200, 26}, "最近动态", 13, muted, 700, left);
    link(p, {800, 531, 108, 26}, "全部记录", [this] { overlay(Dialog::History); }, History, false, 13);
    rule(p, 418, 562, 486);
    const int n = int(log.size()), shown = std::min(n, 4);
    for (int k = 0; k < shown; ++k) {
        const QString &line = log[n - shown + k];
        const bool latest = k == shown - 1;
        double y = 566 + k * 26;
        p.setPen(Qt::NoPen);
        p.setBrush(lineColor(session.game, line));
        p.drawEllipse(QPointF(424, y + 13), 3.4, 3.4);
        text(p, {436, y, 470, 26}, line, 14, latest ? ink : muted, latest ? 600 : 400, left);
    }
}

// ---------------------------------------------------------------- dialogs

void Window::journal(QPainter &p, QRectF area, const QStringList &lines) {
    if (lines.empty()) {
        text(p, area, "还没有消息", 14, muted, 400);
        return;
    }
    const QFont f = typeface(14);
    const QFontMetrics fm(f);
    const int width = int(area.width()) - 16;
    const int last = std::max(0, int(lines.size()) - offset);
    // Fill from the bottom so the newest entry stays in view.
    QList<QPair<QString, int>> list;
    double room = area.height();
    for (int i = last - 1; i >= 0; --i) {
        int h = fm.boundingRect(QRect(0, 0, width, 400), Qt::TextWrapAnywhere, lines[i]).height() + 12;
        if (room < h)
            break;
        list.prepend({lines[i], h});
        room -= h;
    }
    // Short logs read top-down; once they overflow, the newest line sits at the bottom.
    double y = area.top() + (list.size() == last ? 0 : room);
    for (int i = 0; i < list.size(); ++i) {
        auto &[s, h] = list[i];
        bool latest = i == list.size() - 1 && offset == 0;
        p.setPen(Qt::NoPen);
        p.setBrush(lineColor(session.game, s));
        p.drawEllipse(QPointF(area.left() + 4, y + 6 + fm.height() / 2.), 3.4, 3.4);
        p.setFont(f);
        p.setPen(latest ? ink : QColor("#4E5A56"));
        p.drawText(QRectF(area.left() + 16, y + 6, width, h - 12), Qt::TextWrapAnywhere | Qt::AlignTop, s);
        y += h;
    }
    if (offset > 0)
        text(p, {area.left(), area.bottom() + 2, area.width(), 18}, QString("↓ 下方还有 %1 条").arg(offset),
             12, brand, 600);
}

void Window::dialog(QPainter &p) {
    auto close = [this] { overlay(Dialog::None); };
    switch (popup) {
    case Dialog::Bots:
        return difficultyPanel(p);
    case Dialog::Trade:
        return tradePanel(p);
    case Dialog::Sell:
        return salePanel(p);
    case Dialog::Portfolio:
        return portfolio(p);
    case Dialog::Bank:
        return bank(p);
    case Dialog::Tile:
        return deed(p, {423, 206, 474, 408});
    case Dialog::History:
    case Dialog::Chat: {
        const bool chat = popup == Dialog::Chat;
        QRectF box(400, 100, 520, 620);
        card(p, box, 22);
        icon(p, chat ? Chat : History, {440, 140}, 22, brand);
        text(p, {460, 120, 300, 40}, chat ? "房间聊天" : "对局记录", 20, ink, 700, left);
        link(p, {box.right() - 56, 120, 40, 40}, {}, close, Close);
        rule(p, 424, 172, 472);
        journal(p, {424, 184, 472, chat ? 440. : 500.}, chat ? session.chat : session.game.log);
        if (!chat)
            text(p, {424, 690, 472, 22}, "滚动鼠标滚轮查看更早的记录", 12, muted, 400);
        return;
    }
    case Dialog::Rules: {
        QRectF box(350, 118, 620, 584);
        card(p, box, 22);
        link(p, {box.right() - 56, 132, 40, 40}, {}, close, Close);
        text(p, {460, 150, 400, 45}, "游戏规则", 26, ink, 700);
        QStringList lines = {
            QString("每人初始 %1，轮流掷骰子。所有人行动一次为一轮。")
                .arg(
                    money(session.playing || page == Page::Lobby ? session.game.startingCash : startingCash)),
            "经过起点获得 $200，正好停在起点共获得 $300。",
            "抵达空地可以购入，回到自己的城市可以升级，最高 5 级。",
            "国旗标国家，色条标地主。点自己的地产可按总投入的 70% 回收。",
            "同国城市集齐后租金提高。3 城加 20%，4 城加 30%。",
            "现金为零仍可行动。负数时须借款或卖地恢复正余额，否则破产。",
            QString("最多借 $1,000，按剩余本金每轮收取 %1% 利息，可提前还款。")
                .arg(session.playing || page == Page::Lobby ? session.game.interestRate : rate),
            "到达轮数上限后，按现金加地产与升级投入、减未还本金排名。",
            "按 T 交易现金与地产。任一方资产变化，相关报价立即失效。"};
        for (int i = 0; i < lines.size(); ++i) {
            double y = 204. + i * 32;
            art::rect(p, {389, y + 6, 22, 22}, 11, "#FFF1D2");
            text(p, {389, y + 6, 22, 22}, QString::number(i + 1), 12, goldDeep, 700);
            text(p, {422, y, 520, 34}, lines[i], 15, ink, 400, left);
        }
        rule(p, 389, 496, 542);
        const QFont kf = typeface(13, 700), df = typeface(14);
        auto keys = [&](double y, std::initializer_list<std::pair<const char *, const char *>> list) {
            double x = 389;
            for (auto [key, what] : list) {
                double kw = QFontMetricsF(kf).horizontalAdvance(key) + 18;
                art::rect(p, {x, y + 2, kw, 26}, 6, "#E3D8BF");
                art::rect(p, {x, y, kw, 26}, 6, "#FBF7EE", edge);
                text(p, {x, y, kw, 26}, key, 13, ink, 700);
                x += kw + 8;
                double dw = QFontMetricsF(df).horizontalAdvance(what);
                text(p, {x, y, dw + 4, 26}, what, 14, muted, 400, left);
                x += dw + 26;
            }
        };
        keys(512, {{"空格", "掷骰 / 结束"}, {"B", "购买或升级"}, {"E", "结束回合"}, {"L", "银行"}});
        keys(548, {{"F11", "全屏"}, {"Esc", "返回"}, {"滚轮", "翻看记录与聊天"}});
        text(p, {380, 580, 560, 28}, "联机掉线保留座位 60 秒，超时由电脑托管。新玩家可选择接管电脑。", 14,
             brand, 500);
        button(p, {534, 620, 252, 48}, "知道了", close, true);
        return;
    }
    case Dialog::Leave:
    case Dialog::Error: {
        const bool leave = popup == Dialog::Leave;
        QRectF box(440, 255, 440, 310);
        card(p, box, 22);
        art::rect(p, {630, 287, 60, 60}, 30, leave ? QColor("#FBE3DC") : QColor("#FFF1D2"));
        icon(p, leave ? Back : Network, {660, 317}, 28, leave ? loss : goldDeep);
        text(p, {460, 360, 400, 40}, leave ? "离开当前对局？" : "连接提示", 22, ink, 700);
        QString info = session.mode == Session::Guest  ? "保留座位 60 秒，超时后由电脑接管"
                       : session.mode == Session::Host ? "房间将关闭，所有玩家都会离开"
                                                       : "当前进度不会保存";
        p.setFont(typeface(15, 500));
        p.setPen(muted);
        p.drawText(QRectF(460, 401, 400, 70), Qt::AlignCenter | Qt::TextWrapAnywhere, leave ? info : problem);
        if (leave) {
            button(p, {466, 478, 186, 50}, "离开对局", [this] { home(); });
            button(p, {668, 478, 186, 50}, "继续游戏", close, true);
        } else
            button(p, {540, 478, 240, 50}, "知道了", close, true);
        return;
    }
    case Dialog::None:
        return;
    }
}

void Window::bank(QPainter &p) {
    const auto &g = session.game;
    const int seat = session.localSeat();
    const auto &a = g.players[seat];
    const bool borrow = g.canBank(seat, Action::Borrow, bankAmount);
    const bool repay = g.canBank(seat, Action::Repay, bankAmount);
    const auto close = [this] { overlay(Dialog::None); };
    card(p, {350, 168, 620, 484}, 22);
    icon(p, Bank, {398, 210}, 26, brand);
    text(p, {424, 190, 120, 40}, "银行", 22, ink, 700, left);
    if (g.phase != Phase::Rescue || seat == g.current)
        link(p, {548, 190, 145, 40}, "地产回收", [this] { overlay(Dialog::Portfolio); }, House);
    token(p, seat, {754, 210}, 18);
    text(p, {774, 190, 126, 40}, a.name, 15, ink, 600, left);
    link(p, {914, 190, 40, 40}, {}, close, Close);

    art::rect(p, {380, 248, 560, 86}, 14, cream);
    auto balance = [&](double x, const QString &label, int amount, QColor color) {
        text(p, {x, 258, 140, 24}, label, 13, muted, 500);
        text(p, {x, 283, 140, 38}, money(amount), 20, color, 700);
    };
    balance(380, "现金", a.cash, ink);
    balance(520, "可借额度", LoanLimit - a.principal, brand);
    balance(660, "未还本金", a.principal, ink);
    balance(800, "本轮利息", g.interest(a.principal), g.interest(a.principal) ? loss : ink);
    text(p, {380, 350, 560, 28}, "选择金额", 15, ink, 700, left);
    text(p, {380, 350, 560, 28}, session.myTurn() ? "借还不消耗回合" : "轮到你时可借款，现在可提前还款", 13,
         muted, 500, right);
    QStringList labels;
    std::vector<int> amounts;
    for (int n = LoanStep; n <= LoanLimit; n += LoanStep) {
        labels << QString::number(n);
        amounts.push_back(n);
    }
    choice(p, {380, 386, 560, 46}, labels, amounts, &bankAmount, LoanStep, LoanLimit);
    button(
        p, {380, 457, 271, 48}, "借入 " + money(bankAmount),
        [this] { session.play(Action::Borrow, bankAmount); }, true, -1, borrow);
    button(
        p, {669, 457, 271, 48}, "还款 " + money(bankAmount),
        [this] { session.play(Action::Repay, bankAmount); }, false, -1, repay);
    auto after = [&g](int principal) { return "操作后每轮利息 " + money(g.interest(principal)); };
    text(p, {380, 512, 271, 26},
         borrow ? after(a.principal + bankAmount) : (session.myTurn() ? "超出可借额度" : "仅限自己回合借款"),
         13, muted, 500);
    text(p, {669, 512, 271, 26},
         repay ? after(a.principal - bankAmount)
               : (!a.principal               ? "暂无贷款"
                  : bankAmount > a.principal ? "超过未还本金"
                                             : "现金不足"),
         13, muted, 500);
    rule(p, 380, 551, 560);
    text(p, {380, 562, 560, 28},
         QString("每轮结束时按剩余本金收取 %1% 单利，负余额须借款或卖地自救。").arg(g.interestRate), 14, ink,
         500);
    const bool risk = repay && a.cash - bankAmount < g.interest(a.principal - bankAmount);
    text(p, {380, 594, 560, 26},
         risk ? "还款后现金不足以支付本轮利息，请预留资金。" : "净资产已扣除未还本金。按 Esc 返回棋盘。", 13,
         risk ? loss : muted, 500);
}

// A tile's details, laid out like a property deed card.
void Window::deed(QPainter &p, QRectF box) {
    auto &t = session.game.map()[selected];
    auto &g = session.game;
    auto d = g.deeds[selected];
    auto close = [this] { overlay(Dialog::None); };
    card(p, box, 22);
    QColor band = d.owner >= 0 ? colors[d.owner] : t.price ? slab : tileColor(t);
    QColor fg = band.lightness() > 150 ? ink : QColor(Qt::white);
    QPainterPath clip;
    clip.addRoundedRect(box, 22, 22);
    p.save();
    p.setClipPath(clip);
    QRectF head(box.left(), box.top(), box.width(), 116);
    QLinearGradient shade(head.topLeft(), head.bottomRight());
    shade.setColorAt(0, band.lighter(112));
    shade.setColorAt(1, band.darker(108));
    p.fillRect(head, shade);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 26));
    p.drawEllipse(QPointF(box.right() - 40, box.top() + 10), 90, 90);
    p.restore();
    text(p, {box.left() + 32, box.top() + 26, box.width() - 64, 46}, t.label(), 28, fg, 700);
    QColor sub = fg;
    sub.setAlpha(200);
    const auto set = g.citySet(selected);
    text(p, {box.left() + 32, box.top() + 70, box.width() - 64, 26}, deedSubtitle(g, selected, set), 14, sub,
         500);
    QRectF x(box.right() - 52, box.top() + 12, 40, 40);
    hit(x, close);
    if (x.contains(mouse))
        art::rect(p, x, 10, QColor(255, 255, 255, 50));
    icon(p, Close, x.center(), 19, fg);
    const double y = box.top() + 136;
    if (t.price) {
        if (d.owner >= 0) {
            token(p, d.owner, {box.left() + 44, y + 16}, 20);
            text(p, {box.left() + 62, y, 220, 32}, g.players[d.owner].name + " 持有", 16, ink, 700, left);
        } else
            text(p, {box.left() + 32, y, 220, 32}, "无主地产", 16, muted, 600, left);
        text(p, {box.right() - 232, y, 200, 32}, "售价 " + money(t.price), 16, brand, 700, right);
        rule(p, box.left() + 32, y + 44, box.width() - 64);
    }
    QString description = t.description();
    if (t.kind == Kind::City)
        description += set.complete() ? "   ·   租金表已含加成"
                                      : QString("   ·   集齐后租金 +%1%").arg(set.bonusPercent());
    text(p, {box.left() + 20, t.price ? y + 50 : y + 40, box.width() - 40, 34}, description, 15, muted, 500);
    const double table = box.top() + 229;
    if (t.kind == Kind::City) {
        for (int i = 0; i < 6; ++i) {
            QRectF cell(box.left() + 35 + i * 68, table, 64, 64);
            bool now = i == d.level && d.owner >= 0;
            art::rect(p, cell, 10, now ? QColor("#FFF1D2") : QColor("#F8F3E8"),
                      now ? gold : QColor(Qt::transparent), 1.6);
            text(p, {cell.left(), table + 6, 64, 24}, i ? QString("%1 级").arg(i) : "地租", 12,
                 now ? goldDeep : muted, 600);
            text(p, {cell.left(), table + 30, 64, 28}, money(set.rent(t.rates[i])), 15, ink, 700);
        }
        QStringList cities;
        for (const auto &city : g.map().tiles)
            if (city.kind == Kind::City && city.group == t.group)
                cities << city.name;
        text(p, {box.left() + 20, table + 71, box.width() - 40, 24}, cities.join("  ·  "), 13,
             set.complete() ? brand : muted, 600);
    } else if (d.owner >= 0 && t.kind == Kind::Airport) {
        QRectF r(box.center().x() - 140, table + 6, 280, 50);
        art::rect(p, r, 12, "#F8F3E8");
        text(p, r, "当前机票费 " + money(g.rent(selected)), 17, ink, 700);
    }
    if (page == Page::Match && g.phase != Phase::Finished && d.owner >= 0 && d.owner == session.localSeat() &&
        (g.phase != Phase::Rescue || d.owner == g.current) && !g.players[d.owner].bot) {
        button(p, {box.left() + 30, box.top() + 334, 242, 48}, "银行回收  " + money(g.resale(selected)),
               [this, owner = d.owner] {
                   saleOwner = owner;
                   saleVersion = session.game.players[owner].assetVersion;
                   overlay(Dialog::Sell);
               });
        button(p, {box.left() + 284, box.top() + 334, 160, 48}, "返回棋盘", close, true);
        return;
    }
    button(p, {box.center().x() - 129, box.top() + (t.kind == Kind::City ? 334 : 317), 258, 49}, "返回棋盘",
           close, true);
}
