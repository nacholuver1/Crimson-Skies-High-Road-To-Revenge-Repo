#include "campaign_minigyro.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "campaign_tables.h"

namespace campaign {
namespace {

constexpr char kModel[] = "airplanepf_minigyro.x", kUpgradedModel[] = "AirplanePF_MiniGyro_Upgrade.x";
constexpr char kStockSkin[] = "Minigyro_PF.tga";
constexpr char kGun[] = "PF_Sniper", kUpgradedGun[] = "PF_Sniper_UPGRADE", kShot[] = "Sniper", kUpgradedShot[] = "Sniper_UPGRADE";

// the blocks of armour, speed and weapon. The normal one's are those of its sign in the game
constexpr Bars kBars[2] = {{{"DesertFox", "CajunSeaplane", "Biplane"}, {1, 2, 1}}, {{"DesertFox", "CajunSeaplane", "Biplane"}, {3, 3, 2}}};
constexpr View kView{235, -24, 44, {0, .55, 0}, true};

// a name in a model, with its length in front, wherever it is
Bytes Renamed(const Bytes& model, const std::string& from, const std::string& to) {
    Bytes old, made, out;
    for (auto [text, name] : {std::pair{&from, &old}, {&to, &made}}) {
        Put(*name, uint32_t(text->size() + 1));
        name->insert(name->end(), text->begin(), text->end());
        name->push_back(0);
    }
    auto at = model.begin();
    for (;;) {
        auto next = std::search(at, model.end(), old.begin(), old.end());
        out.insert(out.end(), at, next);
        if (next == model.end()) break;
        out.insert(out.end(), made.begin(), made.end());
        at = next + std::ptrdiff_t(old.size());
    }
    if (out == model) throw std::runtime_error("the Mini-Gyro's model has no " + from);
    return out;
}

// ---- the paint

struct Colours {  // red, green and blue of a picture
    int w, h;
    std::vector<float> v;
    Colours(int width, int height) : w(width), h(height), v(size_t(width) * size_t(height) * 3) {}
    explicit Colours(const Picture& p) : Colours(p.w, p.h) {
        for (size_t i = 0; i < v.size(); i++) v[i] = p.px[i / 3 * 4 + i % 3];
    }
    float* At(int x, int y) { return v.data() + (size_t(std::clamp(y, 0, h - 1)) * size_t(w) + size_t(std::clamp(x, 0, w - 1))) * 3; }
    const float* At(int x, int y) const { return const_cast<Colours*>(this)->At(x, y); }
};

Colours Half(const Colours& p) {
    Colours out(p.w / 2, p.h / 2);
    for (int y = 0; y < out.h; y++)
        for (int x = 0; x < out.w; x++)
            for (int c = 0; c < 3; c++)
                out.At(x, y)[c] = (p.At(2 * x, 2 * y)[c] + p.At(2 * x + 1, 2 * y)[c] + p.At(2 * x, 2 * y + 1)[c] + p.At(2 * x + 1, 2 * y + 1)[c]) / 4;
    return out;
}

// twice as large; steep: how much sharper the edge between two colours gets, never past the colours around it
Colours Twice(const Colours& p, double steep) {
    Colours out(p.w * 2, p.h * 2);
    for (int y = 0; y < out.h; y++)
        for (int x = 0; x < out.w; x++) {
            const double u = (x + .5) / 2 - .5, v = (y + .5) / 2 - .5;
            const int iu = int(std::floor(u)), iv = int(std::floor(v));
            for (int c = 0; c < 3; c++) {
                double sum = 0, low = 255, high = 0;
                for (int b = -1; b < 3; b++)
                    for (int a = -1; a < 3; a++) {
                        const double near = p.At(iu + a, iv + b)[c];
                        sum += near * Cubic(u - iu - a) * Cubic(v - iv - b);
                        low = std::min(low, near), high = std::max(high, near);
                    }
                const double middle = (low + high) / 2, k = 1 + (steep - 1) * std::clamp((high - low - 30) / 60, 0., 1.);
                out.At(x, y)[c] = float(std::clamp(middle + (sum - middle) * k, low, high));
            }
        }
    return out;
}

Colours Blurred(const Colours& p, double radius) {
    const int reach = int(std::ceil(radius * 3));
    std::vector<float> weight;
    float all = 0;
    for (int i = -reach; i <= reach; i++) all += weight.emplace_back(float(std::exp(-i * i / (2 * radius * radius))));
    auto along = [&](const Colours& in, int dx, int dy) {
        Colours out(in.w, in.h);
        for (int y = 0; y < in.h; y++)
            for (int x = 0; x < in.w; x++)
                for (int c = 0; c < 3; c++) {
                    float sum = 0;
                    for (int i = -reach; i <= reach; i++) sum += in.At(x + i * dx, y + i * dy)[c] * weight[size_t(i + reach)];
                    out.At(x, y)[c] = sum / all;
                }
        return out;
    };
    return along(along(p, 1, 0), 0, 1);
}

float Light(const float* p) { return p[0] * .3f + p[1] * .59f + p[2] * .11f; }

// where the team's paint is another one than the normal paint, 0 to 255. The rest differs a little too, by its compression
Colours Repainted(const Colours& normal, const Colours& team) {
    const int w = team.w, h = team.h;
    const size_t spots = size_t(w) * size_t(h);
    auto same = [](Colours& p, size_t i, float v) { p.v[i * 3] = p.v[i * 3 + 1] = p.v[i * 3 + 2] = v; };
    Colours differs(w, h), mask(w, h);
    for (size_t i = 0; i < spots; i++) {
        float most = 0;
        for (size_t c = 0; c < 3; c++) most = std::max(most, std::fabs(normal.v[i * 3 + c] - team.v[i * 3 + c]));
        same(differs, i, most);
    }
    differs = Blurred(differs, 1.2);
    for (size_t i = 0; i < spots; i++) same(mask, i, differs.v[i * 3] > 14 ? 255.f : 0.f);
    for (int round = 0; round < 3; round++) {  // no specks and holes: as most of the spots around it
        const Colours around = Blurred(mask, 2);
        for (size_t i = 0; i < spots; i++) same(mask, i, around.v[i * 3] > 127 ? 255.f : 0.f);
    }
    // a patch counts when a third of it differs strongly
    std::vector<bool> seen(spots);
    for (size_t i = 0; i < spots; i++) {
        if (seen[i] || mask.v[i * 3] < 1) continue;
        std::vector<size_t> patch{i};
        seen[i] = true;
        size_t strong = 0;
        for (size_t n = 0; n < patch.size(); n++) {
            const int x = int(patch[n] % size_t(w)), y = int(patch[n] / size_t(w));
            strong += differs.v[patch[n] * 3] > 45;
            for (auto [a, b] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) {
                if (x + a < 0 || y + b < 0 || x + a >= w || y + b >= h) continue;
                const size_t to = size_t(y + b) * size_t(w) + size_t(x + a);
                if (seen[to] || mask.v[to * 3] < 1) continue;
                seen[to] = true;
                patch.push_back(to);
            }
        }
        if (strong * 3 <= patch.size())
            for (size_t to : patch) same(mask, to, 0);
    }
    mask = Blurred(mask, .8);
    for (float& v : mask.v) v = std::clamp(v * 2.5f, 0.f, 255.f);
    return mask;
}

// the hand of cards on the Devastator's paint; here its middle and width, upside down and mirrored as the paint is worn
constexpr int kCards[] = {264, 176, 384, 250};
constexpr double kHand[] = {448, 190, 80};

void DrawCards(Colours& on, const Picture& devastator) {
    const int w = kCards[2] - kCards[0], h = kCards[3] - kCards[1];
    if (devastator.w < kCards[2] || devastator.h < kCards[3]) throw std::runtime_error("the Devastator's paint is another one");
    auto from = [&](int x, int y) { return devastator.At(kCards[0] + x, kCards[1] + y); };
    std::vector<bool> clear(size_t(w) * size_t(h));  // around the cards: from the edge to their black outline
    std::vector<std::pair<int, int>> todo;
    for (int x = 0; x < w; x++) todo.insert(todo.end(), {{x, 0}, {x, h - 1}});
    for (int y = 0; y < h; y++) todo.insert(todo.end(), {{0, y}, {w - 1, y}});
    while (!todo.empty()) {
        const auto [x, y] = todo.back();
        todo.pop_back();
        if (x < 0 || y < 0 || x >= w || y >= h || clear[size_t(y * w + x)]) continue;
        const uint8_t* p = from(x, y);
        if (p[0] + p[1] + p[2] < 75) continue;
        clear[size_t(y * w + x)] = true;
        todo.insert(todo.end(), {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}});
    }
    constexpr int kFine = 6;  // samples across a pixel
    const double shrink = w / kHand[2], high = h / shrink;
    for (int y = int(kHand[1] - high); y < int(kHand[1] + high); y++)
        for (int x = int(kHand[0] - kHand[2]); x < std::min(on.w, int(kHand[0] + kHand[2])); x++) {
            double sum[3] = {};
            int drawn = 0;
            for (int s = 0; s < kFine * kFine; s++) {
                const int u = int(std::floor((x + (s % kFine + .5) / kFine - kHand[0]) * shrink + w / 2.));
                const int v = int(std::floor(h / 2. - (y + (s / kFine + .5) / kFine - kHand[1]) * shrink));
                if (u < 0 || v < 0 || u >= w || v >= h || clear[size_t(v * w + u)]) continue;
                for (int c = 0; c < 3; c++) sum[c] += from(u, v)[c];
                drawn++;
            }
            if (!drawn) continue;
            const double cover = double(drawn) / (kFine * kFine);
            for (int c = 0; c < 3; c++) on.At(x, y)[c] = float(on.At(x, y)[c] * (1 - cover) + sum[c] / drawn * cover);
        }
}

}  // namespace

Picture MiniGyroPaint(const Picture& normal, const Picture& team, const Picture& devastator) {
    if (normal.w != 512 || normal.h != 512 || team.w != 256 || team.h != 256) throw std::runtime_error("the Mini-Gyro's paint has another size");
    const Colours fine(normal), half = Half(fine), soft = Twice(half, 1), paint = Twice(Colours(team), 2.2);
    const Colours mask = Twice(Repainted(half, Colours(team)), 1);
    Colours out(normal.w, normal.h);
    for (int y = 0; y < out.h; y++)
        for (int x = 0; x < out.w; x++) {
            const float cover = mask.At(x, y)[0] / 255;
            const float k = std::clamp((Light(paint.At(x, y)) + 14) / (Light(soft.At(x, y)) + 14), .25f, 1.3f);  // details fade on dark paint
            for (int c = 0; c < 3; c++) {
                const float detail = std::clamp(fine.At(x, y)[c] - soft.At(x, y)[c], -28.f, 28.f);
                out.At(x, y)[c] = fine.At(x, y)[c] * (1 - cover) + (paint.At(x, y)[c] + detail * k) * cover;
            }
        }
    DrawCards(out, devastator);
    Picture made(out.w, out.h);
    for (size_t i = 0; i < made.px.size(); i++)
        made.px[i] = i % 4 == 3 ? uint8_t(255) : uint8_t(std::clamp(out.v[i / 4 * 3 + i % 4] + .5f, 0.f, 255.f));
    return made;
}

MiniGyro::MiniGyro(const Archive& airplanes) : records_(LoadPlane(airplanes.Read("ca/res/PF_Minigyro.bin"))) {
    const Bytes& stock = Need(records_, kStockSkin).data;
    const Bytes devastator = Need(LoadPlane(airplanes.Read("ca/res/PF_Devastator.bin")), "devastator_pf.tga").data;
    skin_ = Encode(MiniGyroPaint(Decode(stock), Decode(Need(records_, "pf_minigyro_MP_Team1.tga").data), Decode(devastator)), stock);
}

Picture MiniGyro::Drawn(bool upgraded) const {
    std::map<std::string, Picture> skins;
    for (const Record& r : records_)
        if (r.kind == Record::Texture && (Get<uint8_t>(r.data, 7) == 1 || Get<uint8_t>(r.data, 7) == 5)) skins[Lower(r.name)] = Decode(r.data);
    if (upgraded) skins[Lower(kStockSkin)] = Decode(skin_);
    return DrawPlane(Need(records_, kModel).data, skins, kView);
}

MiniGyro::Named MiniGyro::Drawings(const Pictures& stock, const Bytes& page_like, const Bytes& sign_like) const {
    Named out;
    for (bool upgraded : {false, true})
        out.emplace_back(std::string("UI_Pandora_Stats_Minigyro") + (upgraded ? "_Upgrade" : "") + ".tga",
                         Encode(UpgradePage(stock, kMiniGyroWord, kBars[upgraded], upgraded, Drawn(upgraded)), page_like));
    out.emplace_back("UI_pandora_planestats_PF_Minigyro_Upgrade.tga", Encode(Sign(stock, kMiniGyroWord, kBars[1], true), sign_like));
    return out;
}

Bytes MiniGyro::File(bool upgraded, const Named& drawings) const {
    Records out = records_;
    if (upgraded) {
        for (Record& r : out) {
            if (r.name == kStockSkin) r = {r.kind, kSkin, skin_};
            else if (r.name == kModel) {
                Bytes model = Renamed(r.data, kStockSkin, kSkin);
                for (const char* part : {"", "_dmg0", "_dmg1", "_dmg2", "_dmg3", "_dmg4"})
                    model = Renamed(model, std::string("AirplanePF_Minigyro") + part, std::string("AirplanePF_MiniGyro_Upgrade") + part);
                r = {r.kind, kUpgradedModel, std::move(model)};
            }
        }
    }
    auto models = std::find_if(out.begin(), out.end(), [](const Record& r) { return r.kind != Record::Texture; });
    Records extra;
    for (const auto& [name, data] : drawings) extra.push_back({Record::Texture, name, data});
    out.insert(models, extra.begin(), extra.end());
    return SavePlane(out);
}

// the raise is that of the game's nine upgraded planes, and the price that of its cheapest upgrades
void MiniGyro::Airplane(Table& db) {
    db.Set(kNormal, {{"CostForUpgrade", 3000}, {"TokensForUpgrade", 10}});
    db.Set(kUpgraded, {{"BaseConfig", kNormal}, {"BoostSpeed", db.Plus("AI_Minigyro", "BoostSpeed", 30)},
                       {"MaxSpeed", db.Plus("AI_Minigyro", "MaxSpeed", 50)}, {"Health", db.Plus("AI_Minigyro", "Health", 1200)},
                       {"SecondaryWeapon", kUpgradedGun}, {"SecondaryWeaponAmmo", 25}, {"SecondaryWeaponMaxAmmo", 25},
                       {"model", kUpgradedModel}});
}

void MiniGyro::Guns(Table& db) {
    db.Set(kUpgradedGun, db.All(kGun));
    db.Set(kUpgradedGun, {{"Projectile", kUpgradedShot}});
}

void MiniGyro::Projectiles(Table& db) {
    db.Set(kUpgradedShot, db.All(kShot));
    db.Set(kUpgradedShot, {{"Damage", 650}});
}

}  // namespace campaign
