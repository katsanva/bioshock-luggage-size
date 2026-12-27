// Shrinks BioShock Remastered's oversized suitcases as a level or a saved game starts, before their physics bodies exist,
// so the engine builds each body in the new size. Nothing on disk changes.
#include "placement.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <vector>

namespace {

// The one build the addresses below were derived for: the Steam "Legacy Edition" of 2026-12-11.
constexpr uint32_t kTimeDateStamp = 0x6B1C5B22;
constexpr uint32_t kSizeOfImage = 0x01B94000;

// The virtual that builds an actor's physics body, in the table of PhysicalReactiveActor: the class of every suitcase
// that can move.
constexpr uint32_t kInitSlotRva = 0x1110130 + 0x234;
constexpr uint32_t kInitRva = 0x6C3070;

constexpr uint32_t kActivateRva = 0x529EC0; // wakes an actor's physics body
constexpr uint32_t kNamesRva = 0x1897F14; // the engine's name table: an array of entries
constexpr uint32_t kNameText = 0x10;      // an entry's UTF-16 text
constexpr uint32_t kObjectName = 0x28;    // name index, then the number after it

constexpr uint32_t kActorStaticMesh = 0x94;
constexpr uint32_t kActorState = 0xCC;
constexpr uint32_t kActorLeaveAlone = 0x220; // fixed scenery, or destroyed: the engine changes no mesh on these
constexpr uint32_t kActorDirty = 0xD0;
constexpr uint32_t kActorLevel = 0xFC;
constexpr uint32_t kActorLocation = 0x1D8;
constexpr uint32_t kActorRotation = 0x1E4;
constexpr uint32_t kActorDrawScale = 0x2AC;
constexpr uint32_t kActorCollision = 0x304; // bit 0: listed in the level's collision hash
constexpr uint32_t kActorTransformValid = 0x3E4;
constexpr uint32_t kActorRenderRevision = 0x3F4;
constexpr uint32_t kMeshBox = 0x40;
constexpr uint32_t kLevelActors = 0x44; // pointer, then count
constexpr uint32_t kLevelHash = 0x144;
constexpr int kHashAdd = 2, kHashRemove = 3; // its virtuals

constexpr const wchar_t* kMeshes[] = {L"debris_luggageA", L"debris_luggageB", L"debris_luggageC", L"debris_luggageD",
                                      L"debris_luggageE", L"suitcaseopen",    L"suitcaseclosed"};

// Three suitcases in 6-Slums cover gaps in the floor. At half size they fall through and out of the level.
constexpr bls::Vec kOverGaps[] = {{4635, 18629, -287}, {6507, 17184, 185}, {13056, 208, -77}};

using InitFn = uint8_t(__thiscall*)(uint8_t* actor);
using ActivateFn = void(__thiscall*)(uint8_t* actor, int activate);
using HashFn = void(__thiscall*)(void* hash, uint8_t* actor);

uint8_t* g_base = nullptr;
float g_scale = 0.5f;
std::vector<uint8_t*> g_toWake; // shrunk, waiting for their bodies
wchar_t g_log[MAX_PATH];

template <class T>
T& at(uint8_t* object, uint32_t offset) {
    return *reinterpret_cast<T*>(object + offset);
}

void log(const char* text, DWORD how = OPEN_ALWAYS) {
    const HANDLE file = CreateFileW(g_log, FILE_APPEND_DATA | (how == CREATE_ALWAYS ? GENERIC_WRITE : 0),
                                    FILE_SHARE_READ, nullptr, how, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(file, text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
    CloseHandle(file);
}

bool isSuitcase(uint8_t* actor) {
    uint8_t* mesh = at<uint8_t*>(actor, kActorStaticMesh);
    if (!mesh || at<int32_t>(mesh, kObjectName + 4) != 0) return false;
    uint8_t* entry = at<uint8_t**>(g_base, kNamesRva)[at<int32_t>(mesh, kObjectName)];
    if (!entry) return false;
    for (const wchar_t* name : kMeshes)
        if (_wcsicmp(reinterpret_cast<const wchar_t*>(entry + kNameText), name) == 0) return true;
    return false;
}

bool coversGap(const bls::Vec& at) {
    for (const bls::Vec& gap : kOverGaps)
        if (std::fabs(at.x - gap.x) < 2 && std::fabs(at.y - gap.y) < 2 && std::fabs(at.z - gap.z) < 2) return true;
    return false;
}

bool tooBig(uint8_t* actor) {
    return at<float>(actor, kActorDrawScale) > g_scale && !(at<uint32_t>(actor, kActorState) & kActorLeaveAlone) &&
           isSuitcase(actor) && !coversGap(at<bls::Vec>(actor, kActorLocation));
}

void place(uint8_t* level, uint8_t* actor, const bls::Placed& to) {
    // The steps the engine itself takes when it changes an actor's mesh.
    void* hash = (at<uint32_t>(actor, kActorCollision) & 1) ? at<void*>(level, kLevelHash) : nullptr;
    const auto hashCall = [&](int which) {
        if (hash) (*static_cast<HashFn**>(hash))[which](hash, actor);
    };
    hashCall(kHashRemove);
    at<float>(actor, kActorDrawScale) = to.scale;
    at<bls::Vec>(actor, kActorLocation) = to.location;
    hashCall(kHashAdd);
    at<uint32_t>(actor, kActorDirty) |= 0x10;
    at<uint8_t>(actor, kActorTransformValid) = 0;
    ++at<int32_t>(actor, kActorRenderRevision);
}

// The first oversized suitcase to get its body brings all of them down together, because they stand on each other.
void shrinkLevel(uint8_t* level) {
    std::vector<uint8_t*> actors;
    std::vector<bls::Case> cases;
    uint8_t** all = at<uint8_t**>(level, kLevelActors);
    const int count = at<int32_t>(level, kLevelActors + 4);
    for (int i = 0; i < count; ++i) {
        uint8_t* actor = all[i];
        if (!actor || !tooBig(actor)) continue;
        uint8_t* mesh = at<uint8_t*>(actor, kActorStaticMesh);
        actors.push_back(actor);
        cases.push_back({at<bls::Vec>(actor, kActorLocation), at<bls::Rot>(actor, kActorRotation),
                         at<float>(actor, kActorDrawScale), at<bls::Vec>(mesh, kMeshBox),
                         at<bls::Vec>(mesh, kMeshBox + sizeof(bls::Vec))});
    }
    const std::vector<bls::Placed> placed = bls::shrink(cases, g_scale);
    for (size_t i = 0; i < actors.size(); ++i) place(level, actors[i], placed[i]);
    g_toWake = actors;

    char line[96];
    std::snprintf(line, sizeof line, "%u suitcases shrunk to %.2f\r\n", static_cast<unsigned>(actors.size()), g_scale);
    log(line);
}

uint8_t __fastcall initBody(uint8_t* actor, void*) {
    uint8_t* level = at<uint8_t*>(actor, kActorLevel);
    if (level && tooBig(actor)) shrinkLevel(level);
    const uint8_t result = reinterpret_cast<InitFn>(g_base + kInitRva)(actor);
    // A body starts asleep. Awake, it settles on what is really under it: the boxes only come close to that.
    const auto wake = std::find(g_toWake.begin(), g_toWake.end(), actor);
    if (wake != g_toWake.end()) {
        g_toWake.erase(wake);
        reinterpret_cast<ActivateFn>(g_base + kActivateRva)(actor, 1);
    }
    return result;
}

const char* install() {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(g_base + dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != kTimeDateStamp || nt->OptionalHeader.SizeOfImage != kSizeOfImage)
        return "not the Steam Legacy Edition build of 2026-12-11 - left alone";

    void*& entry = at<void*>(g_base, kInitSlotRva);
    if (entry != g_base + kInitRva) return "another mod is in the way - left alone";
    DWORD old = 0;
    if (!VirtualProtect(&entry, sizeof entry, PAGE_READWRITE, &old)) return "could not patch the game";
    entry = reinterpret_cast<void*>(&initBody);
    VirtualProtect(&entry, sizeof entry, old, &old);
    return "ready";
}

// <plugin>.log and <plugin>.ini, beside the plugin.
bool besidePlugin(HMODULE self, const wchar_t* extension, wchar_t (&path)[MAX_PATH]) {
    const DWORD length = GetModuleFileNameW(self, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return false;
    wchar_t* dot = wcsrchr(path, L'.');
    return dot && wcscpy_s(dot, MAX_PATH - (dot - path), extension) == 0;
}

void readScale(HMODULE self) {
    wchar_t ini[MAX_PATH], text[32];
    if (!besidePlugin(self, L".ini", ini)) return;
    GetPrivateProfileStringW(L"Suitcases", L"Scale", L"", text, 32, ini);
    const float scale = wcstof(text, nullptr);
    if (scale >= 0.2f && scale <= 1.0f) g_scale = scale;
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        g_base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
        besidePlugin(instance, L".log", g_log);
        readScale(instance);
        char line[160];
        std::snprintf(line, sizeof line, "BioshockLuggageSize %s, scale %.2f: %s\r\n", BLS_VERSION, g_scale, install());
        log(line, CREATE_ALWAYS);
    }
    return TRUE;
}
