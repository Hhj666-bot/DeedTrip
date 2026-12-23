#include "art.h"
#include <QHash>
#include <QPainterPath>
#include <cmath>

namespace art {
QColor mix(QColor a, QColor b, double t) {
    return QColor::fromRgbF(
        float(a.redF() * (1 - t) + b.redF() * t), float(a.greenF() * (1 - t) + b.greenF() * t),
        float(a.blueF() * (1 - t) + b.blueF() * t), float(a.alphaF() * (1 - t) + b.alphaF() * t));
}

void rect(QPainter &p, QRectF r, double radius, QColor bg, QColor stroke, double width) {
    p.setPen(stroke.alpha() ? QPen(stroke, width) : QPen(Qt::NoPen));
    p.setBrush(bg);
    p.drawRoundedRect(r, radius, radius);
}

void shadow(QPainter &p, QRectF r, double radius, double blur, double dy, int alpha) {
    p.save();
    p.setPen(Qt::NoPen);
    constexpr int layers = 10;
    p.setBrush(QColor(8, 22, 20, std::max(1, alpha / layers)));
    for (int i = layers; i >= 1; --i) {
        double g = blur * i / layers;
        p.drawRoundedRect(r.adjusted(-g, -g + dy, g, g + dy), radius + g, radius + g);
    }
    p.restore();
}

void text(QPainter &p, QRectF r, const QString &s, int size, QColor color, int weight, int align) {
    QFont f("Microsoft YaHei UI");
    f.setPixelSize(size);
    f.setWeight(QFont::Weight(weight));
    p.setFont(f);
    p.setPen(color);
    p.drawText(r, align, QFontMetrics(f).elidedText(s, Qt::ElideRight, int(r.width())));
}

void icon(QPainter &p, Icon what, QPointF at, double size, QColor c) {
    p.save();
    p.translate(at);
    p.scale(size / 24, size / 24);
    p.translate(-12, -12);
    p.setPen(QPen(c, 1.85, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    auto line = [&](QPolygonF a) { p.drawPolyline(a); };
    auto disk = [&](int x, int y, double r) { p.drawEllipse(QPointF(x, y), r, r); };
    auto fill = [&](QPolygonF a) {
        p.setBrush(c);
        p.setPen(Qt::NoPen);
        p.drawPolygon(a);
    };
    switch (what) {
    case Logo:
        line({{2, 13}, {12, 18}, {22, 13}});
        line({{2, 17}, {12, 22}, {22, 17}});
        fill({{1, 8}, {12, 2}, {23, 8}, {12, 14}});
        break;
    case Play:
        fill({{6, 3}, {21, 12}, {6, 21}});
        break;
    case Users:
        disk(9, 8, 3.5);
        p.drawArc(QRectF(2, 14, 14, 12), 0, 180 * 16);
        p.drawArc(QRectF(13, 5, 6, 6), -90 * 16, 180 * 16);
        line({{18, 14}, {21, 16}, {22, 20}});
        break;
    case Network:
        line({{12, 7}, {12, 12}, {5, 12}, {5, 16}});
        line({{12, 12}, {19, 12}, {19, 16}});
        for (QPoint v : {QPoint(12, 5), QPoint(5, 19), QPoint(19, 19)})
            p.drawRoundedRect(QRect(v.x() - 3, v.y() - 3, 6, 6), 1.5, 1.5);
        break;
    case Bank:
        line({{2, 8}, {12, 2}, {22, 8}, {2, 8}});
        for (int x : {5, 12, 19})
            p.drawLine(x, 11, x, 17);
        p.drawLine(2, 20, 22, 20);
        break;
    case Book:
        line({{12, 6},
              {7, 4},
              {2, 4},
              {2, 18},
              {7, 18},
              {12, 20},
              {17, 18},
              {22, 18},
              {22, 4},
              {17, 4},
              {12, 6},
              {12, 20}});
        break;
    case Expand:
        for (int i = 0; i < 4; ++i) {
            line({{3, 9}, {3, 3}, {9, 3}});
            p.translate(24, 0);
            p.rotate(90);
        }
        break;
    case Close:
        line({{6, 6}, {18, 18}});
        line({{18, 6}, {6, 18}});
        break;
    case Back:
        line({{10, 5}, {3, 12}, {10, 19}});
        line({{4, 12}, {21, 12}});
        break;
    case Arrow:
        line({{9, 5}, {16, 12}, {9, 19}});
        break;
    case Settings:
        line({{3, 7}, {6, 7}});
        disk(9, 7, 2.5);
        line({{12, 7}, {21, 7}});
        line({{3, 17}, {12, 17}});
        disk(15, 17, 2.5);
        line({{18, 17}, {21, 17}});
        break;
    case House:
        line({{2, 11}, {12, 3}, {22, 11}});
        line({{5, 9}, {5, 21}, {19, 21}, {19, 9}});
        line({{10, 21}, {10, 14}, {14, 14}, {14, 21}});
        break;
    case Plane:
        fill({{1, 9},
              {3, 7},
              {12, 9},
              {18, 3},
              {21, 2},
              {22, 3},
              {21, 6},
              {15, 12},
              {17, 21},
              {15, 23},
              {11, 15},
              {6, 19},
              {6, 22},
              {4, 23},
              {3, 20},
              {0, 18},
              {2, 17},
              {5, 17},
              {9, 13}});
        break;
    case Water: {
        QPainterPath path;
        path.moveTo(12, 2);
        path.cubicTo(-12, 30, 36, 30, 12, 2);
        p.drawPath(path);
        break;
    }
    case Power:
        fill({{14, 0}, {3, 14}, {11, 14}, {9, 24}, {21, 9}, {13, 9}});
        break;
    case Gift:
        p.drawRoundedRect(QRectF(2, 8, 20, 5), 1, 1);
        line({{4, 13}, {4, 21}, {20, 21}, {20, 13}});
        line({{12, 8}, {12, 21}});
        disk(9, 5, 3);
        disk(15, 5, 3);
        break;
    case Chance:
        p.translate(12, 12);
        p.rotate(12);
        p.drawRoundedRect(QRectF(-8, -10, 16, 20), 3, 3);
        text(p, {-7, -10, 14, 19}, "?", 15, c, 700);
        break;
    case Tax:
        disk(12, 12, 10);
        line({{8, 16}, {16, 8}});
        disk(8, 8, 1.25);
        disk(16, 16, 1.25);
        break;
    case Palm:
        line({{3, 21}, {21, 21}});
        line({{10, 21}, {11, 15}, {14, 8}});
        line({{3, 10}, {8, 7}, {14, 8}, {19, 7}, {22, 10}});
        line({{7, 3}, {11, 4}, {14, 8}, {17, 3}, {20, 2}});
        line({{14, 8}, {18, 11}, {19, 15}});
        break;
    case Jail:
        p.drawRoundedRect(QRectF(3, 4, 18, 16), 2, 2);
        for (int x = 7; x <= 17; x += 5)
            p.drawLine(x, 5, x, 19);
        break;
    case Go:
        line({{22, 12}, {2, 12}});
        line({{10, 4}, {2, 12}, {10, 20}});
        break;
    case Lock:
        p.drawRoundedRect(QRectF(4, 10, 16, 12), 3, 3);
        p.drawArc(QRectF(7, 2, 10, 15), 0, 180 * 16);
        p.drawLine(12, 15, 12, 17);
        break;
    case Dice:
        p.drawRoundedRect(QRectF(2, 2, 20, 20), 4, 4);
        p.setBrush(c);
        disk(7, 7, 0.85);
        disk(12, 12, 0.85);
        disk(17, 17, 0.85);
        break;
    case History:
    case Clock:
        disk(12, 12, 9);
        line({{12, 6}, {12, 12}, {16, 14}});
        break;
    case Chat:
        line({{3, 4}, {21, 4}, {21, 17}, {10, 17}, {4, 21}, {4, 17}, {3, 17}, {3, 4}});
        break;
    case Trophy:
        line({{6, 3}, {18, 3}, {18, 10}, {15, 15}, {9, 15}, {6, 10}, {6, 3}});
        line({{6, 5}, {2, 5}, {3, 10}, {7, 12}});
        line({{18, 5}, {22, 5}, {21, 10}, {17, 12}});
        p.drawLine(12, 15, 12, 21);
        p.drawLine(7, 21, 17, 21);
        break;
    }
    p.restore();
}

void token(QPainter &p, int id, QPointF at, double d) {
    p.save();
    p.translate(at);
    p.scale(d / 24, d / 24);
    QPainterPath a;
    if (id == 0)
        a.addEllipse(QRectF(-10, -10, 20, 20));
    if (id == 1)
        a.addRoundedRect(QRectF(-9, -9, 18, 18), 4, 4);
    if (id == 2)
        a.addPolygon(QPolygonF{{0, -11}, {11, 9}, {-11, 9}});
    if (id == 3)
        a.addPolygon(QPolygonF{{0, -11}, {11, 0}, {0, 11}, {-11, 0}});
    if (id == 4)
        a.addPolygon(QPolygonF{{0, -11}, {10, -3}, {6, 9}, {-6, 9}, {-10, -3}});
    if (id == 5)
        a.addPolygon(QPolygonF{{-10, -5}, {0, -11}, {10, -5}, {10, 5}, {0, 11}, {-10, 5}});
    if (id == 6)
        a.addPolygon(QPolygonF{
            {0, -12}, {3, -4}, {12, -3}, {5, 3}, {7, 11}, {0, 6}, {-7, 11}, {-5, 3}, {-12, -3}, {-3, -4}});
    if (id == 7)
        a.addPolygon(QPolygonF{{-4, -10},
                               {4, -10},
                               {4, -4},
                               {10, -4},
                               {10, 4},
                               {4, 4},
                               {4, 10},
                               {-4, 10},
                               {-4, 4},
                               {-10, 4},
                               {-10, -4},
                               {-4, -4}});
    a.closeSubpath();
    // Ground shadow, darker base, then a glossy top face.
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(10, 25, 20, 55));
    p.drawEllipse(QPointF(0, 11.5), 9, 2.6);
    p.setPen(QPen(Qt::white, 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(colors[id].darker(145));
    p.drawPath(a.translated(0, 2));
    QLinearGradient g(0, -11, 0, 11);
    g.setColorAt(0, colors[id].lighter(125));
    g.setColorAt(1, colors[id]);
    p.setPen(QPen(Qt::white, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(g);
    p.drawPath(a);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 95));
    p.drawEllipse(QPointF(-2.6, -3.6), 3.2, 2);
    p.restore();
}

void die(QPainter &p, int value, QPointF at, double d) {
    p.save();
    p.translate(at);
    p.scale(d / 80, d / 80);
    shadow(p, {-40, -40, 80, 80}, 18, 9, 7, 80);
    rect(p, {-40, -36, 80, 80}, 18, "#D8CBAE");
    QLinearGradient g(0, -40, 0, 40);
    g.setColorAt(0, "#FFFFFF");
    g.setColorAt(1, "#F1EADA");
    p.setPen(QPen(QColor("#DCCFB3"), 1.3));
    p.setBrush(g);
    p.drawRoundedRect(QRectF(-40, -40, 80, 80), 18, 18);
    p.setPen(Qt::NoPen);
    auto dot = [&](int x, int y) {
        QRadialGradient pip(QPointF(x - 1.5, y - 1.5), 7.5);
        QColor c = value == 1 ? loss : ink;
        pip.setColorAt(0, c.lighter(150));
        pip.setColorAt(1, c);
        p.setBrush(pip);
        p.drawEllipse(QPointF(x, y), value == 1 ? 9 : 6.6, value == 1 ? 9 : 6.6);
    };
    if (value % 2)
        dot(0, 0);
    if (value >= 2) {
        dot(-20, -20);
        dot(20, 20);
    }
    if (value >= 4) {
        dot(-20, 20);
        dot(20, -20);
    }
    if (value == 6) {
        dot(-20, 0);
        dot(20, 0);
    }
    p.restore();
}

QRectF tileRect(QRectF r, const rich::Board &map, int i) {
    const int x = map.columns - 1, y = map.rows - 1, half = x + y;
    const int col = i <= x ? x - i : i <= half ? 0 : std::min(x, i - half);
    const int row = i <= x ? y : i <= half ? half - i : std::max(0, i - half - x);
    double w = r.width() / map.columns, h = r.height() / map.rows;
    return QRectF(r.x() + col * w, r.y() + row * h, w, h).adjusted(2.2, 2.2, -2.2, -2.2);
}

int side(const rich::Board &map, int i) {
    const int half = map.size() / 2;
    const int step = i % half;
    if (!step || step == map.jail())
        return -1;
    return (i >= half ? 2 : 0) + (step > map.jail());
}

QColor tileColor(const rich::Tile &t) {
    using enum rich::Kind;
    switch (t.kind) {
    case City:
        return brand;
    case Airport:
        return "#3E6E80";
    case Utility:
        return "#4F8C9E";
    case Treasure:
        return "#C08A1E";
    case rich::Kind::Chance:
        return "#7A5BC2";
    case rich::Kind::Tax:
    case Luxury:
        return "#C9583F";
    case Start:
        return "#D99A1E";
    case Visit:
        return "#5D7A78";
    case Holiday:
        return brand;
    case Detain:
        return "#B9473A";
    }
    return ink;
}

QString deedSubtitle(const rich::Game &game, int pos, const rich::CitySet &set) {
    using enum rich::Kind;
    const auto &t = game.map()[pos];
    switch (t.kind) {
    case City: {
        const auto &country = game.map().countries[t.group];
        if (set.complete())
            return QString("%1  ·  租金 +%2%").arg(country).arg(set.bonusPercent());
        return QString("%1  ·  %2/%3 城").arg(country).arg(set.held).arg(set.total);
    }
    case Airport:
        return "机场";
    case Utility:
        return "公用事业";
    case Treasure:
        return "宝箱";
    case rich::Kind::Chance:
        return "机遇";
    case rich::Kind::Tax:
    case Luxury:
        return "税务";
    case Start:
        return "起点";
    case Visit:
        return "监狱";
    case Holiday:
        return "度假";
    case Detain:
        return "入狱";
    }
    return {};
}

namespace {
// Draw a cropped flag once per country, with a lighter centre for the city label.
QPixmap flag(const QString &country) {
    static QHash<QString, QPixmap> flags;
    if (flags.contains(country))
        return flags.value(country);
    QPixmap image(150, 120);
    image.fill(Qt::white);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(1.5, 1.5);
    p.setPen(Qt::NoPen);
    const QColor red("#C42639"), blue("#16346F"), green("#008252"), yellow("#FFD340"), white(Qt::white);
    auto star = [&](double x, double y, double r, QColor c, int tips = 5) {
        QPolygonF poly;
        for (int i = 0; i < 2 * tips; ++i) {
            double a = i * 3.14159265 / tips, radius = i % 2 ? r * .42 : r;
            poly << QPointF(x + radius * std::sin(a), y - radius * std::cos(a));
        }
        p.setBrush(c);
        p.drawPolygon(poly);
    };
    auto line = [&](QPointF a, QPointF b, double w, QColor c) {
        p.setPen(QPen(c, w));
        p.drawLine(a, b);
        p.setPen(Qt::NoPen);
    };
    QRectF all(0, 0, 100, 80);
    if (country == "巴西") {
        p.fillRect(all, green);
        p.setBrush(yellow);
        p.drawPolygon(QPolygonF{{-14, 40}, {50, 2}, {114, 40}, {50, 78}});
        p.setBrush(blue);
        p.drawEllipse(QPointF(50, 40), 24, 24);
        p.setClipRegion(QRegion(26, 16, 48, 48, QRegion::Ellipse));
        line({20, 31}, {80, 48}, 5, white);
        p.setClipping(false);
    } else if (country == "意大利" || country == "法国") {
        p.fillRect(QRectF(0, 0, 31, 80), country == "法国" ? blue : green);
        p.fillRect(QRectF(69, 0, 31, 80), red);
    } else if (country == "德国" || country == "埃及") {
        bool germany = country == "德国";
        p.fillRect(QRectF(0, 0, 100, 25), germany ? QColor("#222222") : red);
        p.fillRect(QRectF(0, 25, 100, 30), germany ? red : white);
        p.fillRect(QRectF(0, 55, 100, 25), germany ? yellow : QColor("#151515"));
        if (!germany) {
            p.setBrush(goldDeep);
            p.drawPolygon(
                QPolygonF{{35, 28}, {51, 33}, {65, 28}, {65, 51}, {55, 45}, {50, 54}, {45, 45}, {35, 51}});
        }
    } else if (country == "中国" || country == "越南") {
        p.fillRect(all, red);
        if (country == "中国") {
            star(22, 32, 21, yellow);
            for (QPointF pt : {QPointF(49, 9), QPointF(59, 23), QPointF(59, 41), QPointF(49, 55)})
                star(pt.x(), pt.y(), 6, yellow);
        } else
            star(50, 40, 37, yellow);
    } else if (country == "美国") {
        for (int i = 0; i < 5; ++i)
            p.fillRect(QRectF(0, i * 18, 100, 9), red);
        p.fillRect(QRectF(0, 0, 49, 45), blue);
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                star(7 + 16 * j + (i % 2) * 3, 7 + i * 15, 5, white);
    } else if (country == "英国" || country == "澳大利亚") {
        p.fillRect(all, blue);
        p.save();
        if (country == "澳大利亚") {
            p.scale(.53, .43);
            p.setClipRect(all);
        }
        for (int i = 0; i < 2; ++i) {
            line({0, 80. * i}, {100, 80. * (1 - i)}, 15, white);
            line({0, 80. * i}, {100, 80. * (1 - i)}, 6, red);
        }
        for (int w : {25, 14}) {
            line({50, 0}, {50, 80}, w, w == 25 ? white : red);
            line({0, 40}, {100, 40}, w, w == 25 ? white : red);
        }
        p.restore();
        if (country == "澳大利亚") {
            star(25, 58, 16, white, 7);
            for (QPointF pt : {QPointF(76, 12), QPointF(61, 35), QPointF(91, 29), QPointF(76, 65)})
                star(pt.x(), pt.y(), 8, white, 7);
        }
    } else if (country == "日本") {
        p.setBrush(red);
        p.drawEllipse(QPointF(50, 40), 30, 30);
    } else if (country == "韩国") {
        p.translate(50, 40);
        p.rotate(32);
        p.setBrush(blue);
        p.drawEllipse(QPointF(), 23, 23);
        p.setBrush(red);
        p.drawPie(QRectF(-23, -23, 46, 46), 0, 180 * 16);
        p.drawEllipse(QPointF(-11.5, 0), 11.5, 11.5);
        p.setBrush(blue);
        p.drawEllipse(QPointF(11.5, 0), 11.5, 11.5);
        for (int j = 0; j < 2; ++j) {
            for (int i = 0; i < 3; ++i) {
                const double x = 31 + i * 5;
                for (int side : {-1, 1}) {
                    const bool split = j ? (side > 0) == (i == 1) : side > 0;
                    line({side * x, -10}, {side * x, split ? -3. : 10.}, 3, ink);
                    if (split)
                        line({side * x, 3}, {side * x, 10}, 3, ink);
                }
            }
            p.rotate(-64);
        }
    }
    p.resetTransform();
    QRadialGradient veil(75, 60, 88);
    veil.setColorAt(0, QColor(255, 253, 248, 221));
    veil.setColorAt(1, QColor(255, 253, 248, 130));
    p.fillRect(image.rect(), veil);
    p.end();
    image = image.scaled(30, 24, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    flags.insert(country, image);
    return image;
}

Icon iconOf(const rich::Tile &t) {
    using enum rich::Kind;
    switch (t.kind) {
    case Airport:
        return Plane;
    case Utility:
        return t.name == "自来水厂" ? Water : Power;
    case Treasure:
        return Gift;
    case rich::Kind::Chance:
        return art::Chance;
    case rich::Kind::Tax:
    case Luxury:
        return art::Tax;
    case Visit:
        return Jail;
    case Holiday:
        return Palm;
    case Detain:
        return Lock;
    default:
        return Go;
    }
}
} // namespace

void tile(QPainter &p, QRectF r, const rich::Board &map, int id, const rich::Deed &deed, TileState s) {
    using enum rich::Kind;
    const auto &t = map[id];
    const bool compact = r.height() < 70;
    const int sd = side(map, id);
    const bool corner = sd < 0, city = t.kind == City, owned = deed.owner >= 0;
    if (s.hover)
        r.translate(0, -2);
    rect(p, r.translated(0, s.hover ? 3 : 1.6), 9, QColor(70, 52, 20, s.hover ? 46 : 30));
    QColor bg = paper;
    if (corner)
        bg = id == 0 ? gold : mix(paper, tileColor(t), 0.16);
    if (s.trail)
        bg = mix(bg, gold, 0.3);
    if (s.hover && !corner)
        bg = mix(bg, Qt::white, 0.5);
    QColor border = s.active  ? goldDeep
                    : s.hover ? brand
                    : owned   ? mix(edge, colors[deed.owner], 0.45)
                              : edge;
    rect(p, r, 9, bg, border, s.active ? 2.8 : s.hover ? 1.6 : 1);

    // Colour band on the side facing the board centre, like a printed board.
    QRectF c = r;
    if (city || owned) {
        QPainterPath clip;
        clip.addRoundedRect(r, 9, 9);
        p.save();
        p.setClipPath(clip);
        if (city) {
            const auto image = flag(map.countries[t.group]);
            p.setOpacity(s.hover || s.trail ? .55 : .85);
            p.drawPixmap(r.adjusted(1, 1, -1, -1), image, image.rect());
            p.setOpacity(1);
        }
        const double band = !owned ? 0 : compact ? 8 : 11;
        QRectF b = sd == 0   ? QRectF(r.left(), r.top(), r.width(), band)
                   : sd == 1 ? QRectF(r.right() - band, r.top(), band, r.height())
                   : sd == 2 ? QRectF(r.left(), r.bottom() - band, r.width(), band)
                             : QRectF(r.left(), r.top(), band, r.height());
        if (owned)
            p.fillRect(b, colors[deed.owner]);
        p.restore();
        c = sd == 0   ? c.adjusted(0, band, 0, 0)
            : sd == 1 ? c.adjusted(0, 0, -band, 0)
            : sd == 2 ? c.adjusted(0, 0, 0, -band)
                      : c.adjusted(band, 0, 0, 0);
    }
    const double x = c.center().x(), y = c.center().y();
    if (corner) {
        QColor fg = id == 0 ? QColor("#3A2A05") : tileColor(t);
        if (!s.occupied)
            icon(p, iconOf(t), {x, y - 10}, compact ? 24 : 32, fg);
        text(p, {r.left(), y + (s.occupied ? (compact ? 8 : 16) : (compact ? 4 : 10)), r.width(), 26}, t.name,
             16, id == 0 ? fg : ink, 700);
        return;
    }
    // Owner's token with the rent a visitor would pay right now.
    auto ownerRow = [&](double top) {
        if (s.rent > 0) {
            QString due = "$" + QString::number(s.rent);
            QFont f("Microsoft YaHei UI");
            f.setPixelSize(13);
            f.setWeight(QFont::Bold);
            double w = 20 + QFontMetricsF(f).horizontalAdvance(due);
            token(p, deed.owner, {x - w / 2 + 7, top}, 15);
            text(p, {x - w / 2 + 18, top - 10, w, 20}, due, 13, ink, 700, Qt::AlignLeft | Qt::AlignVCenter);
        } else
            token(p, deed.owner, {x, top}, 15);
    };
    if (city) {
        text(p, {c.left() + 1, y - 22, c.width() - 2, 26}, t.name, t.name.size() > 3 ? 14 : 16, ink, 700);
        if (!owned) {
            text(p, {c.left(), y + 3, c.width(), 22}, "$" + QString::number(t.price), 14, felt, 600);
            return;
        }
        ownerRow(y + (compact ? 6 : 9));
        // Five pips show how far the city has been upgraded.
        p.setPen(Qt::NoPen);
        for (int i = 0; i < 5; ++i) {
            p.setBrush(i < deed.level ? colors[deed.owner].darker(115) : QColor(0, 0, 0, 30));
            p.drawEllipse(QPointF(x + (i - 2) * 9, y + (compact ? 20 : 26)), 2.35, 2.35);
        }
        return;
    }
    QColor fg = tileColor(t);
    icon(p, iconOf(t), {x, y - (t.price ? (compact ? 18 : 19) : 11)}, t.price ? (compact ? 17 : 21) : 24, fg);
    text(p, {c.left() + 2, y + (t.price ? (compact ? -10 : -6) : 7), c.width() - 4, 22}, t.name, 14, ink,
         700);
    if (t.price) {
        if (owned)
            ownerRow(y + (compact ? 19 : 24));
        else
            text(p, {r.left(), y + (compact ? 8 : 13), r.width(), 22}, "$" + QString::number(t.price), 13,
                 muted, 500);
    }
}

QPixmap map(int w, int h) {
    QPixmap image(w * 2, h * 2);
    image.fill(cream);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(w / 500., h / 260.);
    // Stippled atlas, kept light behind turn controls.
    QPainterPath land;
    land.setFillRule(Qt::WindingFill);
    land.addPolygon({{48, 99},   {76, 66},   {122, 70},  {158, 82},  {191, 54},  {238, 67},
                     {284, 59},  {321, 91},  {304, 119}, {270, 131}, {255, 162}, {219, 181},
                     {204, 219}, {223, 237}, {192, 237}, {160, 203}, {144, 171}, {120, 162},
                     {100, 121}, {81, 114},  {54, 124},  {71, 103}});
    land.addPolygon({{231, 45}, {273, 24}, {319, 34}, {329, 48}, {285, 55}});
    land.addPolygon({{333, 62}, {400, 40}, {425, 54}, {379, 109}, {352, 106}});
    land.addPolygon({{218, 233},
                     {246, 220},
                     {277, 244},
                     {319, 261},
                     {330, 290},
                     {296, 323},
                     {272, 357},
                     {261, 416},
                     {240, 391},
                     {235, 330},
                     {208, 292},
                     {197, 270}});
    land.addPolygon({{430, 173},
                     {456, 148},
                     {508, 153},
                     {539, 178},
                     {557, 212},
                     {588, 215},
                     {552, 254},
                     {549, 285},
                     {521, 339},
                     {497, 328},
                     {491, 287},
                     {472, 256},
                     {467, 231},
                     {432, 228},
                     {410, 201}});
    land.addPolygon({{429, 129}, {452, 110}, {482, 103}, {491, 80},  {514, 61},  {537, 67},  {524, 97},
                     {571, 72},  {602, 79},  {649, 50},  {719, 55},  {759, 68},  {805, 57},  {868, 79},
                     {890, 68},  {945, 89},  {902, 116}, {860, 111}, {840, 147}, {824, 145}, {813, 175},
                     {782, 160}, {789, 192}, {755, 225}, {760, 256}, {733, 229}, {712, 205}, {676, 241},
                     {651, 203}, {602, 191}, {617, 216}, {586, 229}, {552, 177}, {515, 149}, {481, 140},
                     {461, 148}, {432, 144}});
    land.addPolygon({{806, 286},
                     {840, 266},
                     {861, 282},
                     {876, 261},
                     {903, 310},
                     {883, 341},
                     {850, 335},
                     {838, 320},
                     {789, 334},
                     {785, 306}});
    land.addPolygon({{744, 260}, {781, 270}, {789, 282}, {764, 279}});
    land.addPolygon({{799, 242}, {837, 246}, {855, 268}, {826, 256}});
    land.addPolygon({{840, 163}, {847, 146}, {844, 176}, {828, 188}});
    land.addPolygon({{557, 307}, {568, 286}, {568, 307}, {552, 320}});
    land.addPolygon({{926, 349}, {940, 332}, {937, 352}, {917, 367}});
    land.addPolygon({{439, 103}, {433, 88}, {426, 112}, {443, 119}});
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#DDD2B8"));
    for (int y = 0; y < 420; y += 6)
        for (int x = 0; x < 1000; x += 6)
            if (land.contains({double(x), double(y)}))
                p.drawEllipse(QPointF(x, y + 49), 1.65, 1.65);
    QLinearGradient fade(0, 0, 1000, 0);
    fade.setColorAt(0.22, QColor(245, 239, 225, 0));
    fade.setColorAt(0.40, QColor(245, 239, 225, 215));
    fade.setColorAt(0.60, QColor(245, 239, 225, 215));
    fade.setColorAt(0.78, QColor(245, 239, 225, 0));
    p.fillRect(QRectF(0, 0, 1000, 520), fade);
    for (int i = 0; i < 2; ++i) {
        p.save();
        if (i) {
            p.translate(1000, 520);
            p.rotate(180);
        }
        QPainterPath arc;
        arc.moveTo(105, 236);
        arc.quadTo(172, 77, 329, 157);
        QPen pen(QColor("#8DB3A8"));
        pen.setWidthF(1.7);
        pen.setDashPattern({4, 5});
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawPath(arc);
        for (QPointF a : {arc.pointAtPercent(0), arc.pointAtPercent(1)}) {
            p.setBrush(cream);
            p.setPen(QPen(QColor("#7FAA9D"), 2));
            p.drawEllipse(a, 5, 5);
        }
        p.translate(arc.pointAtPercent(.45));
        p.rotate(i ? 207 : 25);
        icon(p, Plane, {0, 0}, 27, QColor("#5F978A"));
        p.restore();
    }
    p.end();
    return image;
}
} // namespace art
