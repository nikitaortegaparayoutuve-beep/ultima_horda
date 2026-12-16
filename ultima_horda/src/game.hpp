#pragma once

#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

constexpr float VW = 960.f;
constexpr float VH = 540.f;
constexpr float PI = 3.14159265358979323846f;
constexpr int CHUNK = 480;
constexpr float PLAYER_SPEED = 100.f;
constexpr float PLAYER_RADIUS = 13.f;
constexpr int MAG_SIZE = 25;
constexpr float RELOAD_TIME = 3.f;
constexpr float FIRE_INTERVAL = 0.10f;
constexpr float MG_DURATION = 10.f;
constexpr int MAX_ALIVE = 50;

enum class ZType { Normal = 0, Speedster = 1, Tank = 2 };
enum class State { Menu, Settings, Playing, Paused, GameOver };
enum class Sfx {
    Shot, Hit, Bite, Hurt, Death, Pickup, Reload, Empty, Wave, Click, Zombie, Count
};

inline float vlen(const sf::Vector2f& v) { return std::sqrt(v.x * v.x + v.y * v.y); }
inline float vdist(const sf::Vector2f& a, const sf::Vector2f& b) { return vlen(a - b); }
inline sf::Vector2f vnorm(const sf::Vector2f& v) {
    float l = vlen(v);
    return l > 0.0001f ? v / l : sf::Vector2f{0.f, 0.f};
}
inline float vdot(const sf::Vector2f& a, const sf::Vector2f& b) { return a.x * b.x + a.y * b.y; }
inline sf::Vector2f vrot(const sf::Vector2f& v, float deg) {
    float r = deg * PI / 180.f;
    float c = std::cos(r), s = std::sin(r);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}
inline float angleDeg(const sf::Vector2f& v) { return std::atan2(v.y, v.x) * 180.f / PI; }

inline uint64_t mix64(uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}
inline uint64_t chunkKey(int cx, int cy) {
    return (uint64_t(static_cast<uint32_t>(cx)) << 32) | uint64_t(static_cast<uint32_t>(cy));
}

struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed = 0x9E3779B97F4A7C15ULL) : s(seed ? seed : 0x123456789ULL) {}
    uint64_t next() {
        s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
        return s * 2685821657736338717ULL;
    }
    float f() { return float((next() >> 40) & 0xFFFFFF) / 16777216.f; }
    float range(float a, float b) { return a + (b - a) * f(); }
    int i(int a, int b) { return a + int(f() * float(b - a + 1)); }
    bool chance(float p) { return f() < p; }
    sf::Vector2f unit() {
        float a = range(0.f, 2.f * PI);
        return {std::cos(a), std::sin(a)};
    }
};

struct Barrier {
    sf::FloatRect rect;   // AABB de colision
    bool vertical = false;
};

struct Tree {
    sf::Vector2f pos;
    float scale = 1.f;
    int variant = 0;
    bool flip = false;
    float phase = 0.f;
};

struct Medkit {
    sf::Vector2f pos;
    int index = 0;
};

struct WeaponPickup {
    sf::Vector2f pos;
    int index = 0;
};

struct Decal {
    sf::Vector2f pos;
    int type = 0;
    float scale = 1.f;
    float rot = 0.f;
};

struct Chunk {
    int cx = 0, cy = 0;
    std::vector<Barrier> barriers;
    std::vector<Tree> trees;
    std::vector<Medkit> medkits;
    std::vector<WeaponPickup> weapons;
    std::vector<Decal> decals;
};

struct Player {
    sf::Vector2f pos{0.f, 0.f};
    float hp = 100.f;
    int mag = MAG_SIZE;
    float reload = 0.f;
    float fireCd = 0.f;
    float mgTime = 0.f;
    float aimAngle = 0.f;
    sf::Vector2f aimDir{1.f, 0.f};
    float walkPhase = 0.f;
    float recoil = 0.f;
    float muzzle = 0.f;
};

struct Zombie {
    ZType type = ZType::Normal;
    sf::Vector2f pos;
    float hp = 100.f, maxHp = 100.f;
    float speed = 50.f;
    float damage = 10.f;
    float biteInterval = 1.f;
    int bites = 1;
    float radius = 16.f;
    float scale = 0.62f;
    int points = 10;
    sf::Color tint{255, 255, 255};
    float biteCd = 0.f;
    float growlCd = 0.f;
    int burstLeft = 0;
    float burstTimer = 0.f;
    float attackAnim = 0.f;
    float hurtFlash = 0.f;
    bool dying = false;
    float deathTime = 0.f;
    float animTime = 0.f;
    float seed = 0.f;
    bool remove = false;
};

struct Particle {
    sf::Vector2f pos, vel;
    float life = 0.f, maxLife = 1.f, size = 2.f;
    sf::Color color;
    int kind = 0; // 0 blood, 1 spark, 2 dust, 3 shell, 4 smoke
};

struct Tracer {
    sf::Vector2f a, b;
    float life = 0.f, maxLife = 0.05f;
};

struct FloatText {
    sf::Vector2f pos;
    std::string text;
    float life = 0.f, maxLife = 1.f;
    sf::Color color;
};

struct Splat {
    sf::Vector2f pos;
    float radius = 8.f;
    float life = 0.f, maxLife = 12.f;
};

struct Config {
    int musicVol = 70;
    int sfxVol = 70;
    int brightness = 100;
    int resMode = 0;
    int best = 0;
};

struct SaveData {
    bool valid = false;
    uint32_t seed = 1;
    int score = 0;
    int wave = 1;
    float time = 0.f;
    float px = 0.f, py = 0.f;
    float hp = 100.f;
    int mag = MAG_SIZE;
    float reload = 0.f;
    float mgTime = 0.f;
    std::vector<std::tuple<int, int, int>> collected;
    std::vector<std::tuple<int, int, int>> collectedWeapons;
};

struct Assets {
    sf::Font font;
    std::array<std::vector<sf::Texture>, 6> zframes;
    std::vector<sf::Texture> trees;
    sf::Texture barricade;
    sf::Texture ground;
    sf::Texture vignette;
    sf::Texture light;
    std::array<sf::SoundBuffer, static_cast<size_t>(Sfx::Count)> sfx;
    sf::Music music;
    bool musicOk = false;
    bool fontOk = false;
    bool zOk = false;
};

// ---- disposicion de UI (coordenadas virtuales 960x540) ----
inline sf::FloatRect menuBtnRect(int i) { return {{330.f, 250.f + 46.f * float(i)}, {300.f, 36.f}}; }
inline sf::FloatRect pauseBtnRect(int i) { return {{360.f, 268.f + 42.f * float(i)}, {240.f, 34.f}}; }
inline sf::FloatRect overBtnRect(int i) { return {{360.f, 380.f + 42.f * float(i)}, {240.f, 34.f}}; }
inline sf::FloatRect settingsBackRect() { return {{380.f, 345.f}, {200.f, 34.f}}; }
inline sf::FloatRect sliderRect(int i) { return {{430.f, 194.f + 50.f * float(i)}, {220.f, 14.f}}; }

std::filesystem::path baseDir();

class Game {
public:
    Game(sf::RenderWindow& window, bool autotest);
    int run();

private:
    // ---- ciclo ----
    bool init();
    void pollEvents();
    void update(float dt);
    void render();

    // ---- recursos / persistencia ----
    void loadAssets();
    void buildTextures();
    void loadConfig();
    void saveConfig();
    bool readSave(SaveData& out);
    void writeSave();
    void deleteSave();
    void applyAudio();
    void playSound(Sfx id, float pitch = 1.f, float gain = 1.f);
    void playZombieGrowl(float dist);

    // ---- flujo ----
    void startNewGame();
    void continueGame();
    void endGame();
    void exitToMenu();
    void notice(const std::string& text, sf::Color color, float dur);
    void toggleResolution();
    void toggleFullscreen();

    // ---- entrada ----
    void onKey(sf::Keyboard::Key key);
    void onMousePress(sf::Vector2i pixel);
    void onMouseRelease();
    void updateHover();
    sf::Vector2f toVirtual(sf::Vector2i pixel) const;
    void activateMenu(int index);
    void activatePause(int index);
    void activateOver(int index);
    void activateSettings(int index);
    void applyWindowMode();

    // ---- actualizacion ----
    void updatePlaying(float dt);
    void updatePlayer(float dt);
    void updateShooting(float dt);
    void shoot();
    void startReload();
    void updateZombies(float dt);
    void updateWaves(float dt);
    void startWave(int n);
    void spawnOne();
    void updateEffects(float dt);
    void updateMedkits();
    void updateWeaponPickups();
    void updateChunks();
    Chunk generateChunk(int cx, int cy) const;
    void resolveBarriers(sf::Vector2f& pos, float radius) const;
    void addZombie(ZType type, sf::Vector2f pos);
    void damagePlayer(float dmg);
    void killZombie(Zombie& z);
    Zombie* nearestZombie(bool includeDying);

    // ---- dibujo ----
    void drawMenuBackground(sf::RenderTarget& target);
    void drawMenu(sf::RenderTarget& target);
    void drawSettings(sf::RenderTarget& target);
    void drawPause(sf::RenderTarget& target);
    void drawGameOver(sf::RenderTarget& target);
    void drawWorld(sf::RenderTarget& target);
    void drawHUD(sf::RenderTarget& target);
    void drawCrosshair(sf::RenderTarget& target);
    void drawPlayerCharacter(sf::RenderTarget& target);
    void drawZombieSprite(sf::RenderTarget& target, const Zombie& z);
    void drawGround(sf::RenderTarget& target);
    void drawVignette(sf::RenderTarget& target);

    // ---- datos ----
    sf::RenderWindow& win;
    Assets A;
    sf::RenderTexture rt;
    bool rtReady = false;
    bool test = false;
    State state = State::Menu;
    State settingsReturn = State::Menu;
    Config cfg;
    SaveData lastSave;

    sf::Vector2f mouseV{480.f, 270.f};
    sf::Vector2f hoverMouse{-9999.f, -9999.f};
    State hoverState = State::Menu;
    float time = 0.f;
    float dt = 0.f;

    Player player;
    uint32_t worldSeed = 1;
    int score = 0;
    int waveNo = 0;
    float runTime = 0.f;
    sf::Vector2f cam{0.f, 0.f};
    float shake = 0.f;
    float hurtFlash = 0.f;

    std::unordered_map<uint64_t, Chunk> chunks;
    int chunkWinCx0 = 0, chunkWinCx1 = 0, chunkWinCy0 = 0, chunkWinCy1 = 0;
    bool chunkWinValid = false;
    std::set<std::tuple<int, int, int>> collected;
    std::set<std::tuple<int, int, int>> collectedWeapons;
    std::vector<Zombie> zombies;
    std::vector<Particle> particles;
    std::vector<Tracer> tracers;
    std::vector<FloatText> floaters;
    std::vector<Splat> splats;
    std::deque<sf::Sound> sounds;
    std::deque<sf::Sound> growls;
    Rng rng{0xC0FFEE1234ULL};

    bool waveActive = false;
    bool waveCleared = false;
    float intermission = 3.f;
    int pendingSpawn = 0;
    std::vector<ZType> spawnQueue;
    float spawnTimer = 0.f;

    std::string banner;
    float bannerT = 0.f;
    float bannerMax = 1.f;
    sf::Color bannerCol{220, 200, 180};

    int menuSel = 0;
    int pauseSel = 0;
    int overSel = 0;
    int setSel = 0;
    int dragSlider = -1;
    float inputBlock = 0.f;
    float saveTimer = 6.f;
    float gameOverT = 0.f;
    bool windowFocus = true;
    bool fullscreen = false;
};
