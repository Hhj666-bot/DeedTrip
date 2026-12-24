#include "session.h"
#include "finder.h"
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSettings>
#include <QUuid>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkProxy>

namespace rich {
namespace {
constexpr int FrameLimit = 65536;
QString label(int id) {
    return QString("玩家 %1").arg(id + 1);
}
QString displayName(const Game &game, int seat, QString name) {
    // Keep a single line and reserve enough room for the cash balance on narrow cards.
    static const QRegularExpression controls("[\\p{Cc}\\p{Cf}]");
    name = name.simplified().remove(controls).trimmed().left(6);
    if (!name.isEmpty() && name.back().isHighSurrogate())
        name.chop(1);
    if (name.isEmpty() || name.startsWith("电脑 "))
        name = label(seat);
    auto used = [&](QString candidate) {
        for (int i = 0; i < int(game.players.size()); ++i)
            if (i != seat && game.players[i].name == candidate)
                return true;
        return false;
    };
    QString result = name;
    for (int suffix = 2; used(result); ++suffix) {
        QString base = name.left(5);
        if (!base.isEmpty() && base.back().isHighSurrogate())
            base.chop(1);
        result = base + QString::number(suffix);
    }
    return result;
}

void sendFrame(QTcpSocket *s, const QJsonObject &object) {
    if (s->bytesToWrite() > FrameLimit * 8) {
        QTimer::singleShot(0, s, &QTcpSocket::abort);
        return;
    }
    s->write(QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n');
}
QJsonObject packTrade(const Trade &t) {
    auto pack = [](const Bundle &part) {
        QJsonArray lots;
        for (int pos : part.lots)
            lots.append(pos);
        return QJsonObject{{"cash", part.cash}, {"lots", lots}};
    };
    return {{"from", t.from}, {"to", t.to}, {"id", t.id}, {"give", pack(t.give)}, {"want", pack(t.want)}};
}

Trade unpackTrade(const QJsonObject &o) {
    auto read = [](const QJsonObject &part) {
        Bundle b;
        b.cash = part["cash"].toInt(-1);
        if (!part["lots"].isArray())
            b.cash = -1;
        for (auto pos : part["lots"].toArray())
            b.lots.append(pos.toInt(-1));
        return b;
    };
    return {o["from"].toInt(-1), o["to"].toInt(-1), read(o["give"].toObject()), read(o["want"].toObject()),
            o["id"].toInt()};
}

QJsonObject snapshot(const Session &room) {
    const auto &g = room.game;
    QJsonArray people, deeds, trades;
    for (const auto &t : g.trades)
        trades.append(packTrade(t));
    for (auto &p : g.players)
        people.append(QJsonArray{p.name, p.bot, p.cash, p.position, p.skip, p.principal, p.assetVersion,
                                 p.out, int(p.difficulty)});
    for (auto &d : g.deeds)
        deeds.append(QJsonArray{d.owner, d.level});
    return {{"protocol", Protocol},
            {"map", int(g.map().id)},
            {"bots", room.bots()},
            {"playing", room.playing},
            {"players", people},
            {"deeds", deeds},
            {"round", g.round},
            {"limit", g.limit},
            {"rate", g.interestRate},
            {"startingCash", g.startingCash},
            {"trades", trades},
            {"current", g.current},
            {"dice", g.dice},
            {"revision", g.revision},
            {"phase", int(g.phase)},
            {"result", g.result},
            {"log", QJsonArray::fromStringList(g.log)},
            {"chat", QJsonArray::fromStringList(room.chat)}};
}
bool restore(Session &room, const QJsonObject &o) {
    int map = o["map"].toInt(-1);
    if (!validMap(map))
        return false;
    Game g{MapId(map)};
    int bots = o["bots"].toInt(-1);
    const auto people = o["players"].toArray(), deeds = o["deeds"].toArray();
    int n = int(people.size()), seat = o["seat"].toInt(-1);
    g.current = o["current"].toInt(-1);
    int phase = o["phase"].toInt(-1);
    if (o["protocol"].toInt() != Protocol || n < 2 || n > MaxSeats || bots < 0 || bots >= n ||
        (seat != -1 && (seat < 1 || seat >= n)) || g.current < 0 || g.current >= n || phase < 0 ||
        phase > int(Phase::Rescue) || deeds.size() != g.size())
        return false;
    for (auto entry : people) {
        auto a = entry.toArray();
        if (a.size() != 9 || !validDifficulty(a[8].toInt(-1)))
            return false;
        Player p{a[0].toString().left(12), a[1].toBool(), a[2].toInt(-1), a[3].toInt(-1), a[4].toBool()};
        p.principal = a[5].toInt(-1);
        p.assetVersion = a[6].toInt();
        p.out = a[7].toBool();
        p.difficulty = Difficulty(a[8].toInt());
        if (p.position < 0 || p.position >= g.size() || p.cash < -10000 ||
            (p.cash < 0 && phase != int(Phase::Rescue)) || p.cash > 100000000 || p.principal < 0 ||
            p.principal > LoanLimit || p.principal % LoanStep || (p.out && (p.cash || p.principal)))
            return false;
        g.players.push_back(p);
    }
    for (int i = 0; i < g.size(); ++i) {
        auto a = deeds[i].toArray();
        if (a.size() != 2)
            return false;
        Deed d{a[0].toInt(-2), a[1].toInt(-1)};
        if (d.owner < -1 || d.owner >= n || d.level < 0 || d.level > 5)
            return false;
        g.deeds[i] = d;
    }
    g.round = o["round"].toInt();
    g.limit = o["limit"].toInt();
    g.interestRate = o["rate"].toInt(-1);
    g.startingCash = o["startingCash"].toInt();
    if (!validRate(g.interestRate) || !validCash(g.startingCash))
        return false;
    g.revision = o["revision"].toInt();
    g.dice = o["dice"].toInt();
    if (g.dice < 0 || g.dice > 6 || g.round < 1)
        return false;
    g.phase = Phase(phase);
    for (auto entry : o["trades"].toArray()) {
        const auto t = unpackTrade(entry.toObject());
        if (t.id <= 0 || !g.validTrade(t) || g.trades.size() >= MaxSeats)
            return false;
        g.trades.append(t);
    }
    g.result = o["result"].toString().left(80);
    for (auto e : o["log"].toArray())
        g.record(e.toString().left(120));
    room.chat.clear();
    for (auto e : o["chat"].toArray())
        room.chat << e.toString().left(120);
    room.seat = seat;
    room.playing = o["playing"].toBool();
    room.game = std::move(g);
    return true;
}
} // namespace

Session::Session(QObject *parent, int graceMs) : QObject(parent), grace(graceMs) {
    server.setProxy(QNetworkProxy::NoProxy);
    beacon.setProxy(QNetworkProxy::NoProxy);
    elapsed.start();
    retry.setSingleShot(true);
    connect(&retry, &QTimer::timeout, this, &Session::dial);
    connect(&pulse, &QTimer::timeout, this, &Session::tick);
    bot.setSingleShot(true);
    timeout.setSingleShot(true);
    connect(&announce, &QTimer::timeout, this, &Session::advertise);
    connect(&timeout, &QTimer::timeout, this, [this] {
        if (reconnecting) {
            reconnect();
            return;
        }
        const bool connected = !peers.isEmpty() && peers.first()->state() == QAbstractSocket::ConnectedState;
        const auto endpoint = address;
        reset();
        emit error(connected ? endpoint + " 已连接，但房间未响应。请核对游戏端口和版本。"
                             : "连接 " + endpoint +
                                   " 超时。请检查房主防火墙及网络隔离，或改用允许设备互访的热点。");
    });
    connect(&bot, &QTimer::timeout, this, [this] {
        if (playing && game.players[game.current].bot)
            advance(game.current, game.strategy(), LoanStep);
    });
    connect(&server, &QTcpServer::newConnection, this, [this] {
        while (auto *s = server.nextPendingConnection()) {
            if (visitors.size() >= 16) {
                refuse(s, "等待连接的人数过多");
                continue;
            }
            visitors.insert(s);
            watch(s);
            sendFrame(s, {{"hello", Protocol}, {"room", room}});
        }
    });
}

bool Session::myTurn() const {
    return playing && !reconnecting && !choosing && game.phase != Phase::Finished &&
           !game.players[game.current].bot && (mode == Shared || seat == game.current);
}

void Session::reset() {
    mode = Idle;
    addedBots = 0;
    hostLevels.clear();
    bot.stop();
    timeout.stop();
    server.close();
    advertise();
    pulse.stop();
    retry.stop();
    reconnecting = choosing = false;
    for (auto *s : activity.keys()) {
        s->disconnect(this);
        s->abort();
        s->deleteLater();
    }
    planned.clear();
    visitors.clear();
    activity.clear();
    tickets.clear();
    due.clear();
    peers.clear();
    chat.clear();
    game = {};
    seat = 0;
    playing = false;
    address.clear();
}

void Session::local(Mode localMode, int people, int computers, int rounds, MapId map, int rate, int cash,
                    const std::vector<Difficulty> &levels) {
    if ((localMode != Shared && localMode != Solo) || (localMode == Solo && people != 1) || people < 1 ||
        people > MaxSeats || computers < 0 || computers > MaxSeats - people || people + computers < 2 ||
        !validMap(int(map)) || !validRate(rate) || !validCash(cash))
        return;
    reset();
    game = Game(map, rate, cash);
    mode = localMode;
    game.limit = rounds;
    addedBots = computers;
    for (int i = 0; i < people; ++i)
        game.players.push_back({mode == Solo ? QString("我") : label(i)});
    for (int i = 0; i < computers; ++i) {
        game.players.push_back({QString("电脑 %1").arg(i + 1), true});
        if (i < int(levels.size()) && validDifficulty(int(levels[i])))
            game.players.back().difficulty = levels[i];
    }
    start();
}

bool Session::host(quint16 port, int rounds, MapId map, QString name, int rate, int cash) {
    if (!validMap(int(map)) || !validRate(rate) || !validCash(cash))
        return false;
    reset();
    game = Game(map, rate, cash);
    if (!server.listen(QHostAddress::AnyIPv4, port))
        return false;
    mode = Host;
    nickname = displayName(game, 0, name);
    game.limit = rounds;

    lan.clear();
    targets = {QHostAddress::Broadcast, QHostAddress::LocalHost};
    const auto preferred = ownAddress();
    if (!preferred.isEmpty())
        lan << preferred;
    for (const auto &entry : lanAddresses()) {
        if (!lan.contains(entry.ip().toString()))
            lan << entry.ip().toString();
        if (!entry.broadcast().isNull() && !targets.contains(entry.broadcast()))
            targets << entry.broadcast();
    }
    if (lan.isEmpty())
        lan << "127.0.0.1";
    address = lan.join(" / ") + "   ·   " + QString::number(server.serverPort());
    room = QString::number(QRandomGenerator::global()->generate64(), 16);
    pulse.start(500);
    rebuildLobby();
    return true;
}

QStringList Session::endpoints() const {
    QStringList result;
    for (const auto &ip : lan)
        result << ip + ":" + QString::number(server.serverPort());
    return result;
}

void Session::setBots(int count) {
    if (mode != Host || playing || count < 0 || count > MaxSeats - 1 - peers.size())
        return;
    addedBots = count;
    hostLevels.resize(count, Difficulty::Medium);
    rebuildLobby();
}

void Session::setDifficulty(int botIndex, Difficulty difficulty) {
    if (mode != Host || playing || botIndex < 0 || botIndex >= addedBots || !validDifficulty(int(difficulty)))
        return;
    hostLevels[botIndex] = difficulty;
    game.players[humans() + botIndex].difficulty = difficulty;
    refresh();
}

void Session::setCash(int cash) {
    if (mode != Host || playing || !validCash(cash))
        return;
    game.startingCash = cash;
    refresh();
}

void Session::setRate(int rate) {
    if (mode != Host || playing || !validRate(rate))
        return;
    game.interestRate = rate;
    refresh();
}

void Session::setMap(MapId id) {
    if (mode != Host || playing || !validMap(int(id)))
        return;
    int rounds = game.limit;
    game = Game(id, game.interestRate, game.startingCash);
    game.limit = rounds;
    rebuildLobby();
}

void Session::rebuildLobby() {
    game.players.clear();
    game.players.push_back({nickname});
    for (auto *s : std::as_const(peers)) {
        const int i = int(game.players.size());
        game.players.push_back({displayName(game, i, s->property("nickname").toString())});
    }
    for (int i = 1; i <= addedBots; ++i) {
        game.players.push_back({QString("电脑 %1").arg(i), true});
        game.players.back().difficulty = hostLevels[i - 1];
    }
    if (!announce.isActive())
        announce.start(1000);
    refresh();
}

void Session::advertise() {
    const bool open = mode == Host && server.isListening() &&
                      (!playing || (game.phase != Phase::Finished && (available() > 0 || waiting())));
    if (!open && !advertised)
        return;
    const auto packet =
        announcement(room, nickname, server.serverPort(), int(game.players.size()), game.limit, game.map().id,
                     addedBots, playing, available(), int(due.size()), !open, game.interestRate);
    for (const auto &target : std::as_const(targets))
        beacon.writeDatagram(packet, target, DiscoveryPort);
    advertised = open;
    if (!open)
        announce.stop();
    else if (!announce.isActive())
        announce.start(1000);
}

void Session::join(const QString &ip, quint16 port, QString name) {
    reset();
    mode = Guest;
    nickname = name;
    seat = -1;
    address = ip + ":" + QString::number(port);
    hostIp = ip;
    hostPort = port;
    pulse.start(500);
    dial();
}

void Session::dial() {
    auto *s = new QTcpSocket(this);
    s->setProxy(QNetworkProxy::NoProxy);
    peers.append(s);
    watch(s);
    timeout.start(reconnecting ? 3000 : 6500);
    s->connectToHost(hostIp, hostPort);
}

void Session::reconnect() {
    timeout.stop();
    for (auto *s : std::as_const(peers)) {
        activity.remove(s);
        s->disconnect(this);
        s->abort();
        s->deleteLater();
    }
    peers.clear();
    if (!reconnecting)
        retryUntil = elapsed.elapsed() + 60000;
    if (elapsed.elapsed() >= retryUntil) {
        reset();
        emit error("自动重连超时，可从附近的房间重新加入");
        return;
    }
    reconnecting = true;
    retry.start(1200);
    emit changed();
}

int Session::remaining(int id) const {
    return int(std::max<qint64>(0, due.value(id) - elapsed.elapsed() + 999) / 1000);
}
int Session::available() const {
    return int(
        std::count_if(game.players.begin(), game.players.end(), [](auto &p) { return p.bot && !p.out; }));
}

void Session::tick() {
    const auto now = elapsed.elapsed();
    for (auto *s : activity.keys()) {
        if (!activity.contains(s))
            continue;
        if (now - activity.value(s) > 10000) {
            drop(s);
            continue;
        }
        if (mode == Host && now - activity.value(s) > 2000)
            sendFrame(s, {{"ping", true}});
    }
    if (mode != Host)
        return;
    bool changed = false;
    for (int id : due.keys())
        if (now >= due[id]) {
            due.remove(id);
            tickets.remove(id);
            game.players[id].bot = true;
            game.players[id].difficulty = Difficulty::Medium;
            game.record(game.players[id].name + "  重连超时，电脑接管");
            changed = true;
        }
    if (changed)
        refresh();
}

void Session::watch(QTcpSocket *s) {
    activity.insert(s, elapsed.elapsed());
    s->setReadBufferSize(FrameLimit + 1);
    connect(s, &QTcpSocket::readyRead, this, [this, s] {
        while (s->canReadLine()) {
            auto frame = s->readLine(FrameLimit + 1);
            auto doc = QJsonDocument::fromJson(frame);
            if (!frame.endsWith('\n') || !doc.isObject()) {
                drop(s);
                return;
            }
            activity[s] = elapsed.elapsed();
            receive(s, doc.object());
            if (!activity.contains(s))
                return;
        }
        if (s->bytesAvailable() >= FrameLimit)
            drop(s);
    });
    connect(s, &QTcpSocket::disconnected, this, [this, s] { drop(s); });
    connect(s, &QTcpSocket::errorOccurred, this, [this, s] { drop(s); });
}

void Session::drop(QTcpSocket *s) {
    if (!activity.contains(s))
        return;
    if (visitors.remove(s)) {
        activity.remove(s);
        s->disconnect(this);
        s->abort();
        s->deleteLater();
        return;
    }
    int id = int(peers.indexOf(s)) + 1;
    if (!id)
        return;
    if (mode == Guest) {
        if (reconnecting || (playing && seat > 0 && game.phase != Phase::Finished)) {
            reconnect();
            return;
        }
        QString message = "与房主的连接已断开";
        if (seat < 0) {
            switch (s->error()) {
            case QAbstractSocket::ConnectionRefusedError:
                message = address + " 拒绝连接。请确认房间已创建，并核对房主地址和端口。";
                break;
            case QAbstractSocket::NetworkError:
            case QAbstractSocket::SocketTimeoutError:
                message = "无法连通 " + address + "。请检查网络隔离、防火墙或代理，或尝试同一热点。";
                break;
            case QAbstractSocket::RemoteHostClosedError:
                message = address + " 已关闭连接。请核对房间状态和双方版本。";
                break;
            default:
                message = address + " 连接失败，" + s->errorString();
            }
        }
        reset();
        emit error(message);
        return;
    }
    activity.remove(s);
    s->disconnect(this);
    s->abort();
    s->deleteLater();
    if (playing) {
        // Never renumber seats in a running match.
        peers[id - 1] = nullptr;
        if (game.phase != Phase::Finished && !game.players[id].out) {
            due[id] = elapsed.elapsed() + grace;
            game.invalidateOffers(id);
            game.record(game.players[id].name + "  已掉线，等待重连");
        }
    } else {
        peers.removeAt(id - 1);
        tickets.remove(id);
        for (int i = id; i <= peers.size(); ++i)
            tickets[i] = tickets.take(i + 1);
        rebuildLobby();
        return;
    }
    refresh();
}

void Session::refuse(QTcpSocket *s, QString why) {
    visitors.remove(s);
    activity.remove(s);
    s->disconnect(this);
    sendFrame(s, {{"error", why}});
    connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
    s->disconnectFromHost();
}

void Session::assign(QTcpSocket *s, int id) {
    visitors.remove(s);
    peers[id - 1] = s;
    due.remove(id);
    tickets[id] = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (!playing) {
        rebuildLobby();
        return;
    }
    auto &p = game.players[id];
    if (p.bot) {
        game.invalidateOffers(id);
        if (planned.remove(id))
            --addedBots;
        const auto oldName = p.name;
        p.name = displayName(game, id, s->property("nickname").toString());
        game.record(p.name + "  已接管 " + oldName + " 的座位");
        if (game.current == id)
            bot.stop();
        p.bot = false;
        p.difficulty = Difficulty::Medium;
    } else
        game.record(p.name + "  已重新连接");
    s->setProperty("nickname", p.name);
    refresh();
}

void Session::admit(QTcpSocket *s, const QJsonObject &o) {
    if (!s->property("ready").toBool()) {
        if (o["join"].toInt() != Protocol) {
            refuse(s, "请使用相同版本的 DeedTrip");
            return;
        }
        s->setProperty("ready", true);
        s->setProperty("nickname", o["name"].toString().left(30));
        if (!playing) {
            if (game.players.size() >= MaxSeats) {
                refuse(s, "房间已满");
                return;
            }
            peers.append(nullptr);
            assign(s, int(peers.size()));
            return;
        }
        // The old TCP connection may still appear alive after a network change.
        // Only an automatic retry with its original ticket may replace this socket.
        if (o["retry"].toBool() && game.phase != Phase::Finished) {
            for (int id : tickets.keys())
                if (peers[id - 1] && !tickets.value(id).isEmpty() && tickets[id] == o["resume"].toString()) {
                    auto *old = peers[id - 1];
                    activity.remove(old);
                    old->disconnect(this);
                    old->abort();
                    old->deleteLater();
                    assign(s, id);
                    return;
                }
        }
        for (int id : due.keys())
            if (remaining(id) > 0 && !tickets.value(id).isEmpty() &&
                tickets.value(id) == o["resume"].toString()) {
                assign(s, id);
                return;
            }
    }
    if (!playing || game.phase == Phase::Finished || (!available() && !waiting())) {
        refuse(s, "当前没有可接管的电脑座位");
        return;
    }
    const int id = o["take"].toInt(-1);
    if (id > 0 && id < int(game.players.size()) && game.players[id].bot && !game.players[id].out &&
        !peers[id - 1]) {
        assign(s, id);
        return;
    }
    sendState(s, -1, snapshot(*this));
}

void Session::take(int id) {
    if (mode == Guest && choosing && !peers.empty())
        sendFrame(peers.first(), {{"take", id}});
}

void Session::sendState(QTcpSocket *s, int id, QJsonObject packet) {
    packet["seat"] = id;
    if (id > 0)
        packet["ticket"] = tickets.value(id);
    else
        packet.remove("chat");
    QJsonObject timers;
    for (int i : due.keys())
        timers[QString::number(i)] = remaining(i);
    packet["waiting"] = timers;
    sendFrame(s, packet);
}

void Session::receive(QTcpSocket *s, const QJsonObject &o) {
    if (mode == Guest) {
        if (o.contains("ping")) {
            sendFrame(s, {{"pong", true}});
            return;
        }
        if (o.contains("hello") && o["hello"].toInt() != Protocol) {
            reset();
            emit error("游戏版本不兼容，请双方使用相同版本的 DeedTrip。");
            return;
        }
        if (o["hello"].toInt() == Protocol && timeout.isActive()) {
            QString incoming = o["room"].toString();
            if (reconnecting && previousRoom != incoming) {
                reset();
                emit error("原房间已关闭");
                return;
            }
            if (previousRoom != incoming) {
                previousRoom = incoming;
                ticket.clear();
                if (rememberSeat) {
                    QSettings prefs("DeedTrip", "LAN");
                    if (prefs.value("room").toString() == incoming)
                        ticket = prefs.value("ticket").toString();
                }
            }
            sendFrame(s,
                      {{"join", Protocol}, {"resume", ticket}, {"name", nickname}, {"retry", reconnecting}});
            return;
        }
        timeout.stop();
        if (!restore(*this, o)) {
            reset();
            emit error(o["error"].toString("房间数据无效，请确认游戏版本"));
            return;
        }
        if (seat > 0 && ticket != o["ticket"].toString()) {
            ticket = o["ticket"].toString();
            if (rememberSeat) {
                QSettings prefs("DeedTrip", "LAN");
                prefs.setValue("room", previousRoom);
                prefs.setValue("ticket", ticket);
            }
        }
        addedBots = o["bots"].toInt();
        reconnecting = false;
        choosing = seat < 0;
        due.clear();
        auto timers = o["waiting"].toObject();
        for (int i = 1; i < int(game.players.size()); ++i)
            if (timers.contains(QString::number(i)))
                due[i] = elapsed.elapsed() + 1000 * std::clamp(timers[QString::number(i)].toInt(), 0, 60);
        emit changed();
        return;
    }
    if (o.contains("pong"))
        return;
    if (visitors.contains(s)) {
        admit(s, o);
        return;
    }
    int id = int(peers.indexOf(s)) + 1;
    if (o.contains("chat"))
        addMessage(id, o["chat"].toString());
    else if (playing && id > 0 && o.contains("proposal")) {
        auto t = unpackTrade(o["proposal"].toObject());
        t.from = id;
        if (game.validTrade(t) && game.players[id].assetVersion == o["senderVersion"].toInt(-1) &&
            game.players[t.to].assetVersion == o["targetVersion"].toInt(-1))
            submit(t);
    } else if (playing && id > 0 && o["accept"].isBool()) {
        if (game.answer(id, o["tradeId"].toInt(), o["accept"].toBool()))
            refresh();
    } else if (playing && id > 0 && game.revision == o["revision"].toInt(-1)) {
        int a = o["action"].toInt(-1);
        if (a >= 0 && a <= int(Action::Sell))
            advance(id, Action(a), o["amount"].toInt(0));
    }
}

void Session::start() {
    if (mode == Guest || game.players.size() < 2)
        return;
    bot.stop();
    if (mode == Host && playing) {
        // Compact occupied seats only between games. Keep unclaimed, host-added bots.
        QHash<int, QString> compact;
        hostLevels.clear();
        for (int i = 1; i < int(game.players.size()); ++i)
            if (planned.contains(i))
                hostLevels.push_back(game.players[i].difficulty);
        for (int i = 0; i < peers.size(); ++i)
            if (peers[i])
                compact.insert(int(compact.size()) + 1, tickets.value(i + 1));
        tickets = compact;
        due.clear();
        peers.removeAll(nullptr);
        playing = false;
        int rounds = game.limit;
        game = Game(game.map().id, game.interestRate, game.startingCash);
        game.limit = rounds;
        rebuildLobby();
        if (game.players.size() < 2)
            return;
    }
    Game fresh(game.map().id, game.interestRate, game.startingCash);
    fresh.limit = game.limit;
    for (auto &p : game.players) {
        fresh.players.push_back({p.name, p.bot, fresh.startingCash});
        fresh.players.back().difficulty = p.difficulty;
    }
    game = std::move(fresh);
    playing = game.players.size() >= 2;
    planned.clear();
    if (mode == Host && playing)
        while (peers.size() + 1 < int(game.players.size())) {
            peers.append(nullptr);
            planned.insert(int(peers.size()));
        }
    if (playing)
        game.record(QString("对局开始，每位玩家获得 $%1").arg(game.startingCash));
    refresh();
}

void Session::play(Action action, int amount) {
    const int actor = localSeat();
    if (!playing || reconnecting || choosing || actor < 0 || game.players[actor].bot ||
        (!myTurn() && action != Action::Repay && action != Action::Sell))
        return;
    if (mode == Guest)
        sendFrame(peers.first(), {{"action", int(action)}, {"amount", amount}, {"revision", game.revision}});
    else
        advance(actor, action, amount);
}

void Session::advance(int actor, Action action, int amount) {
    const auto previous = game.phase;
    if (game.act(actor, action, random, amount)) {
        if (game.phase == Phase::Roll && previous != Phase::Roll && !reserved(game.current) &&
            game.requestTrade(nextTrade))
            ++nextTrade;
        refresh();
    }
}

void Session::submit(Trade t) {
    t.id = nextTrade++;
    if (!reserved(t.to) && game.propose(t))
        refresh();
}

void Session::propose(Trade t) {
    if (!playing || reconnecting || choosing || (mode != Shared && t.from != seat) || !game.validTrade(t) ||
        game.players[t.from].bot || reserved(t.to))
        return;
    if (mode == Guest)
        sendFrame(peers.first(), {{"proposal", packTrade(t)},
                                  {"senderVersion", game.players[t.from].assetVersion},
                                  {"targetVersion", game.players[t.to].assetVersion}});
    else
        submit(t);
}

void Session::answer(int actor, int id, bool accept) {
    if (!playing || reconnecting || choosing || (mode != Shared && actor != seat))
        return;
    if (mode == Guest)
        sendFrame(peers.first(), {{"tradeId", id}, {"accept", accept}});
    else if (game.answer(actor, id, accept))
        refresh();
}

void Session::say(QString message) {
    if (!online() || reconnecting || seat < 0 || message.trimmed().isEmpty())
        return;
    if (mode == Guest)
        sendFrame(peers.first(), {{"chat", message.left(80)}});
    else
        addMessage(0, message);
}

void Session::addMessage(int id, QString line) {
    line = line.simplified().left(80);
    if (line.isEmpty())
        return;
    chat << game.players.at(id).name + "  " + line;
    if (chat.size() > 30)
        chat.removeFirst();
    refresh();
}

void Session::refresh() {
    if (mode == Host) {
        if (game.phase == Phase::Finished)
            due.clear();
        for (int id : due.keys())
            if (game.players[id].out)
                due.remove(id);
        advertise();
        auto packet = snapshot(*this);
        for (int i = 0; i < peers.size(); ++i)
            if (peers[i])
                sendState(peers[i], i + 1, packet);
        for (auto *s : visitors.values())
            if (s->property("ready").toBool()) {
                if (!playing || game.phase == Phase::Finished || (!available() && !waiting()))
                    refuse(s, "当前没有可接管的电脑座位");
                else
                    sendState(s, -1, packet);
            }
    }
    if (playing && game.phase != Phase::Finished && game.players[game.current].bot && !bot.isActive()) {
        const int delay = game.phase == Phase::Roll ? 480 : 810 + 115 * game.dice;
        bot.start(!online() && fast ? 135 : delay);
    }
    emit changed();
}
} // namespace rich
