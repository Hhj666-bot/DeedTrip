#pragma once
#include "session.h"
#include "finder.h"
#include "art.h"
#include <QWidget>
#include <QLineEdit>
#include <QElapsedTimer>
#include <functional>

// The whole game is painted on a 1320 × 820 canvas that scales with the window.
// The board fills the canvas; menus, player cards and turn controls live inside it.
class Window : public QWidget {
  public:
    explicit Window(QWidget *parent = nullptr);

  protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void leaveEvent(QEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void changeEvent(QEvent *) override;

  private:
    enum class Page { Main, SharedSetup, Lan, Lobby, Connecting, Choose, Match };
    enum class Dialog { None, Rules, Leave, Tile, Error, History, Chat, Bank, Trade, Sell, Portfolio, Bots };
    using Callback = std::function<void()>;
    struct Hit {
        QRectF r;
        Callback run;
    };
    // A cash change that rises and fades next to the player who gained or paid it.
    struct Float {
        int seat, amount;
        qint64 born;
    };
    // Cash shown on a player card rolls from one value to the next.
    struct Tween {
        double from = 0;
        int to = 0;
        qint64 start = 0;
    };
    std::vector<Hit> hits;
    std::vector<Float> floats;
    Page page = Page::Main;
    Dialog popup = Dialog::None;
    rich::Session session;
    rich::Finder finder;
    bool finderFailed = false;
    QString localIp;
    int rate = rich::DefaultRate, addressIndex = 0;
    qint64 copiedUntil = 0;
    void rateControl(QPainter &, double x, double y);
    int startingCash = rich::DefaultCash;
    void cashControl(QPainter &, double x, double y);
    rich::Trade draft;
    std::array<QLineEdit *, 2> tradeCash;
    std::array<int, 2> lotPage{};
    int tradeActor = -1;
    void openTrade();
    void prepareTrade(int actor, int target);
    void tradePanel(QPainter &);
    void salePanel(QPainter &);
    void portfolio(QPainter &);
    int saleVersion = -1, saleOwner = -1;
    rich::Game previous;
    QLineEdit *ip, *port, *input, *nick;
    QPixmap atlas, backdrop;
    std::vector<Tween> shownCash;
    std::vector<std::vector<int>> worth; // Each player's assets at the start of every round…
    std::vector<int> worthAt;            // …and which round that was (0 marks the final tally).
    int worthRound = 0, hoverSeat = -1;
    // Clock times of one-shot effects; effectsUntil keeps frames running until they finish.
    qint64 landedAt = -1, turnAt = -1, confettiAt = -1, effectsUntil = 0;
    QPointF mouse{-1, -1};
    QRectF pressed;
    QElapsedTimer motion, clock;
    QTimer frames, ticker;
    rich::MapId preferred = rich::MapId::Medium;
    rich::MapId painted = rich::MapId::Medium;
    void maps(QPainter &, QRectF);
    void takeover(QPainter &);
    QRectF seatRect(int seat) const;
    QPointF marker(int pos) const;
    int sharedHumans = 4, sharedBots = 0;
    std::vector<rich::Difficulty> soloLevels =
        std::vector<rich::Difficulty>(rich::MaxSeats - 1, rich::Difficulty::Medium);
    std::vector<rich::Difficulty> sharedLevels = soloLevels;
    void difficultyPanel(QPainter &);
    void difficultyChoice(QPainter &, QRectF, rich::Difficulty, std::function<void(rich::Difficulty)>);
    int seats = 4, rounds = 20, selected = -1, offset = 0, readCount = 0;
    int bankAmount = rich::LoanStep;
    QString problem;
    int moving = -1, origin = 0, steps = 0;
    double factor() const;
    QPointF delta() const;
    bool animating() const;
    bool pulsing() const;
    void kick();
    void effect(qint64 until);
    double cashAt(int seat, qint64 now) const;
    void track();
    void fields();
    void showPage(Page);
    void overlay(Dialog);
    void home();
    void escape();
    void changed();
    void full();
    void action(rich::Action);
    // Screens and parts of them.
    void header(QPainter &);
    void board(QPainter &);
    void lobby(QPainter &);
    void nearby(QPainter &, QRectF);
    void connectTo(QString address, quint16 port);
    void start(QPainter &);
    void sharedSetup(QPainter &);
    void turn(QPainter &);
    void results(QPainter &);
    void players(QPainter &);
    void feed(QPainter &);
    void dialog(QPainter &);
    void bank(QPainter &);
    void deed(QPainter &, QRectF box);
    void journal(QPainter &, QRectF area, const QStringList &);
    void drawPlayers(QPainter &);
    void drawFloats(QPainter &);
    void miniDeed(QPainter &, QRectF, int id, double appear);
    void chart(QPainter &, QRectF);
    void confetti(QPainter &);
    void paintBackdrop();
    // Controls.
    void card(QPainter &, QRectF, double radius = 18);
    void button(QPainter &, QRectF, QString, Callback, bool primary = false, int icon = -1,
                bool enabled = true, QString key = {});
    void link(QPainter &, QRectF, QString, Callback, int icon = -1, bool dark = false, int size = 15);
    void choice(QPainter &, QRectF track, QStringList labels, std::vector<int> values, int *value,
                int minimum = 0, int maximum = 100, Callback changed = {});
    void hit(QRectF, Callback);
};
