#include "game.h"

namespace rich {
using enum Kind;
namespace {
// City prices and upgrade costs are independent of the country sets on each map.
struct Tariff {
    int price, build;
    std::array<int, 6> rates;
};
constexpr Tariff p60{60, 50, {2, 10, 30, 90, 160, 250}};
constexpr Tariff p60b{60, 50, {4, 20, 60, 180, 320, 450}};
constexpr Tariff p100{100, 50, {6, 30, 90, 270, 400, 550}};
constexpr Tariff p120{120, 50, {8, 40, 100, 300, 450, 600}};
constexpr Tariff p140{140, 100, {10, 50, 150, 450, 625, 750}};
constexpr Tariff p160{160, 100, {12, 60, 180, 500, 700, 900}};
constexpr Tariff p180{180, 100, {14, 70, 200, 550, 750, 950}};
constexpr Tariff p200{200, 100, {16, 80, 220, 600, 800, 1000}};
constexpr Tariff p220{220, 150, {18, 90, 250, 700, 875, 1050}};
constexpr Tariff p240{240, 150, {20, 100, 300, 750, 925, 1100}};
constexpr Tariff p260{260, 150, {22, 110, 330, 800, 975, 1150}};
constexpr Tariff p280{280, 150, {24, 120, 360, 850, 1025, 1200}};
constexpr Tariff p300{300, 200, {26, 130, 390, 900, 1100, 1275}};
constexpr Tariff p320{320, 200, {28, 150, 450, 1000, 1200, 1400}};
constexpr Tariff p350{350, 200, {35, 175, 500, 1100, 1300, 1500}};
constexpr Tariff p400{400, 200, {50, 200, 600, 1400, 1700, 2000}};

Tile city(QString name, int group, const Tariff &tariff) {
    return {std::move(name), City, tariff.price, group, tariff.build, tariff.rates};
}
Tile airport(QString name) {
    return {std::move(name), Airport, 200};
}

const Tile start{"起点", Start}, chest{"宝箱", Treasure}, tax{"所得税", Tax}, chance{"机遇", Chance},
    visit{"探监", Visit}, holiday{"度假岛", Holiday}, jail{"入狱", Detain}, luxury{"奢侈税", Luxury},
    water{"自来水厂", Utility, 150}, power{"电力公司", Utility, 150};

// Routes start at the lower right. The group index selects both country and color.
// clang-format off
const Board coast{
    MapId::Small, "沿海小环线", "2–3 人", 10, 8,
    {"中国", "韩国", "日本", "越南", "澳大利亚"},
    {start, city("大连", 0, p60), chest, city("青岛", 0, p60b), tax,
     city("厦门", 0, p100), airport("胶东"), city("深圳", 0, p120), chance, visit,
     city("釜山", 1, p140), water, city("蔚山", 1, p140), city("仁川", 1, p160), chest,
     city("福冈", 2, p200), holiday, city("神户", 2, p220), chance, city("横滨", 2, p220),
     city("海防", 3, p240), airport("金兰"), city("岘港", 3, p260), power, city("芽庄", 3, p280),
     jail, city("珀斯", 4, p300), chest, city("阿德莱德", 4, p320), city("墨尔本", 4, p350),
     luxury, city("悉尼", 4, p400)}};

const Board world{
    MapId::Medium, "经典环游", "4–5 人", 13, 9,
    {"巴西", "意大利", "德国", "中国", "法国", "英国", "美国"},
    {start, city("萨尔瓦多", 0, p60), chest, city("里约", 0, p60b), tax, airport("瓜鲁柳斯"),
     city("圣保罗", 0, p100), chance, city("威尼斯", 1, p100), city("米兰", 1, p120), water,
     city("罗马", 1, p140), visit, city("法兰克福", 2, p140), city("汉堡", 2, p160), airport("慕尼黑"),
     city("柏林", 2, p180), chest, city("深圳", 3, p180), city("广州", 3, p200), holiday,
     city("北京", 3, p220), chance, city("上海", 3, p220), city("里昂", 4, p240), airport("戴高乐"),
     city("图卢兹", 4, p260), city("巴黎", 4, p260), power, city("利物浦", 5, p280),
     city("曼彻斯特", 5, p300), city("伦敦", 5, p300), jail, chest, city("芝加哥", 6, p320),
     airport("肯尼迪"), chance, city("旧金山", 6, p350), luxury, city("纽约", 6, p400)}};

const Board grand{
    MapId::Large, "环球大航线", "6–8 人", 17, 11,
    {"巴西", "埃及", "意大利", "德国", "中国", "日本", "澳大利亚", "美国"},
    {start, city("巴西利亚", 0, p60), chest, city("萨尔瓦多", 0, p60), city("里约", 0, p60b),
     tax, city("圣保罗", 0, p100), airport("瓜鲁柳斯"), city("亚历山大", 1, p100), chance,
     city("开罗", 1, p120), city("卢克索", 1, p100), water, city("威尼斯", 2, p140),
     city("米兰", 2, p140), city("罗马", 2, p160), visit, city("佛罗伦萨", 2, p180), chest,
     city("法兰克福", 3, p180), airport("慕尼黑"), city("汉堡", 3, p180), city("柏林", 3, p200),
     city("科隆", 3, p200), chance, city("深圳", 4, p220), holiday, city("广州", 4, p220),
     city("北京", 4, p220), airport("白云"), city("上海", 4, p220), city("京都", 5, p240), chest,
     city("横滨", 5, p260), city("大阪", 5, p260), power, city("东京", 5, p280), airport("成田"),
     city("悉尼", 6, p300), chance, city("墨尔本", 6, p300), city("珀斯", 6, p320), jail,
     city("布里斯班", 6, p300), chest, city("西雅图", 7, p300), city("旧金山", 7, p350),
     airport("洛杉矶"), chance, city("芝加哥", 7, p350), luxury, city("纽约", 7, p400)}};
// clang-format on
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
