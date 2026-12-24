#pragma once
#include "game.h"
#include <QTcpServer>
#include <QTcpSocket>
#include <QJsonObject>
#include <QTimer>
#include <QUdpSocket>
#include <QElapsedTimer>
#include <QSet>

namespace rich {
class Session : public QObject {
    Q_OBJECT
  public:
    enum Mode { Idle, Solo, Shared, Host, Guest };
    explicit Session(QObject *parent = nullptr, int graceMs = 60000);
    bool choosing = false, reconnecting = false, rememberSeat = false;
    int remaining(int id) const;
    int available() const;
    void take(int id);
    bool reserved(int id) const { return due.contains(id); }
    bool waiting() const { return !due.isEmpty(); }
    ~Session() override { reset(); }
    Game game;
    Mode mode = Idle;
    bool playing = false;
    bool fast = false;
    int seat = 0;
    QStringList chat;
    QString address;
    QStringList endpoints() const;
    bool online() const { return mode == Host || mode == Guest; }
    bool myTurn() const;
    void local(Mode localMode, int people, int computers, int rounds, MapId map = MapId::Medium,
               int rate = DefaultRate, int cash = DefaultCash, const std::vector<Difficulty> &levels = {});
    bool host(quint16 port, int rounds, MapId map = MapId::Medium, QString name = {}, int rate = DefaultRate,
              int cash = DefaultCash);
    void setCash(int cash);
    void propose(Trade t);
    void answer(int actor, int id, bool accept);
    void setRate(int rate);
    void setBots(int count);
    void setDifficulty(int botIndex, Difficulty difficulty);
    void setMap(MapId map);
    int bots() const { return addedBots; }
    int humans() const { return int(game.players.size()) - addedBots; }
    void join(const QString &ip, quint16 port, QString name = {});
    void start();
    int localSeat() const { return mode == Shared ? game.current : seat; }
    void play(Action action, int amount = LoanStep);
    void say(QString message);
    void reset();
  signals:
    void changed();
    void error(QString message);

  private:
    std::mt19937 random{std::random_device{}()};
    int addedBots = 0; // Voluntary opponents occupy the last seats. Offline humans keep their seats.
    std::vector<Difficulty> hostLevels;
    void rebuildLobby();
    QTcpServer server;
    QList<QTcpSocket *> peers;
    // Handshaking sockets and unseated visitors never own a turn.
    QSet<QTcpSocket *> visitors;
    QHash<QTcpSocket *, qint64> activity;
    QSet<int> planned;
    QHash<int, QString> tickets;
    QHash<int, qint64> due;
    QElapsedTimer elapsed;
    int grace;
    QString previousRoom, ticket, hostIp, nickname;
    quint16 hostPort = 0;
    qint64 retryUntil = 0;
    QTimer pulse, retry;
    void tick();
    void dial();
    void reconnect();
    void admit(QTcpSocket *s, const QJsonObject &o);
    void assign(QTcpSocket *s, int id);
    void refuse(QTcpSocket *s, QString why);
    void sendState(QTcpSocket *s, int id, QJsonObject packet);
    QTimer bot;
    QTimer timeout;
    // While the host's room is open it is announced on the local network once a second.
    QUdpSocket beacon;
    QTimer announce;
    QString room;
    QList<QHostAddress> targets;
    QStringList lan;
    bool advertised = false;
    void advertise();
    void watch(QTcpSocket *socket);
    void receive(QTcpSocket *socket, const QJsonObject &object);
    void drop(QTcpSocket *socket);
    void refresh();
    void addMessage(int id, QString line);
    void advance(int actor, Action action, int amount);
    int nextTrade = 1;
    void submit(Trade t);
};
} // namespace rich
