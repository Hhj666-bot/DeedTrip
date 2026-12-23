#pragma once
#include <QPainter>
#include "game.h"

namespace art {
// Table (window background) and chrome drawn on it.
inline const QColor felt("#143A37"), feltDeep("#0B2422"), onDark("#F4EFE2"), onDarkMuted("#9AB5AF");
// Board and cards.
inline const QColor ink("#1E2B2A"), muted("#7A847F"), edge("#E3DAC6"), paper("#FFFDF8"), cream("#F5EFE1"),
    slab("#E6DCC5");
// Accents.
inline const QColor brand("#13766A"), gold("#F2B33D"), goldDeep("#B57D12"), gain("#1D9A6C"), loss("#D2553F");
inline const QColor colors[] = {"#E5533D", "#2F80ED", "#25A566", "#8E5CE6",
                                "#D18A16", "#149FA8", "#D44D88", "#566382"};
static_assert(std::size(colors) == rich::MaxSeats);
inline const QColor groups[] = {"#9A6B4F", "#5DB7E0", "#DD6FA6", "#EF8A3A",
                                "#E0503D", "#E8B820", "#2E9E66", "#2F5DB5"};
enum Icon {
    Logo,
    Play,
    Users,
    Network,
    Book,
    Bank,
    Expand,
    Back,
    Close,
    Settings,
    Arrow,
    House,
    Plane,
    Water,
    Power,
    Gift,
    Chance,
    Tax,
    Palm,
    Jail,
    Go,
    Lock,
    Dice,
    Chat,
    History,
    Trophy,
    Clock
};
struct TileState {
    bool hover = false, active = false, occupied = false, trail = false;
    int rent = 0; // Shown next to the owner's token; 0 hides it.
};
QColor mix(QColor a, QColor b, double t);
void icon(QPainter &, Icon, QPointF, double, QColor);
void token(QPainter &, int id, QPointF pos, double diameter);
void die(QPainter &, int value, QPointF, double);
void rect(QPainter &, QRectF, double, QColor fill, QColor border = Qt::transparent, double width = 1);
void shadow(QPainter &, QRectF, double radius, double blur, double dy, int alpha);
void text(QPainter &, QRectF, const QString &, int size, QColor color = ink, int weight = 600,
          int align = Qt::AlignCenter);
QPixmap map(int width, int height);
QRectF tileRect(QRectF board, const rich::Board &, int i);
// Board side a tile sits on: 0 bottom, 1 left, 2 top, 3 right, -1 for corners.
int side(const rich::Board &, int i);
QColor tileColor(const rich::Tile &);
QString deedSubtitle(const rich::Game &, int pos, const rich::CitySet &);
void tile(QPainter &, QRectF, const rich::Board &, int id, const rich::Deed &, TileState);
} // namespace art
