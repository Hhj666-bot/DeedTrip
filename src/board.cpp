#include "game.h"

namespace rich {
using enum Kind;
namespace {
const std::array<Tile, 40> classic{{{"起点", Start},
                                    {"萨尔瓦多", City, 60, 0, 50, {2, 10, 30, 90, 160, 250}},
                                    {"宝箱", Treasure},
                                    {"里约", City, 60, 0, 50, {4, 20, 60, 180, 320, 450}},
                                    {"所得税", Tax},
                                    {"本古里安", Airport, 200},
                                    {"特拉维夫", City, 100, 1, 50, {6, 30, 90, 270, 400, 550}},
                                    {"机遇", Chance},
                                    {"海法", City, 100, 1, 50, {6, 30, 90, 270, 400, 550}},
                                    {"耶路撒冷", City, 120, 1, 50, {8, 40, 100, 300, 450, 600}},
                                    {"自来水厂", Utility, 150},
                                    {"威尼斯", City, 140, 2, 100, {10, 50, 150, 450, 625, 750}},
                                    {"探监", Visit},
                                    {"米兰", City, 140, 2, 100, {10, 50, 150, 450, 625, 750}},
                                    {"罗马", City, 160, 2, 100, {12, 60, 180, 500, 700, 900}},
                                    {"慕尼黑", Airport, 200},
                                    {"法兰克福", City, 180, 3, 100, {14, 70, 200, 550, 750, 950}},
                                    {"宝箱", Treasure},
                                    {"汉堡", City, 180, 3, 100, {14, 70, 200, 550, 750, 950}},
                                    {"柏林", City, 200, 3, 100, {16, 80, 220, 600, 800, 1000}},
                                    {"度假岛", Holiday},
                                    {"深圳", City, 220, 4, 150, {18, 90, 250, 700, 875, 1050}},
                                    {"机遇", Chance},
                                    {"北京", City, 220, 4, 150, {18, 90, 250, 700, 875, 1050}},
                                    {"上海", City, 240, 4, 150, {20, 100, 300, 750, 925, 1100}},
                                    {"戴高乐", Airport, 200},
                                    {"里昂", City, 260, 5, 150, {22, 110, 330, 800, 975, 1150}},
                                    {"图卢兹", City, 260, 5, 150, {22, 110, 330, 800, 975, 1150}},
                                    {"电力公司", Utility, 150},
                                    {"巴黎", City, 280, 5, 150, {24, 120, 360, 850, 1025, 1200}},
                                    {"利物浦", City, 300, 6, 200, {26, 130, 390, 900, 1100, 1275}},
                                    {"曼彻斯特", City, 300, 6, 200, {26, 130, 390, 900, 1100, 1275}},
                                    {"入狱", Detain},
                                    {"宝箱", Treasure},
                                    {"伦敦", City, 320, 6, 200, {28, 150, 450, 1000, 1200, 1400}},
                                    {"肯尼迪", Airport, 200},
                                    {"机遇", Chance},
                                    {"旧金山", City, 350, 7, 200, {35, 175, 500, 1100, 1300, 1500}},
                                    {"奢侈税", Luxury},
                                    {"纽约", City, 400, 7, 200, {50, 200, 600, 1400, 1700, 2000}}}};

// Reuse the original rent ladders. All three routes start at the lower right.
Tile city(QString name, int tier) {
    Tile t = classic.at(tier);
    Q_ASSERT(t.kind == City);
    t.name = std::move(name);
    return t;
}
Tile airport(QString name) {
    return {std::move(name), Airport, 200};
}

const Board coast{MapId::Small,
                  "沿海小环线",
                  "2–3 人",
                  10,
                  8,
                  {classic[0],       city("大连", 1),  classic[2],       city("烟台", 3),  classic[4],
                   city("青岛", 6),  airport("胶东"),  city("威海", 9),  classic[7],       classic[12],
                   city("南通", 11), classic[10],      city("宁波", 13), city("舟山", 14), classic[17],
                   city("温州", 19), classic[20],      city("福州", 21), classic[22],      city("泉州", 23),
                   city("厦门", 24), airport("高崎"),  city("汕头", 26), classic[28],      city("珠海", 29),
                   classic[32],      city("北海", 30), classic[33],      city("海口", 34), city("三亚", 37),
                   classic[38],      city("深圳", 39)}};
const Board world{MapId::Medium, "经典环游", "4–5 人", 13, 9, {classic.begin(), classic.end()}};
const Board grand{
    MapId::Large,
    "环球大航线",
    "6–8 人",
    17,
    11,
    {classic[0],         city("利马", 1),    classic[2],          classic[1],         classic[3],
     classic[4],         city("圣保罗", 6),  airport("瓜鲁柳斯"), city("开普敦", 8),  classic[7],
     city("开罗", 9),    classic[6],         classic[10],         classic[11],        classic[13],
     classic[14],        classic[12],        city("维也纳", 16),  classic[17],        classic[16],
     classic[15],        classic[18],        classic[19],         city("布拉格", 19), classic[22],
     city("华沙", 21),   classic[20],        classic[21],         city("广州", 21),   airport("白云"),
     classic[23],        classic[24],        classic[33],         city("首尔", 26),   city("大阪", 27),
     classic[28],        city("东京", 29),   airport("成田"),     city("悉尼", 30),   classic[36],
     city("墨尔本", 31), city("奥克兰", 34), classic[32],         city("温哥华", 30), classic[2],
     city("西雅图", 31), classic[37],        airport("洛杉矶"),   classic[7],         city("芝加哥", 37),
     classic[38],        classic[39]}};
} // namespace

const Board &layout(MapId id) {
    switch (id) {
    case MapId::Small:
        return coast;
    case MapId::Large:
        return grand;
    case MapId::Medium:
        return world;
    }
    Q_UNREACHABLE();
}

QString Tile::description() const {
    switch (kind) {
    case City:
        return QString("每次升级 $%1   ·   最高 5 级").arg(build);
    case Airport:
        return "机票费用为业主持有的机场数 × $25";
    case Utility:
        return "费用为点数 × $4，集齐两家时为点数 × $10";
    case Treasure:
        return "打开宝箱，随机获得 $15 至 $90";
    case Chance:
        return "随机获得或支付 $50、$100 或 $150";
    case Tax:
        return "缴纳当前现金的 10%（向下取整）";
    case Luxury:
        return "缴纳 $75 奢侈税";
    case Visit:
        return "正常路过或停留无需服刑";
    case Detain:
        return "立即前往探监格，暂停下一回合";
    case Holiday:
        return "获得 $300 度假津贴";
    case Start:
        return "经过起点获 $200，正好停在此处共获 $300";
    }
    return {};
}
} // namespace rich
