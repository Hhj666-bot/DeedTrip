#include "window.h"
#include <QApplication>
#include <QMouseEvent>
#include <QTest>
#include <iostream>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    Window w;
    if (app.arguments().contains("--icon")) {
        return w.windowIcon().pixmap(64, 64).save("deedtrip.ico", "ICO") ? 0 : 8;
    }
    w.setAttribute(Qt::WA_DontShowOnScreen);
    w.resize(1320, 820);
    w.show();
    auto *room = w.findChild<rich::Session *>();
    room->rememberSeat = false;
    auto save = [&](QString name) {
        QTest::qWait(40);
        if (!w.grab().save(name + ".png"))
            std::exit(9);
    };
    auto click = [&](int x, int y) {
        QTest::mouseClick(&w, Qt::LeftButton, {}, QPoint(x, y));
        QTest::qWait(45);
    };
    save("home");
    click(635, 678);
    click(635, 390);
    click(858, 484);
    save("difficulty");
    click(770, 564);
    click(523, 678);
    click(426, 456); // 人机对战 mode card
    if (!room->playing || room->mode != rich::Session::Solo || room->game.interestRate != 4)
        return 1;
    if (room->game.players[1].difficulty != rich::Difficulty::Easy ||
        room->game.players[2].difficulty != rich::Difficulty::Medium ||
        room->game.players[3].difficulty != rich::Difficulty::Hard)
        return 41;
    save("solo-levels");
    click(947, 32); // 电脑快进 switch
    if (!room->fast)
        return 8;
    click(947, 32);
    save("board");
    click(826, 32);  // 银行
    click(522, 409); // $300
    save("bank");
    click(510, 480);
    if (room->game.players[0].principal != 300 || room->game.assets(0) != 1000)
        return 30;
    QTest::keyClick(&w, Qt::Key_L);
    QTest::qWait(50);
    save("bank-repay");
    click(522, 409);
    click(800, 480);
    if (room->game.players[0].principal || room->game.players[0].cash != 1000)
        return 31;
    click(660, 484); // 掷骰子
    QTest::qWait(1200);
    if (room->game.phase == rich::Phase::Roll)
        return 2;
    save("land");
    if (room->game.canInvest())
        click(569, 484); // 购入 / 升级
    click(660, 484);     // 结束回合
    if (room->game.current != 1)
        return 3;
    QTest::keyClick(&w, Qt::Key_Escape);
    QTest::qWait(50);
    click(559, 503); // 离开对局
    if (room->playing)
        return 4;
    // Another computer's room shows up on the LAN page and joins with one click.
    rich::Session other;
    if (!other.host(0, 20))
        return 11;
    click(894, 452); // 局域网 mode card
    auto *address = w.findChild<QLineEdit *>("hostAddress");
    if (!address->text().isEmpty())
        return 34;
    w.findChild<QLineEdit *>("nickname")->setText("小满");
    QTest::qWait(1300);
    save("lan");
    click(600, 304); // first discovered room
    if (!QTest::qWaitFor([&] { return room->mode == rich::Session::Guest && room->seat == 1; }, 3000))
        return 12;
    if (room->game.players[1].name != "小满")
        return 20;
    save("joined");
    click(1246, 32); // 返回主页
    click(894, 452);
    address->setText("127.0.0.1:" + other.address.section(' ', -1));
    click(810, 470);
    if (!QTest::qWaitFor([&] { return room->mode == rich::Session::Guest && room->seat == 1; }, 3000))
        return 35;
    click(1246, 32);
    other.reset();
    click(894, 452);
    QTcpServer probe;
    if (!probe.listen(QHostAddress::LocalHost, 0))
        return 10;
    auto port = probe.serverPort();
    probe.close();
    for (auto *e : w.findChildren<QLineEdit *>())
        if (e->text() == "3002")
            e->setText(QString::number(port));
    click(660, 611); // 创建房间
    if (room->game.players.empty() || room->game.players[0].name != "小满")
        return 21;
    save("lobby");
    click(610, 506);
    if (room->mode != rich::Session::Host)
        return 5;
    click(895, 507);
    click(610, 648);
    click(610, 648);
    click(888, 321);
    click(545, 367);
    click(831, 575);
    save("bots");
    if (room->bots() != 2 || room->game.size() != 52 || room->game.interestRate != 5 ||
        room->game.players[1].difficulty != rich::Difficulty::Hard ||
        room->game.players[2].difficulty != rich::Difficulty::Easy)
        return 13;
    click(510, 648);
    click(780, 649);
    if (!room->playing || room->game.players.size() != 2 || room->game.players[1].cash != 1100)
        return 14;
    click(1246, 32);
    click(559, 503);
    click(671, 570); // Eight players, large board
    save("home8");
    click(660, 452);
    click(610, 580);
    click(660, 634);
    if (room->game.players.size() != 8 || room->game.size() != 52 || room->game.interestRate != 6)
        return 15;
    save("eight");
    const auto initial = room->game;
    room->game.deeds[1] = {0, 2};
    room->game.deeds[3] = {1, 1};
    room->game.deeds[4] = {2, 0};
    room->game.deeds[7] = {3, 0};
    room->game.deeds[12] = {4, 0};
    room->game.deeds[23] = {5, 1};
    room->game.deeds[25] = {6, 1};
    room->game.deeds[45] = {7, 2};
    save("owners");
    click(493, 32);
    click(350, 415);
    click(795, 415);
    w.findChild<QLineEdit *>("wantCash")->setText("25");
    save("trade");
    click(920, 660);
    if (room->game.trades.size() != 1)
        return 38;
    click(493, 32);
    save("review");
    click(970, 661);
    if (!room->game.trades.empty() || room->game.deeds[3].owner != 0 || room->game.players[0].cash != 1125)
        return 39;
    room->game.players[0].cash = -42;
    room->game.phase = rich::Phase::Rescue;
    room->game.result = "费用已结算";
    save("rescue");
    click(770, 481);
    save("portfolio");
    click(434, 277);
    save("sale");
    click(775, 509);
    if (room->game.deeds[3].owner != -1 || room->game.players[0].cash != 35 ||
        room->game.phase != rich::Phase::End)
        return 40;
    room->game = initial;
    for (int pos : {45, 46, 49, 51})
        room->game.deeds[pos] = {0, 4};
    room->game.players[0].position = 51;
    room->game.phase = rich::Phase::Decide;
    room->game.dice = 4;
    save("country-bonus");
    click(1260, 700); // New York, immediately before Start
    save("country-deed");
    QTest::keyClick(&w, Qt::Key_Escape);
    room->game = initial;
    while (room->game.phase != rich::Phase::Finished)
        room->play(room->game.strategy());
    QTest::qWait(250);
    save("end8");
    click(755, 473);
    click(405, 625);
    click(660, 452);
    click(660, 634);
    if (room->game.players.size() != 8 || room->game.size() != 32)
        return 16;
    save("small8");
    click(1246, 32);
    click(559, 503);
    click(660, 628);
    click(385, 570); // 2 players
    click(660, 452); // 同屏对战 mode card
    if (room->playing)
        return 22;
    click(626, 408); // two computers in addition to two people
    click(480, 630);
    click(860, 414);
    click(630, 463);
    click(755, 543);
    save("shared-setup");
    click(660, 634);
    if (!room->playing || room->humans() != 2 || room->bots() != 2 || room->game.players.size() != 4)
        return 23;
    if (room->game.players[2].difficulty != rich::Difficulty::Hard ||
        room->game.players[3].difficulty != rich::Difficulty::Easy)
        return 42;
    save("shared-mixed");
    QTest::keyClick(&w, Qt::Key_L);
    QTest::qWait(50);
    click(909, 409);
    click(510, 480);
    if (room->game.players[0].principal != 1000 || room->game.players[1].principal)
        return 32;
    save("shared-loan");
    click(947, 32);
    if (!room->fast)
        return 24;
    for (int i = 0; i < 2; ++i) {
        if (!room->myTurn())
            return 25;
        room->play(rich::Action::Roll);
        room->play(rich::Action::End);
    }
    if (room->myTurn() || room->game.current != 2)
        return 26;
    if (!QTest::qWaitFor([&] { return room->myTurn() && room->game.round == 2; }, 3000))
        return 27;
    click(947, 32);
    click(1246, 32);
    click(559, 503);
    click(660, 452);
    click(517, 408); // no computers
    click(660, 634);
    if (!room->playing || room->game.players.size() != 2 || room->mode != rich::Session::Shared)
        return 6;
    click(786, 105); // a tile on the top row
    save("tile");
    QTest::keyClick(&w, Qt::Key_Escape);
    QTest::qWait(40);
    click(860, 544); // 全部记录
    save("history");
    QTest::keyClick(&w, Qt::Key_Escape);
    QTest::qWait(40);
    click(1082, 32); // 游戏规则
    save("rules");
    QTest::keyClick(&w, Qt::Key_Escape);
    QTest::qWait(40);
    while (room->game.phase != rich::Phase::Finished)
        room->play(room->game.strategy());
    save("end");
    auto hover = [&](QPoint at) {
        QMouseEvent move(QEvent::MouseMove, at, w.mapToGlobal(at), Qt::NoButton, Qt::NoButton,
                         Qt::NoModifier);
        QApplication::sendEvent(&w, &move);
    };
    hover({276, 629}); // first player's card spotlights their tiles
    save("spotlight");
    hover({700, 610}); // chart crosshair
    save("chart");
    hover({-1, -1});
    click(563, 392); // 再来一局
    if (room->game.phase != rich::Phase::Roll || room->game.round != 1)
        return 7;
    click(1246, 32);
    click(559, 503);
    if (!other.host(0, 20, rich::MapId::Large))
        return 17;
    other.setBots(7);
    other.start();
    room->join("127.0.0.1", other.address.section(' ', -1).toUShort());
    if (!QTest::qWaitFor([&] { return room->choosing; }, 3000))
        return 18;
    save("choose");
    click(848, 637);
    if (!QTest::qWaitFor([&] { return room->seat == 7; }, 3000))
        return 19;
    save("take");
    QTest::keyClick(&w, Qt::Key_L);
    QTest::qWait(50);
    click(510, 480); // A guest cannot borrow on the host's turn.
    if (room->game.players[7].principal)
        return 33;
    QTest::keyClick(&w, Qt::Key_Escape);
    QTest::qWait(50);
    w.resize(880, 547);
    save("compact");
    std::cout << "Window smoke test passed" << std::endl;
}
