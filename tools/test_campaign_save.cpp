// Runs src/common/campaign_save.cpp and campaign_hooks.cpp with the game's own code for its variables and its save
// (tools\test_campaign_save.ps1 builds it, 32-bit). The program and the saves are the player's own and never part of this
// repository. No game is started: only the routines named below run, on what was read from the copies of the saves, and
// nothing is written.
//   test_campaign_save <default.xbe, or one with the title update merged in> <CrimsonData.txt> ...
// Each save is one without the upgrade: the test buys it.
//
// The program needs its own addresses, from 0x10000 on. Windows may have used some before main, so the test starts itself
// again, halted, and takes them first.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "campaign_hooks.h"
#include "campaign_save.h"
#include "cheats.h"
#include "cpu/x86_context.h"
#include "file_tools.h"
#include "kernel/kernel.h"
#include "kernel/memory.h"

using file_tools::U32;

// ---- what campaign_hooks.cpp uses of the port

namespace kernel {
uint8_t* g_base = nullptr;  // the game's addresses are this process's own
}
uint32_t mem::AllocSystem(uint32_t size, uint32_t) { return uint32_t(uintptr_t(std::calloc(1, size))); }
bool cheats::Manager(uint32_t caller) { return (caller >= 0x43000 && caller < 0x45000) || (caller >= 0x34E090 && caller < 0x34E780); }

namespace {

constexpr uint32_t kFirst = 0x10000, kSize = 0x3F0000;

// the game's routines
constexpr uint32_t kGetVar = 0x43830, kGetVarEnd = 0x43888, kSetVar = 0x43890, kLoad = 0x44130, kAtoi = 0x1F1AF5, kAtof = 0x1F1D74;
uint32_t g_save = 0x43D40;  // or the title update's

bool g_hooked = false;       // false: the game, or a port from before the upgrade
char* g_text = nullptr;      // where the save's text is put together
std::string g_saved;

uint8_t* At(uint32_t va) { return reinterpret_cast<uint8_t*>(uintptr_t(va)); }

void* __cdecl Allocate(uint32_t size) {
    void* p = std::calloc(1, size);
    if (size == 0x8014) g_text = static_cast<char*>(p);
    return p;
}
void __cdecl Release(void* p) { std::free(p); }
// the save is signed and written after this; a failure here ends the routine, and no file is touched
uint32_t __stdcall Signature(uint32_t) {
    g_saved = g_text;
    return ~0u;
}

void __cdecl HookSet(uint32_t esp) {
    if (!g_hooked) return;
    X86Context ctx{};
    ctx.esp = esp;
    campaign_hooks::SetVar(ctx, kernel::g_base);
}
uint32_t __cdecl HookGet(uint32_t esp, uint32_t eax) {
    if (!g_hooked) return eax;
    X86Context ctx{};
    ctx.esp = esp, ctx.eax = eax;
    campaign_hooks::GetVar(ctx, kernel::g_base);
    return ctx.eax;
}
// at setVar's entry; then the five bytes the jump took
__declspec(naked) void EnterSet() {
    __asm {
        pushad
        lea eax, [esp + 32]
        push eax
        call HookSet
        add esp, 4
        popad
        sub esp, 20h
        push ebx
        push esi
        push 43895h
        ret
    }
}
// getVar's end
__declspec(naked) void LeaveGet() {
    __asm {
        pop esi
        add esp, 20h
        mov ecx, esp
        push eax
        push ecx
        call HookGet
        add esp, 8
        ret 4
    }
}

void Jump(uint32_t from, const void* to) {
    const uint32_t far_ = uint32_t(uintptr_t(to)) - (from + 5);
    *At(from) = 0xE9;
    std::memcpy(At(from + 1), &far_, 4);
}
void Bytes(uint32_t at, std::initializer_list<uint8_t> bytes) { std::copy(bytes.begin(), bytes.end(), At(at)); }

bool Map(const std::vector<uint8_t>& xbe) {
    const uint32_t base = U32(xbe, 0x104), count = U32(xbe, 0x11C), table = U32(xbe, 0x120) - base;
    const size_t head = std::min<size_t>(U32(xbe, 0x108), 0x1000);
    if (base != kFirst || count > 64 || head > xbe.size()) return false;
    std::memcpy(At(base), xbe.data(), head);
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t s = table + i * 56, to = U32(xbe, s + 4), raw = U32(xbe, s + 12), size = U32(xbe, s + 16);
        if (raw > xbe.size() || size > xbe.size() - raw) return false;
        if (to < kFirst || to > kFirst + kSize || size > kFirst + kSize - to) return false;
        std::memcpy(At(to), xbe.data() + raw, size);
        if (to == 0x34A000) g_save = 0x34E090;
    }
    Jump(0x131880, reinterpret_cast<void*>(&Allocate));
    Jump(0x1318A0, reinterpret_cast<void*>(&Release));
    Jump(0x1C6F61, reinterpret_cast<void*>(&Signature));
    Jump(kSetVar, reinterpret_cast<void*>(&EnterSet));
    Jump(kGetVarEnd, reinterpret_cast<void*>(&LeaveGet));
    Bytes(0x1B08C0, {0xC3});                    // after loading: tells the controls and the sound
    Bytes(0x46F50, {0xC3});
    Bytes(0xF7D90, {0x31, 0xC0, 0xC2, 4, 0});  // is this a multiplayer game: no
    FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
    return true;
}

// ---- the game's object with its variables

uint8_t* g_manager = nullptr;

void NewSession(bool hooked, bool mini_gyro) {  // as after a start of the game
    g_manager = static_cast<uint8_t*>(std::calloc(1, 0x1000));
    auto head = static_cast<uint8_t*>(std::calloc(1, 0x50));
    const uint32_t h = uint32_t(uintptr_t(head)), m = uint32_t(uintptr_t(g_manager));
    for (int i = 0; i < 12; i += 4) std::memcpy(head + i, &h, 4);
    head[0x4C] = head[0x4D] = 1;
    std::memcpy(g_manager + 0x16C, &h, 4);
    std::memcpy(At(campaign_save::kManager), &m, 4);
    g_hooked = hooked;
    campaign_hooks::Set(0, mini_gyro);
}

const char* Read(const char* name) { return reinterpret_cast<const char*(__thiscall*)(void*, const char*)>(uintptr_t(kGetVar))(g_manager, name); }
int Number(const char* name) { return reinterpret_cast<int(__cdecl*)(const char*)>(uintptr_t(kAtoi))(Read(name)); }
double Decimal(const char* name) { return reinterpret_cast<double(__cdecl*)(const char*)>(uintptr_t(kAtof))(Read(name)); }
void Write(const char* name, const std::string& value) {
    reinterpret_cast<void(__thiscall*)(void*, const char*, const char*)>(uintptr_t(kSetVar))(g_manager, name, value.c_str());
}
void Load(const std::string& text) { reinterpret_cast<void(__thiscall*)(void*, const char*)>(uintptr_t(kLoad))(g_manager, text.c_str()); }
std::string Save() {
    g_saved.clear();
    reinterpret_cast<bool(__thiscall*)(void*)>(uintptr_t(g_save))(g_manager);
    return g_saved;
}

// ---- the checks

int g_failed = 0, g_checked = 0;
void Check(bool good, const std::string& what) {
    g_checked++;
    if (!good) g_failed++;
    std::printf("  %s %s\n", good ? "ok    " : "FAILED", what.c_str());
}

std::map<std::string, std::string> Lines(const std::string& text) {
    std::map<std::string, std::string> out;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size()), is = text.find('=', at);
        if (is < end) out[text.substr(at, is - at)] = text.substr(is + 1, end - is - 1);
        at = end + 1;
    }
    return out;
}
std::string Changed(const std::string& a, const std::string& b) {
    std::string out;
    auto x = Lines(a), y = Lines(b);
    for (auto& [k, v] : y)
        if (!x.count(k) || x[k] != v) out += (out.empty() ? "" : ", ") + k + "=" + v;
    for (auto& [k, v] : x)
        if (!y.count(k)) out += (out.empty() ? "" : ", ") + k + " gone";
    return out;
}
std::string State() {
    return std::to_string(Number("g_PF_Minigyro")) + " " + Read("g_Player0Plane") + " " + Read("g_Player0Score") + " " + Read("g_Player0UpgradeTokens");
}

struct Version {
    const char* name;
    bool hooked, mini_gyro;
};
constexpr Version kOld{"an older version", false, false}, kOff{"the option off", true, false}, kOn{"the option on", true, true};

// a save loaded, something done, and saved
std::string Play(const Version& v, const std::string& save, const std::function<void()>& what = {}) {
    NewSession(v.hooked, v.mini_gyro);
    Load(save);
    if (what) what();
    return Save();
}

void Run(const std::string& original) {
    // 1. a save without the upgrade is not touched
    for (const Version& v : {kOld, kOff, kOn}) Check(Play(v, original) == original, std::string("loaded and saved with ") + v.name + ": the same save");

    // the Mini-Gyro found, and money
    const std::string found = Play(kOn, original, [] {
        Write("g_PF_Minigyro", "1");
        Write("g_Player0Score", "9000");
        Write("g_Player0UpgradeTokens", "25");
        Write("g_Player0Plane", "PF_MiniGyro");
        Check(State() == "1 PF_MiniGyro 9000 25", "found, not upgraded: " + State());
    });
    Check(Lines(found)["g_PF_Minigyro"] == "1", "and saved as the game does: g_PF_Minigyro=" + Lines(found)["g_PF_Minigyro"]);

    // 2. bought, as the hangar does it, and selected
    auto buy = [] {
        Write("g_Player0Score", std::to_string(Number("g_Player0Score") - 3000));
        Write("g_Player0UpgradeTokens", std::to_string(Number("g_Player0UpgradeTokens") - 10));
        Write("g_PF_Minigyro", "2");
        Write("g_Player0Plane", "PF_MiniGyro_Upgrade");
    };
    const std::string bought = Play(kOn, found, [&] {
        buy();
        Check(State() == "2 PF_Minigyro_Upgrade 6000 15", "bought and selected: " + State());
    });
    std::printf("         in the save: %s\n", Changed(found, bought).c_str());
    auto kept = Lines(bought);
    Check(kept["g_PF_Minigyro"] == "1u" && kept["g_Player0Plane"] == "PF_Minigyro" && kept["g_Player0Score"] == "6000" && kept["g_Player0UpgradeTokens"] == "15",
          "the save names no plane that the game does not have, and what was paid is paid");

    // 3. every other version reads the normal one, and gives the save back as it was
    for (const Version& v : {kOld, kOff}) {
        const std::string name = v.name;
        const std::string back = Play(v, bought, [&] {
            Check(State() == "1 PF_Minigyro 6000 15", "read with " + name + ": " + State());
            Check(Decimal("g_PF_Minigyro") == 1, "and 1 for the code that reads it as a decimal number");
        });
        Check(back == bought, "saved again with " + name + ": the same save");
        Play(kOn, back, [&] { Check(State() == "2 PF_Minigyro_Upgrade 6000 15", "then with the option on: " + State()); });

        // played on: money earned, another plane selected, and the Mini-Gyro selected again
        const std::string on = Play(v, bought, [&] {
            Write("g_Player0Score", std::to_string(Number("g_Player0Score") + 500));
            Write("g_Player0Plane", "PF_Devastator");
        });
        Play(kOn, on, [&] { Check(State() == "2 PF_Devastator 6500 15", "a Devastator selected with " + name + ", then the option on: " + State()); });
        const std::string again = Play(v, on, [] { Write("g_Player0Plane", "PF_MiniGyro"); });
        Play(kOn, again, [&] { Check(State() == "2 PF_Minigyro_Upgrade 6500 15", "the Mini-Gyro selected with " + name + ", then the option on: " + State()); });
    }

    // 4. the story
    const std::string gauntlet = Play(kOn, bought, [] {
        Write("g_LC_GauntletPlane", "PF_Minigyro_Upgrade");
        Check(!std::strcmp(Read("g_LC_GauntletPlane"), "PF_Minigyro_Upgrade"), "Gauntlet's own note of the plane");
        Write("g_PF_Minigyro", "1");
        Check(Number("g_PF_Minigyro") == 2, "the story gives the Mini-Gyro once more: still upgraded");
    });
    Check(Lines(gauntlet)["g_LC_GauntletPlane"] == "PF_Minigyro" && Lines(gauntlet)["g_PF_Minigyro"] == "1u", "and in the save");

    // 5. another save loaded in the same session, without the upgrade
    NewSession(true, true);
    Load(bought);
    Load(found);
    Check(State() == "1 PF_MiniGyro 9000 25", "another save loaded after it: " + State());

    // 6. a save that has the upgrade as the game would keep it, for example changed by hand
    std::string plain = bought;
    plain.replace(plain.find("g_PF_Minigyro=1u"), 16, "g_PF_Minigyro=2");
    plain.replace(plain.find("g_Player0Plane=PF_Minigyro"), 26, "g_Player0Plane=PF_Minigyro_Upgrade");
    Play(kOff, plain, [&] { Check(State() == "1 PF_Minigyro 6000 15", "a save with 2 in it, with the option off: " + State()); });
}

int Halted(int argc, char** argv) {
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, sizeof self);
    std::string line = std::string("\"") + self + "\" --in-place";
    for (int i = 1; i < argc; i++) line += std::string(" \"") + argv[i] + "\"";
    for (int attempt = 0; attempt < 200; attempt++) {
        STARTUPINFOA si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        std::string copy = line;
        if (!CreateProcessA(self, copy.data(), nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi)) return std::printf("could not start\n"), 2;
        DWORD code = 2;
        const bool room = VirtualAllocEx(pi.hProcess, At(kFirst), kSize, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE) != nullptr;
        if (room) ResumeThread(pi.hThread), WaitForSingleObject(pi.hProcess, INFINITE), GetExitCodeProcess(pi.hProcess, &code);
        else TerminateProcess(pi.hProcess, 2);
        CloseHandle(pi.hThread), CloseHandle(pi.hProcess);
        if (room) return int(code);
    }
    return std::printf("Windows has the program's addresses in use\n"), 2;
}

LONG WINAPI Crashed(EXCEPTION_POINTERS* e) {
    std::printf("crashed at %p, code %08lX\n", e->ExceptionRecord->ExceptionAddress, e->ExceptionRecord->ExceptionCode);
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 3);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) return std::printf("usage: test_campaign_save <default.xbe> <CrimsonData.txt> ...\n"), 2;
    if (std::strcmp(argv[1], "--in-place")) return Halted(argc, argv);
    SetUnhandledExceptionFilter(Crashed);
    std::vector<uint8_t> xbe;
    if (!file_tools::ReadFile(argv[2], xbe) || !Map(xbe)) return std::printf("not the game's program\n"), 2;
    std::printf("the save routine at %X\n", g_save);
    for (int i = 3; i < argc; i++) {
        std::vector<uint8_t> file;
        if (!file_tools::ReadFile(argv[i], file) || file.size() < 21) return std::printf("no save: %s\n", argv[i]), 2;
        std::printf("save %d, %zu variables\n", i - 2, Lines(std::string(file.begin(), file.end() - 20)).size());
        Run(std::string(file.begin(), file.end() - 21));  // without the zero at the end and the signature
    }
    std::printf("%d checks, %d failed\n", g_checked, g_failed);
    return g_failed != 0;
}
