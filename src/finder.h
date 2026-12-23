#pragma once
#include "game.h"
#include <QElapsedTimer>
#include <QNetworkAddressEntry>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>

namespace rich {
// Hosts announce their room on this UDP port; joining players listen for it.
constexpr int Protocol = 5;
constexpr quint16 DiscoveryPort = 3003;

struct Room {
    QString id, name, address;
    quint16 port = 0;
    int players = 0, limit = 0;
    qint64 seen = 0;
    MapId map = MapId::Medium;
    int bots = 0, openBots = 0, waiting = 0;
    bool playing = false;
    int rate = DefaultRate;
};

// One announcement datagram: who is hosting, on which TCP port, and how full the room is.
// A closed announcement tells listeners to forget the room right away.
QByteArray announcement(const QString &id, const QString &name, quint16 port, int players, int limit,
                        MapId map, int bots, bool playing, int openBots, int waiting, bool closed = false,
                        int rate = DefaultRate);
// This computer's usable IPv4 addresses, skipping loopback, link-local and proxy/VPN fake-IP ranges.
QList<QNetworkAddressEntry> lanAddresses();
// The address other players on the LAN would most likely use to reach this computer, or empty.
QString ownAddress();

// Collects room announcements on the local network and forgets rooms that go quiet.
class Finder : public QObject {
    Q_OBJECT
  public:
    explicit Finder(QObject *parent = nullptr);
    bool start();
    void stop();
    bool listening() const { return socket.state() == QAbstractSocket::BoundState; }
    bool incompatible() const { return mismatchUntil && clock.elapsed() < mismatchUntil; }
    const QList<Room> &rooms() const { return found; }
  signals:
    void changed();

  private:
    QUdpSocket socket;
    QTimer sweep;
    QElapsedTimer clock;
    QList<Room> found;
    QList<QNetworkAddressEntry> local;
    void read();
    qint64 mismatchUntil = 0;
};
} // namespace rich
