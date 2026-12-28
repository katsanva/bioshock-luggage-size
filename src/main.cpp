// Resizes BioShock Remastered's oversized suitcases and Gene Banks as a level or a saved game starts, before their
// physics bodies exist, so the engine builds each body in the new size. Nothing on disk changes.
#include "map_scale.h"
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
constexpr uint32_t kGeneBankInitSlotRva = 0x1112738 + 0x234; // the same virtual, for the Gene Bank
constexpr uint32_t kActorInitRva = 0x396A30;

constexpr uint32_t kActivateRva = 0x529EC0; // wakes an actor's physics body
constexpr uint32_t kNamesRva = 0x1897F14; // the engine's name table: an array of entries
constexpr uint32_t kNameText = 0x10;      // an entry's UTF-16 text
constexpr uint32_t kObjectOuter = 0x1C;   // a level's is the package named after its map
constexpr uint32_t kObjectName = 0x28;    // name index, then one more than the number after it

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

// The classes of the movable suitcases and loose masks, which name the actors too, and their letters in map_scale.h.
constexpr struct {
    const wchar_t* name;
    char mesh;
} kSuitcases[] = {{L"dyn_debris_luggageA", 'A'}, {L"dyn_debris_luggageB", 'B'}, {L"dyn_debris_luggageC", 'C'},
                  {L"dyn_debris_luggageD", 'D'}, {L"dyn_debris_luggageE", 'E'}, {L"dyn_suitcaseopen", 'o'},
                  {L"dyn_suitcaseclosed", 'c'}, {L"dyn_weldingmask", bls::kMask}};

using InitFn = uint8_t(__thiscall*)(uint8_t* actor);
using ActivateFn = void(__thiscall*)(uint8_t* actor, int activate);
using HashFn = void(__thiscall*)(void* hash, uint8_t* actor);

uint8_t* g_base = nullptr;
float g_scale = 0.7f, g_maskScale = 0.8f, g_geneBankScale = 0.8f;
std::vector<uint8_t*> g_toWake; // changed, waiting for their bodies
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

const wchar_t* nameOf(uint8_t* object) {
    uint8_t* entry = at<uint8_t**>(g_base, kNamesRva)[at<int32_t>(object, kObjectName)];
    return entry ? reinterpret_cast<const wchar_t*>(entry + kNameText) : L"";
}

struct Wanted {
    float scale; // 0 to leave the actor alone
    float edgeY;
    bool settles;
};

// The scale comes from the map's own, not from the current one, so a case that a saved game stored small grows again
// when the player raises the scale.
Wanted wanted(uint8_t* level, uint8_t* actor) {
    const Wanted no{0, bls::kNoEdge, false};
    if (!at<uint8_t*>(actor, kActorStaticMesh) || (at<uint32_t>(actor, kActorState) & kActorLeaveAlone)) return no;
    const wchar_t* name = nameOf(actor);
    for (const auto& suitcase : kSuitcases) {
        if (_wcsicmp(name, suitcase.name) != 0) continue;
        uint8_t* package = at<uint8_t*>(level, kObjectOuter);
        if (!package) return no;
        const wchar_t* map = nameOf(package);
        const int number = at<int32_t>(actor, kObjectName + 4) - 1;
        const float original = bls::mapScale(map, suitcase.mesh, number);
        const float most = suitcase.mesh == bls::kMask ? g_maskScale : g_scale;
        return {bls::coversGap(map, suitcase.mesh, number) ? original : std::fmin(original, most),
                bls::railing(map, suitcase.mesh, number, at<bls::Vec>(actor, kActorLocation)),
                suitcase.mesh == bls::kMask};
    }
    return no;
}

bool wrongScale(uint8_t* actor, float scale) { return std::fabs(at<float>(actor, kActorDrawScale) - scale) > 0.001f; }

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

// The first suitcase that is not as wanted to get its body has all of them arranged, because they stand on each other.
void arrange(uint8_t* level) {
    std::vector<uint8_t*> actors;
    std::vector<bls::Case> cases;
    uint8_t** all = at<uint8_t**>(level, kLevelActors);
    const int count = at<int32_t>(level, kLevelActors + 4);
    for (int i = 0; i < count; ++i) {
        uint8_t* actor = all[i];
        if (!actor) continue;
        const Wanted want = wanted(level, actor);
        if (want.scale == 0) continue;
        uint8_t* mesh = at<uint8_t*>(actor, kActorStaticMesh);
        actors.push_back(actor);
        cases.push_back({at<bls::Vec>(actor, kActorLocation), at<bls::Rot>(actor, kActorRotation),
                         at<float>(actor, kActorDrawScale), want.scale, at<bls::Vec>(mesh, kMeshBox),
                         at<bls::Vec>(mesh, kMeshBox + sizeof(bls::Vec)), want.edgeY, want.settles});
    }
    const std::vector<bls::Placed> placed = bls::resize(cases);
    std::vector<uint8_t*> changed;
    for (size_t i = 0; i < actors.size(); ++i) {
        const bls::Vec &from = cases[i].location, &to = placed[i].location;
        if (!wrongScale(actors[i], placed[i].scale) && std::fabs(from.x - to.x) < 1 && std::fabs(from.y - to.y) < 1 &&
            std::fabs(from.z - to.z) < 1)
            continue;
        place(level, actors[i], placed[i]);
        changed.push_back(actors[i]);
    }
    if (changed.empty()) return;
    g_toWake = changed;

    char line[96];
    std::snprintf(line, sizeof line, "%u suitcases and masks changed\r\n", static_cast<unsigned>(changed.size()));
    log(line);
}

uint8_t __fastcall initBody(uint8_t* actor, void*) {
    uint8_t* level = at<uint8_t*>(actor, kActorLevel);
    if (level) {
        const Wanted want = wanted(level, actor);
        if (want.scale > 0 && (wrongScale(actor, want.scale) || want.edgeY != bls::kNoEdge)) arrange(level);
    }
    const uint8_t result = reinterpret_cast<InitFn>(g_base + kInitRva)(actor);
    // A body starts asleep. Awake, it settles on what is really under it: the boxes only come close to that.
    const auto wake = std::find(g_toWake.begin(), g_toWake.end(), actor);
    if (wake != g_toWake.end()) {
        g_toWake.erase(wake);
        reinterpret_cast<ActivateFn>(g_base + kActivateRva)(actor, 1);
    }
    return result;
}

uint8_t __fastcall initGeneBank(uint8_t* actor, void*) {
    uint8_t* level = at<uint8_t*>(actor, kActorLevel);
    uint8_t* mesh = at<uint8_t*>(actor, kActorStaticMesh);
    uint8_t* package = level ? at<uint8_t*>(level, kObjectOuter) : nullptr;
    if (package && mesh) {
        const int number = at<int32_t>(actor, kObjectName + 4) - 1;
        const float scale = std::fmin(bls::mapScale(nameOf(package), bls::kGeneBank, number), g_geneBankScale);
        if (wrongScale(actor, scale)) {
            const bls::Case machine{at<bls::Vec>(actor, kActorLocation), at<bls::Rot>(actor, kActorRotation),
                                    at<float>(actor, kActorDrawScale), scale, at<bls::Vec>(mesh, kMeshBox),
                                    at<bls::Vec>(mesh, kMeshBox + sizeof(bls::Vec))};
            place(level, actor, bls::resizeOnWall(machine));
            log("a Gene Bank changed\r\n");
        }
    }
    return reinterpret_cast<InitFn>(g_base + kActorInitRva)(actor);
}

bool isOriginal(uint32_t slot, uint32_t original) { return at<uint8_t*>(g_base, slot) == g_base + original; }

bool hook(uint32_t slot, void* function) {
    void*& entry = at<void*>(g_base, slot);
    DWORD old = 0;
    if (!VirtualProtect(&entry, sizeof entry, PAGE_READWRITE, &old)) return false;
    entry = function;
    VirtualProtect(&entry, sizeof entry, old, &old);
    return true;
}

const char* install() {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(g_base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(g_base + dos->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != kTimeDateStamp || nt->OptionalHeader.SizeOfImage != kSizeOfImage)
        return "not the Steam Legacy Edition build of 2026-12-11 - left alone";

    if (!isOriginal(kInitSlotRva, kInitRva) || !isOriginal(kGeneBankInitSlotRva, kActorInitRva))
        return "another mod is in the way - left alone";
    if (!hook(kInitSlotRva, reinterpret_cast<void*>(&initBody)) ||
        !hook(kGeneBankInitSlotRva, reinterpret_cast<void*>(&initGeneBank)))
        return "could not patch the game";
    return "ready";
}

// <plugin>.log and <plugin>.ini, beside the plugin.
bool besidePlugin(HMODULE self, const wchar_t* extension, wchar_t (&path)[MAX_PATH]) {
    const DWORD length = GetModuleFileNameW(self, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) return false;
    wchar_t* dot = wcsrchr(path, L'.');
    return dot && wcscpy_s(dot, MAX_PATH - (dot - path), extension) == 0;
}

void readScale(const wchar_t* ini, const wchar_t* section, float most, float& scale) {
    wchar_t text[32];
    GetPrivateProfileStringW(section, L"Scale", L"", text, 32, ini);
    const float read = wcstof(text, nullptr);
    if (read >= 0.2f && read <= most) scale = read;
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(instance);
        g_base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr));
        besidePlugin(instance, L".log", g_log);
        wchar_t ini[MAX_PATH];
        if (besidePlugin(instance, L".ini", ini)) {
            readScale(ini, L"Suitcases", 1.0f, g_scale);
            readScale(ini, L"Masks", 1.25f, g_maskScale);
            readScale(ini, L"GeneBanks", 1.0f, g_geneBankScale);
        }
        char line[160];
        std::snprintf(line, sizeof line, "BioshockLuggageSize %s, suitcases %.2f, masks %.2f, Gene Banks %.2f: %s\r\n",
                      BLS_VERSION, g_scale, g_maskScale, g_geneBankScale, install());
        log(line, CREATE_ALWAYS);
    }
    return TRUE;
}
