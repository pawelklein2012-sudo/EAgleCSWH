# ai-cs (bo7) — Prompt odtworzenia projektu

## Opis projektu

Stwórz **external cheat do Counter-Strike 2 (CS2)** w języku C++ dla Windows x64.
Program działa jako osobny proces (nie DLL injection), czyta i zapisuje pamięć `cs2.exe`
przez `ReadProcessMemory` / `WriteProcessMemory`, i renderuje przezroczysty overlay
na ekranie przez DirectX 11 + Dear ImGui.

---

## Stack technologiczny

- Język: **C++ (stdcpplatest)**, MSVC v143, Visual Studio 2022
- GUI: **Dear ImGui** (bundlowany, backend DX11 + Win32)
- Rendering: **DirectX 11** (`d3d11.lib`, `dxgi.lib`)
- Overlay: `dwmapi.lib` (DwmExtendFrameIntoClientArea, pełna przezroczystość)
- Pamięć: WinAPI `ReadProcessMemory`, `WriteProcessMemory`
- Ochrony: lazy_importer (ukrywa importy WinAPI), skCrypter (szyfruje stringi w compile-time)
- Cel: `cs2.exe` (Counter-Strike 2), platforma Windows x64

---

## Struktura katalogów

```
bo7/
  source/
    main.cpp
    framework/
      imgui/                    # cała biblioteka Dear ImGui (bundlowana)
      overlay/
        overlay.h               # okno DX11, pętla renderowania
        menu/
          menu.h                # GUI menu (ImGui tabs)
    utility/
      globals.h                 # wszystkie ustawienia (inline vars)
      kernel/
        comm.h                  # RPM/WPM, attach do procesu
      math/
        vec.h                   # Vector2, Vector3, Vector4
      protections/
        lazy.h                  # lazy_importer
        sk.h                    # skCrypter
    world/
      engine/sdk/cs2/
        cs2_offsets.h           # hardkodowane offsety CS2
        cs2_entities.h          # struktury graczy, odczyt entity
      loop/
        visual.h                # ESP, read-thread, W2S, skeleton
        aimbot.h                # Aimbot, RCS, Triggerbot
        misc.h                  # Bhop, autostrafe, FOV, viewmodel
```

---

## Kolejność tworzenia — krok po kroku

---

### KROK 1 — `utility/math/vec.h`

Stwórz podstawowe struktury matematyczne używane w całym projekcie:

```
struct Vector2 { float x, y; }
  operatory: +, -, *

struct Vector3 { float x, y, z; }
  operatory: +, -, *
  metody: Dot(v), length(), distance_to(v), is_zero()

struct Vector4 { float x, y, z, w; }
```

---

### KROK 2 — `utility/kernel/comm.h`

Stwórz warstwę komunikacji z pamięcią procesu docelowego.

**Namespace `slime::`:**
- `HANDLE h_process` — uchwyt do procesu
- `uintptr_t base` — baza `client.dll`
- `bool rpm(addr, &out, size)` — ReadProcessMemory
- `bool wpm(addr, &in, size)` — WriteProcessMemory
- `bool valid(addr)` — walidacja adresu (nie null, wyrównany)

**Namespace `mem::`:**
- `get_process_id(name)` — szuka PID przez `CreateToolhelp32Snapshot`
- `get_module_base(pid, moduleName)` — pobiera bazowy adres modułu
- `template<T> read<T>(addr)` — typowany odczyt wartości
- `read_chain(base, {offsets...})` — podąża łańcuchem wskaźników (pointer chain)
- `attach()` — pełny attach: PID → `OpenProcess` → baza `client.dll`

---

### KROK 3 — `utility/protections/lazy.h`

Wbuduj bibliotekę **lazy_importer** (Apache 2.0).

Zamiast wpisywać funkcje WinAPI do IAT (tabeli importów, widocznej statycznie),
hashuje nazwy funkcji w compile-time i szuka ich dynamicznie przez PEB.
Użycie: `LI(CreateWindowExW)(...)` zamiast `CreateWindowExW(...)`.

---

### KROK 4 — `utility/protections/sk.h`

Wbuduj bibliotekę **skCrypter** (MIT).

Szyfruje stringi literalne XOR-em z kluczem z `__TIME__` w compile-time.
String w binarce jest zaszyfrowany, deszyfruje się przy pierwszym użyciu.
Użycie: `skCrypt("nazwa okna")`.

---

### KROK 5 — `world/engine/sdk/cs2/cs2_offsets.h`

Namespace `cs2off` ze wszystkimi hardkodowanymi offsetami pamięci CS2:

**Globalne (od bazy `client.dll`):**
- `dwEntityList` — lista encji
- `dwLocalPlayerPawn` — lokalny gracz
- `dwViewMatrix` — macierz widoku 4x4
- `dwViewAngles` — kąty kamery lokalnego gracza
- `dwAttack` — stan ataku (LMB)

**Łańcuch do kości (od m_pGameSceneNode):**
- `m_CBodyComponent` → `m_skeletonInstance` → `m_modelState_in_skel` → `m_boneArray`

**Indeksy kości:**
- głowa = 7, szyja = 6, klatka = 5, miednica = 0

**Pola pawn:**
- zdrowie, team, lifeState, origin (pozycja), FOV, eye angles, liczba strzałów

**Pola controllera:**
- imię gracza, SteamID64, uchwyt do pawn (handle)

**Serwisy:**
- AimPunchServices (spray recoil) — punch kąty (pitch/yaw)
- CameraServices — FOV
- WeaponServices — aktualna broń

---

### KROK 6 — `world/engine/sdk/cs2/cs2_entities.h`

**`struct CTransform`** — 32-bajtowa struktura kości CS2:
- pozycja (x,y,z,w float) + kwaternion rotacji (4 float)

**`struct CS2Player`:**
```
bool valid, isAlive, isVisible, isScoped, bonesValid
int team, HP, armor
uint64_t steamId64
float distance
Vector3 origin, headPos
Vector3 bonePos[28]
char name[64]
uintptr_t pawnPtr
```

**`cs2_get_entity(entitySystem, index)`:**
- entity list CS2 jest chunk-based:
  - chunk = `index >> 9`
  - slot = `index & 0x1FF`
  - offset = slot `* 0x70`

**`cs2_read_players(out[64], localPos)`:**
- iteruje sloty 1–64
- resolwuje: controller → pawn handle → pawn pointer
- odczytuje wszystkie pola CS2Player
- odczytuje kości przez łańcuch wskaźników
- sprawdza widoczność (HP > 0 lub last hit time)

---

### KROK 7 — `utility/globals.h`

Centralny store wszystkich ustawień cheata jako `inline` zmienne w sub-namespace'ach:

```cpp
namespace globals {

  namespace settings {
    inline bool vsync = true;
  }

  namespace debug {
    inline bool show_debug = false;
    inline bool chain_debug = false;   // F8
    inline bool bone_debug = false;    // F9
  }

  namespace visual {
    // Włączniki
    inline bool esp_enabled = true;
    inline bool show_box = true;
    inline bool show_healthbar = true;
    inline bool show_name = true;
    inline bool show_armor = true;
    inline bool show_distance = true;
    inline bool show_snapline = false;
    inline bool show_steamid = false;
    inline bool show_skeleton = true;
    // Filtry
    inline bool team_check = true;
    inline float max_distance = 1000.f;
    // Kolory (ImVec4)
    inline ImVec4 color_enemy = {1,0,0,1};
    inline ImVec4 color_team  = {0,1,0,1};
  }

  namespace aimbot {
    inline bool enabled = false;
    inline int key = VK_RBUTTON;
    inline float fov = 5.f;
    inline float smooth = 5.f;
    inline int bone = 0;        // 0=head, 1=neck, 2=chest, 3=pelvis, 4=nearest
    inline bool team_check = true;
    inline bool only_visible = true;
    inline float rcs_x = 1.f;
    inline float rcs_y = 1.f;
  }

  namespace triggerbot {
    inline bool enabled = false;
    inline int key = VK_XBUTTON1;
    inline int hitchance = 100;
    inline float fov = 1.5f;
    inline int delay_ms = 50;
    inline bool head_only = false;
  }

  namespace misc {
    inline bool bhop = false;
    inline bool autostrafe = false;
    inline bool fov_changer = false;
    inline float fov_value = 90.f;
    inline bool viewmodel = false;
    inline float vm_x = 0.f, vm_y = 0.f, vm_z = 0.f, vm_fov = 68.f;
  }
}
```

---

### KROK 8 — `world/loop/misc.h`

Funkcje pomocnicze uruchamiane co tick w read-thread:

**`misc::tick(localPawn, shotsFired)`:**

1. **Bhop** (`globals::misc::bhop`):
   - Czytaj `m_fFlags` z localPawn
   - Gdy bit `FL_ONGROUND` (1) jest ustawiony i Space jest wciśnięty:
     `SendInput(SPACE_DOWN); SendInput(SPACE_UP);`

2. **Autostrafe** (`globals::misc::autostrafe`):
   - Gdy gracz jest w powietrzu (`!FL_ONGROUND`):
   - Czytaj ruch myszy X przez `GetCursorPos` delta
   - Jeśli mysz w prawo → `SendInput(D_DOWN + D_UP)`
   - Jeśli mysz w lewo → `SendInput(A_DOWN + A_UP)`

3. **FOV changer** (`globals::misc::fov_changer`):
   - WPM na `CameraServices::m_iFOV` lokalnego gracza z wartością `fov_value`

4. **Viewmodel** (`globals::misc::viewmodel`):
   - WPM na offsety: `m_flViewmodelOffsetX/Y/Z`, `m_flViewmodelFOV`

---

### KROK 9 — `world/loop/aimbot.h`

#### `aimbot::tick(frame)`

1. Sprawdź czy klawisz aimbota jest wciśnięty (`GetAsyncKeyState`)
2. Dla każdego `CS2Player` z `frame.players`:
   - Filtruj: valid, alive, nie lokalny, (team_check), (only_visible)
   - Wybierz kość docelową (head/neck/chest/pelvis/nearest do crosshaira)
   - Oblicz `cs2_w2s` pozycji kości → pozycja na ekranie
   - Oblicz delta do środka ekranu (crosshair)
   - Oblicz FOV od crosshaira do celu (Euclidean distance w px)
   - Zapamiętaj gracza z najniższym FOV w zasięgu `globals::aimbot::fov`
3. Jeśli znaleziono cel:
   - `delta /= smooth`
   - `viewAngles.pitch += delta.y`
   - `viewAngles.yaw += delta.x`
   - WPM na `dwViewAngles`
4. Rysuj okrąg FOV na ImGui DrawList (opcjonalnie z uwzględnieniem punch)

#### `aimbot::rcs_tick(frame)`

1. Odczytaj `m_aimPunchCache` (CUtlVector, ostatni wpis)
2. Jeśli `shotsFired == 1`: zapamiętaj bazowy kąt widoku
3. Jeśli `shotsFired > 1`:
   - `view.pitch -= (punch.x - oldPunch.x) * 2 * rcs_x`
   - `view.yaw -= (punch.y - oldPunch.y) * 2 * rcs_y`
   - WPM na `dwViewAngles`
4. Jeśli `shotsFired == 0`: resetuj stan

#### `aimbot::triggerbot_tick(frame)`

1. Sprawdź czy klawisz triggerbot jest wciśnięty
2. Dla każdego gracza: sprawdź czy kość (head lub dowolna przy `head_only=false`) jest
   w zasięgu `trigger_fov` od środka ekranu (crosshair po uwzględnieniu punch)
3. Jeśli tak:
   - Losuj `mt19937` czy wylosowane < `hitchance`%
   - Odczekaj `delay_ms` milisekund
   - `SendInput(MOUSEEVENTF_LEFTDOWN); SendInput(MOUSEEVENTF_LEFTUP);`

---

### KROK 10 — `world/loop/visual.h`

#### Struktury

```cpp
struct FrameState {
  float viewMatrix[16];
  CS2Player players[64];
  uintptr_t localPawn;
  int shotsFired;
  Vector2 punchAngles;
  // debug snapshot
};

std::mutex g_frameMtx;
FrameState g_frame;
```

#### `cs2_read_thread()`

Pętla co ~8ms (`Sleep(8)`):
1. `mem::read` viewMatrix (16 floatów od `dwViewMatrix`)
2. `mem::read` localPawn (`dwLocalPlayerPawn`)
3. `cs2_read_players(players, localPos)`
4. Odczytaj `shotsFired`, `punchAngles`
5. `lock(g_frameMtx)` → zamień `g_frame` → `unlock`
6. `misc::tick(localPawn, shotsFired)`

#### `cs2_w2s(worldPos, viewMatrix) -> Vector2`

Projekcja World-to-Screen:
```
clip.x = dot(worldPos, col0) + viewMatrix[12]
clip.y = dot(worldPos, col1) + viewMatrix[13]
clip.w = dot(worldPos, col3) + viewMatrix[15]
if (clip.w < 0.001) return false
screen.x = (W/2) + (W/2) * clip.x / clip.w
screen.y = (H/2) - (H/2) * clip.y / clip.w
```

#### `g_boneConnections[16]`

Definicja 16 par kości dla rysowania szkieletu:
- kręgosłup: pelvis→chest→neck→head
- prawe ramię: neck→rshoulder→relbow→rwrist
- lewe ramię: neck→lshoulder→lelbow→lwrist
- prawa noga: pelvis→rhip→rknee→rankle
- lewa noga: pelvis→lhip→lknee→lankle

#### `renderLoop(ImDrawList* draw, FrameState frame)`

Dla każdego gracza w `frame.players` (valid, alive, team filter):
1. **W2S** stóp i głowy → oblicz rozmiar boxa
2. **Box 2D**: `draw->AddRect(...)` kolor zależny od team
3. **Healthbar** po lewej: prostokąt od pełnej wysokości do `HP/100`, kolor `lerp(red, green, HP/100)`
4. **Etykiety** nad boxem (górna): imię, HP, armor, SteamID64 (zależnie od ustawień)
5. **Dystans** pod boxem
6. **Snapline**: `draw->AddLine(screenCenter_bottom, playerFeet, color)`
7. **Szkielet**: dla każdego `g_boneConnections[i]` → W2S obu kości → `draw->AddLine`

---

### KROK 11 — `framework/overlay/menu/menu.h`

ImGui menu w systemie czterech tabów:

#### Tab ESP
- Checkbox: ESP enabled, Box, Healthbar, Name, Armor, Distance, Snapline, SteamID, Skeleton
- ColorEdit4: kolor wrogów, kolor teammatów
- Checkbox: Team check
- SliderFloat: Max distance (0–2000)

#### Tab Aimbot
- Checkbox: Aimbot enabled
- `keybind_button("Key", &globals::aimbot::key)` — przechwytuje dowolny klawisz myszy/klawiatury
- SliderFloat: FOV (1–180), Smooth (1–20)
- Combo: Target bone (Head / Neck / Chest / Pelvis / Nearest)
- Checkbox: Team check, Only visible
- SliderFloat: RCS X (0–2), RCS Y (0–2)

#### Tab Trigger
- Checkbox: Triggerbot enabled
- `keybind_button("Key", &globals::triggerbot::key)`
- SliderInt: Hitchance (1–100)
- SliderFloat: FOV (0.5–10)
- SliderInt: Delay ms (0–500)
- Checkbox: Head only

#### Tab Misc
- Checkbox: Bhop, Autostrafe
- Checkbox + SliderFloat: FOV changer (10–170)
- Checkbox + SliderFloat x4: Viewmodel (X/Y/Z: -10–10, FOV: 54–90)
- Checkbox: VSync
- Checkbox: Debug overlay

**`keybind_button` — implementacja:**
- Gdy nieaktywny: wyświetla `GetKeyName(key)`, po kliknięciu wchodzi w tryb nasłuchu
- Przez ~200ms debounce ignoruje aktualne wciśnięcie
- Skanuje `VK_LBUTTON`–`VK_XBUTTON2` i wszystkie klawisze 0x08–0xFE
- Pierwszy wciśnięty klawisz = nowy binding, wyjście z trybu nasłuchu

---

### KROK 12 — `framework/overlay/overlay.h`

#### Tworzenie okna

1. Zarejestruj klasę okna Win32:
   - Nazwa klasy: dynamiczna, generowana z `GetCurrentProcessId()` + `GetTickCount()` (brak plaintext w binarce)
   - Procedura: standardowy `WndProc` z przekazaniem do ImGui
2. Utwórz okno:
   ```
   WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE
   rozmiar: GetSystemMetrics(SM_CXSCREEN) x GetSystemMetrics(SM_CYSCREEN)
   tytuł: skCrypt("ukryty string")
   ```
3. `DwmExtendFrameIntoClientArea(hwnd, {-1,-1,-1,-1})` — pełna przezroczystość szkła

#### Inicjalizacja DirectX 11

```
D3D11CreateDeviceAndSwapChain(
  nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
  featureLevels, DXGI_SWAP_CHAIN_DESC{format=DXGI_FORMAT_R8G8B8A8_UNORM, buffering=2, windowed=TRUE}
)
```
Stwórz RenderTargetView z back buffera.

#### Inicjalizacja Dear ImGui

```cpp
ImGui::CreateContext();
ImGui_ImplWin32_Init(hwnd);
ImGui_ImplDX11_Init(device, context);
// Załaduj czcionkę: Arial, 16pt
io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", 16.f);
```

#### Pętla główna

```cpp
while (running) {
  // Obsługa komunikatów Win32
  while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
    TranslateMessage(&msg); DispatchMessage(&msg);
    if (msg.message == WM_QUIT) running = false;
  }

  // INSERT = toggle menu
  if (GetAsyncKeyState(VK_INSERT) & 1) {
    menuVisible = !menuVisible;
    // Toggle WS_EX_TRANSPARENT (gdy menu widoczne: usuń, gdy nie: dodaj)
    LONG ex = GetWindowLong(hwnd, GWL_EXSTYLE);
    if (menuVisible) ex &= ~WS_EX_TRANSPARENT;
    else             ex |=  WS_EX_TRANSPARENT;
    SetWindowLong(hwnd, GWL_EXSTYLE, ex);
  }

  // END = exit
  if (GetAsyncKeyState(VK_END)) running = false;

  // Render klatki
  ImGui_ImplDX11_NewFrame();
  ImGui_ImplWin32_NewFrame();
  ImGui::NewFrame();

  // Pobierz snapshot stanu
  FrameState frame;
  { std::lock_guard<std::mutex> lock(g_frameMtx); frame = g_frame; }

  // Pobierz ImGui background DrawList i renderuj ESP
  renderLoop(ImGui::GetBackgroundDrawList(), frame);
  // Aimbot / RCS / Triggerbot
  aimbot::tick(frame);
  aimbot::rcs_tick(frame);
  aimbot::triggerbot_tick(frame);

  // Menu
  if (menuVisible) menu::menu();

  ImGui::Render();
  float clear[4] = {0,0,0,0};
  context->ClearRenderTargetView(rtv, clear);
  ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
  swapChain->Present(globals::settings::vsync ? 1 : 0, 0);
}
```

#### Wywołania WinAPI przez lazy_importer

Wszystkie wrażliwe wywołania WinAPI owijaj przez `LI(func)(args)`:
```cpp
LI(CreateWindowExW)(...);
LI(SetWindowLong)(...);
LI(DwmExtendFrameIntoClientArea)(...);
```

---

### KROK 13 — `source/main.cpp`

```cpp
int main() {
  // Czekaj aż cs2.exe będzie uruchomione
  while (!mem::attach()) {
    Sleep(1000);
  }

  // Uruchom read-thread
  std::thread readThread(cs2_read_thread);
  readThread.detach();

  // Uruchom overlay (blokuje do zamknięcia)
  ov::ovSetup();

  // Sprzątanie
  CloseHandle(slime::h_process);
  return 0;
}
```

---

## Podsumowanie architektury runtime

```
[Read Thread, co ~8ms]
  ReadProcessMemory(cs2.exe)
    → ViewMatrix, LocalPawn, Players[64], Bones, ShotsFired, Punch
    → FrameState (chronione mutexem)
    → misc::tick() — bhop/FOV/viewmodel przez WPM

[Render Thread — główny, pętla overlay]
  FrameState snapshot (mutex lock/unlock)
    → aimbot::tick()         — smooth aim, WPM na ViewAngles
    → aimbot::rcs_tick()     — kompensacja recoilu, WPM na ViewAngles
    → aimbot::triggerbot_tick() — SendInput LMB
    → renderLoop()           — ESP na ImGui DrawList
    → menu::menu()           — ImGui okno ustawień
    → ImGui::Render()
    → DX11 Present()
```

---

## Konfiguracja projektu MSVC (bo7.vcxproj)

- Platform: x64, Configuration: Release
- Character Set: Unicode
- C++ Standard: `stdcpplatest`
- Optimization: O2 (maksymalna prędkość)
- Linker: `d3d11.lib;dxgi.lib;dwmapi.lib;%(AdditionalDependencies)`
- Subsystem: Console (lub Windows)
- Runtime Library: MT (statyczny, brak zależności od MSVCRT DLL)

---

## Głęboka analiza — jak działają offsety i odczyt pamięci

### Baza `client.dll`

Wszystkie offsety (`dwEntityList`, `dwLocalPlayerPawn` itd.) są **relatywne do bazy `client.dll`** załadowanej w pamięci `cs2.exe`.

```cpp
slime::base = mem::get_module_base(pid, L"client.dll");
// np. slime::base = 0x7FF600000000

// Żeby dostać EntitySystem:
uintptr_t entitySystem = mem::read<uintptr_t>(slime::base + 0x254FE70);
// czytasz 8 bajtów (wskaźnik) → dostajesz adres struktury EntitySystem
```

---

### EntitySystem — chunk-based list

CS2 nie trzyma graczy w zwykłej tablicy. Lista encji to **tablica chunków (bloków po 512 elementów)**.

```cpp
uintptr_t cs2_get_entity(uintptr_t entitySystem, int index) {
    // chunk = który blok (index / 512)
    uintptr_t list_entry = mem::read<uintptr_t>(
        entitySystem + 0x10 + (index >> 9) * 0x8
    );
    // slot = pozycja w bloku (index % 512)
    return mem::read<uintptr_t>(list_entry + (index & 0x1FF) * 0x70);
}
```

Wizualnie:
```
entitySystem + 0x10:
  [0x00] -> ptr do chunk 0  (sloty 0-511)
  [0x08] -> ptr do chunk 1  (sloty 512-1023)
  ...

chunk 0:
  [0x000] -> ptr do encji slot 0
  [0x070] -> ptr do encji slot 1   (co 0x70 = 112 bajtów)
  [0x0E0] -> ptr do encji slot 2
  ...
```

Dla gracza o indeksie `5`:
- `5 >> 9` = 0 → chunk 0
- `5 & 0x1FF` = 5 → slot 5
- `entitySystem + 0x10 + 0*8` → odczyt → `chunk_ptr`
- `chunk_ptr + 5 * 0x70` → odczyt → `controller_ptr`

---

### Controller → Pawn (dwa osobne obiekty)

W CS2 każdy gracz ma **dwa** obiekty:
- **Controller** (`CCSPlayerController`) — dane logiczne: imię, SteamID, team
- **Pawn** (`C_CSPlayerPawn`) — dane fizyczne: pozycja, HP, kości, kąty

Połączone przez **handle** (nie zwykły wskaźnik):

```cpp
uintptr_t ctrl = cs2_get_entity(entitySystem, i);  // controller, indeks 1-64

uint32_t pawnHandle = mem::read<uint32_t>(ctrl + 0x914);  // m_hPlayerPawn
// handle to NIE adres! dolne 15 bitów = indeks w entity list
int pawnIdx = pawnHandle & 0x7FFF;

uintptr_t pawn = cs2_get_entity(entitySystem, pawnIdx);  // ta sama funkcja, inny indeks
```

---

### Odczyt danych z Pawna

```cpp
int     health    = mem::read<int>    (pawn + 0x34C);  // m_iHealth
uint8_t lifeState = mem::read<uint8_t>(pawn + 0x354);  // 0 = alive
int     team      = mem::read<int>    (pawn + 0x3E7);  // 2=CT, 3=T

// Pozycja — przez CGameSceneNode (dodatkowy wskaźnik!)
uintptr_t sceneNode = mem::read<uintptr_t>(pawn + 0x330);  // m_pGameSceneNode (deref)
Vector3   origin    = mem::read<Vector3>  (sceneNode + 0xC8); // m_vecAbsOrigin
```

---

### Łańcuch do kości — krok po kroku

Kości wymagają przejścia przez 3 poziomy. Kluczowa różnica:
- **deref** = czytasz 8 bajtów i dostajesz NOWY adres
- **inline** = tylko dodajesz offset, NIE czytasz wskaźnika

```
pawn + 0x30       → DEREF  → CBodyComponentSkeletonInstance*
      + 0x80               → INLINE (bez deref)
      + 0x140              → INLINE (bez deref)
      + 0x80       → DEREF → float* boneArray
```

W kodzie:
```cpp
uintptr_t bodyComp = mem::read<uintptr_t>(pawn + 0x30);      // deref
uintptr_t boneArr  = mem::read<uintptr_t>(
    bodyComp + 0x80 + 0x140 + 0x80                            // inline sumowane = +0x240
);                                                            // deref na końcu

// Każda kość to CTransform = 32 bajty (x,y,z,w + kwaternion)
// Kość nr 7 (HEAD):
CTransform ct = mem::read<CTransform>(boneArr + 7 * 32);
Vector3 headPos = { ct.x, ct.y, ct.z };
```

Indeksy kości:
```
0 = pelvis   5 = spine2 (chest)
6 = spine3 (neck)   7 = HEAD
```

---

### Ściągawka — pełny łańcuch

```
client.dll base
  + dwEntityList (0x254FE70)
    → DEREF → EntitySystem
      + 0x10 + (idx>>9)*8
        → DEREF → Chunk
          + (idx&0x1FF)*0x70
            → DEREF → Controller
              + 0x914 (m_hPlayerPawn) → handle & 0x7FFF = pawnIdx
              + 0x6F4 (m_iszPlayerName) → name
              + 0x780 (m_steamID) → steamID64

            (pawnIdx przez entity list) → Pawn
              + 0x34C → HP
              + 0x354 → lifeState
              + 0x3E7 → team
              + 0x330 → DEREF → SceneNode
                          + 0xC8 → origin (Vector3)
              + 0x30  → DEREF → BodyComp
                          + 0x240 (inline 0x80+0x140+0x80)
                            → DEREF → boneArray
                              + boneIdx * 32 → CTransform { x,y,z }
```

---

### Najczęstszy błąd

Mylenie **inline** z **deref**:
- `pawn + 0x330` → czytasz 8 bajtów → nowy adres (deref)
- `bodyComp + 0x80 + 0x140 + 0x80` → tylko arytmetyka na adresie, potem **jedno** `mem::read` na końcu

Jeśli kości nie działają: najpierw sprawdź czy `boneArr` jest poprawnym adresem (`valid_address`), potem zwaliduj wynik przez zDiff (`headPos.z - origin.z` powinno być między 30 a 100 jednostek).
