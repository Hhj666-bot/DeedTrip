#include "finder.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <algorithm>

namespace rich {
namespace {
constexpr qint64 Forget = 3500; // A room that has not announced itself for this long is gone.
}

static bool usable(const QHostAddress &ip) {
    // 198.18.0.0/15 is what proxy tools hand out as fake addresses; nobody can connect to it.
    return ip.protocol() == QAbstractSocket::IPv4Protocol && !ip.isLoopback() && !ip.isLinkLocal() &&
           !ip.isInSubnet(QHostAddress("198.18.0.0"), 15) && ip != QHostAddress::AnyIPv4;
}

QList<QNetworkAddressEntry> lanAddresses() {
    QList<QNetworkAddressEntry> out;
    for (const auto &face : QNetworkInterface::allInterfaces())
        if (face.flags().testFlags(QNetworkInterface::IsUp | QNetworkInterface::IsRunning))
            for (const auto &entry : face.addressEntries())
                if (usable(entry.ip()))
                    out << entry;
    return out;
}

QString ownAddress() {
    // Real Wi-Fi or Ethernet first; VPN, VM and container adapters only if nothing else exists.
    static const QStringList virtualNames{
        "virtual", "vmware", "virtualbox", "vbox",     "hyper-v",    "vethernet", "wsl",   "docker",   "tap",
        "tun",     "vpn",    "tailscale",  "zerotier", "anyconnect", "meta",      "clash", "bluetooth"};
    QString best;
    int bestScore = -100;
    for (const auto &face : QNetworkInterface::allInterfaces()) {
        if (!face.flags().testFlags(QNetworkInterface::IsUp | QNetworkInterface::IsRunning))
            continue;
        const QString name = (face.humanReadableName() + " " + face.name()).toLower();
        int score = face.type() == QNetworkInterface::Wifi       ? 3
                    : face.type() == QNetworkInterface::Ethernet ? 2
                                                                 : 0;
        if (std::any_of(virtualNames.begin(), virtualNames.end(),
                        [&](const QString &v) { return name.contains(v); }))
            score -= 10;
        for (const auto &entry : face.addressEntries()) {
            const auto ip = entry.ip();
            if (!usable(ip))
                continue;
            const bool lan = ip.isInSubnet(QHostAddress("192.168.0.0"), 16) ||
                             ip.isInSubnet(QHostAddress("10.0.0.0"), 8) ||
                             ip.isInSubnet(QHostAddress("172.16.0.0"), 12);
            if (score + lan > bestScore)
                bestScore = score + lan, best = ip.toString();
        }
    }
    return best;
}

QByteArray announcement(const QString &id, const QString &name, const QStringList &ips, quint16 port,
                        int players, int limit, MapId map, int bots, bool playing, int openBots, int waiting,
                        bool closed) {
    QJsonObject o{{"deedtrip", "room"},
                  {"protocol", Protocol},
                  {"map", int(map)},
                  {"bots", bots},
                  {"playing", playing},
                  {"openBots", openBots},
                  {"waiting", waiting},
                  {"id", id},
                  {"name", name},
                  {"port", port},
                  {"players", players},
                  {"limit", limit},
                  {"ips", QJsonArray::fromStringList(ips)}};
    if (closed)
        o["closed"] = true;
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

Finder::Finder(QObject *parent) : QObject(parent) {
    connect(&socket, &QUdpSocket::readyRead, this, &Finder::read);
    connect(&sweep, &QTimer::timeout, this, [this] {
        const qint64 now = clock.elapsed();
        if (found.removeIf([now](const Room &r) { return now - r.seen > Forget; }))
            emit changed();
    });
}

bool Finder::start() {
    if (listening())
        return true;
    // Shared binding lets several game windows on one computer listen at once.
    if (!socket.bind(QHostAddress::AnyIPv4, DiscoveryPort,
                     QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint))
        return false;
    local = lanAddresses();
    clock.start();
    sweep.start(1000);
    return true;
}

void Finder::stop() {
    socket.close();
    sweep.stop();
    if (!found.isEmpty()) {
        found.clear();
        emit changed();
    }
}

void Finder::read() {
    bool dirty = false;
    while (socket.hasPendingDatagrams()) {
        const auto datagram = socket.receiveDatagram(2048);
        const auto doc = QJsonDocument::fromJson(datagram.data());
        bool ipv4 = false;
        const quint32 sender = datagram.senderAddress().toIPv4Address(&ipv4);
        if (!doc.isObject() || !ipv4)
            continue;
        const auto o = doc.object();
        QStringList ips;
        for (const auto &v : o["ips"].toArray())
            if (ips.size() < 8)
                ips << v.toString();
        Room r{o["id"].toString().left(16),
               o["name"].toString().simplified().left(24),
               reach(QHostAddress(sender), ips),
               quint16(o["port"].toInt()),
               o["players"].toInt(),
               o["limit"].toInt(-1),
               clock.elapsed()};
        if (o["deedtrip"].toString() != "room" || o["protocol"].toInt() != Protocol || r.id.isEmpty())
            continue;
        if (o["closed"].toBool()) {
            dirty |= found.removeIf([&](const Room &x) { return x.id == r.id; }) > 0;
            continue;
        }
        const int id = o["map"].toInt(-1);
        r.bots = o["bots"].toInt(-1);
        if (!r.port || !validMap(id) || r.players < 1 || r.players > MaxSeats || r.bots < 0 ||
            r.bots >= r.players || r.limit < 0 || r.limit > 1000)
            continue;
        r.map = MapId(id);
        r.playing = o["playing"].toBool();
        r.openBots = o["openBots"].toInt();
        r.waiting = o["waiting"].toInt();
        if (r.openBots < 0 || r.openBots >= r.players || r.waiting < 0 || r.waiting >= r.players)
            continue;
        auto it = std::find_if(found.begin(), found.end(), [&](const Room &x) { return x.id == r.id; });
        if (it == found.end()) {
            found.append(r);
            dirty = true;
            continue;
        }
        if (it->address != r.address || it->players != r.players || it->limit != r.limit ||
            it->port != r.port || it->map != r.map || it->bots != r.bots || it->playing != r.playing ||
            it->openBots != r.openBots || it->waiting != r.waiting)
            dirty = true;
        *it = r;
    }
    if (dirty)
        emit changed();
}

// Picks the address this computer should dial to reach a host.
QString Finder::reach(const QHostAddress &sender, const QStringList &ips) const {
    QList<QHostAddress> theirs;
    for (const auto &s : ips)
        if (QHostAddress ip(s); usable(ip))
            theirs << ip;
    // The host is this very computer.
    for (const auto &ip : theirs)
        if (std::any_of(local.begin(), local.end(), [&](const auto &e) { return e.ip() == ip; }))
            return "127.0.0.1";
    if (theirs.isEmpty() && sender.isLoopback())
        return "127.0.0.1";
    // An address on a network we share.
    for (const auto &ip : theirs)
        for (const auto &e : local)
            if (e.prefixLength() > 0 && ip.isInSubnet(e.ip(), e.prefixLength()))
                return ip.toString();
    if (usable(sender))
        return sender.toString();
    return theirs.isEmpty() ? sender.toString() : theirs.front().toString();
}
} // namespace rich
