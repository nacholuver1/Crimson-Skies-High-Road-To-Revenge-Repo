#include "campaign_save.h"

#include <cstring>

namespace campaign_save {

const char* const kTexts[kTexts_] = {"1u", "2", "1", "PF_Minigyro", "PF_Minigyro_Upgrade"};

namespace {

constexpr char kUnlock[] = "g_PF_Minigyro";  // 0 not found, 1 owned, 2 upgraded
constexpr const char* kSelected[] = {"g_Player0Plane", "g_LC_GauntletPlane"};

// where the two loaders of variables return to: the save's lines, and the state of an unfinished mission. What they load is
// kept as it is
constexpr uint32_t kLoaders[] = {0x44223, 0x7A286};

int Low(uint8_t c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int Compare(const uint8_t* a, const char* b) {  // as the game compares names: any case
    for (;; a++, b++) {
        const int d = Low(*a) - Low(uint8_t(*b));
        if (d || !*a) return d;
    }
}
bool Is(const uint8_t* a, const char* b) { return !Compare(a, b); }

uint32_t Word(const uint8_t* base, uint32_t at) {
    uint32_t v;
    std::memcpy(&v, base + at, sizeof v);
    return v;
}

// the game's strings: 16 bytes of text or a pointer to a longer one, the length, the room
const uint8_t* String(const uint8_t* base, uint32_t at) { return base + (Word(base, at + 0x14) < 16 ? at : Word(base, at)); }

}  // namespace

const uint8_t* Find(const uint8_t* base, const char* name) {
    const uint32_t manager = Word(base, kManager);
    if (!manager) return nullptr;
    // a std::map: the head's parent is the root, a node has left, parent, right, the name, the value and a mark for the head
    const uint32_t head = Word(base, manager + 0x16C);
    if (!head) return nullptr;
    uint32_t node = Word(base, head + 4);
    for (int depth = 0; depth < 64 && node && !base[node + 0x4D]; depth++) {
        const int d = Compare(String(base, node + 0x14), name);
        if (!d) return String(base, node + 0x34);
        node = Word(base, node + (d < 0 ? 8 : 0));
    }
    return nullptr;
}

Text Keep(const uint8_t* base, const uint8_t* name, const uint8_t* value, uint32_t caller) {
    if (Is(value, kTexts[kUpgradedPlane])) return kPlane;  // whichever variable it is
    if (!Is(name, kUnlock)) return kNone;
    if (Is(value, kTexts[kUpgraded])) return kOwnedUpgraded;
    // a story activity gives the Mini-Gyro again when it is flown once more: that does not take the upgrade away
    if (!Is(value, kTexts[kOwned])) return kNone;
    for (uint32_t loader : kLoaders)
        if (caller == loader) return kNone;
    const uint8_t* now = Find(base, kUnlock);
    return now && Is(now, kTexts[kOwnedUpgraded]) ? kOwnedUpgraded : kNone;
}

Text Answer(const uint8_t* base, const uint8_t* name, const uint8_t* kept) {
    if (Is(name, kUnlock)) return Is(kept, kTexts[kOwnedUpgraded]) ? kUpgraded : kNone;
    for (const char* selected : kSelected) {
        if (!Is(name, selected)) continue;
        if (!Is(kept, kTexts[kPlane])) return kNone;
        const uint8_t* now = Find(base, kUnlock);
        return now && Is(now, kTexts[kOwnedUpgraded]) ? kUpgradedPlane : kNone;
    }
    return kNone;
}

}  // namespace campaign_save
