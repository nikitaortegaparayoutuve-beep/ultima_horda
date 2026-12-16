#include "game.hpp"

#include <unistd.h>
#include <cstdio>

std::filesystem::path baseDir() {
    static std::filesystem::path cached;
    static bool done = false;
    if (!done) {
        char buf[4096];
        ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            cached = std::filesystem::path(buf).parent_path();
        } else {
            cached = std::filesystem::current_path();
        }
        done = true;
    }
    return cached;
}

namespace {

sf::Vector2u nativeSize() {
    sf::Vector2u s = sf::VideoMode::getDesktopMode().size;
    if (s.x < 640 || s.y < 360) s = {1280u, 720u};
    return s;
}

sf::Vector2u commonSize() {
    sf::Vector2u n = nativeSize();
    static const sf::Vector2u list[] = {
        {2560u, 1440u}, {1920u, 1080u}, {1600u, 900u}, {1440u, 900u},
        {1366u, 768u}, {1280u, 720u}, {1024u, 600u}
    };
    for (const auto& s : list) {
        if (s.x < n.x && s.y <= n.y) return s;
    }
    return {960u, 540u};
}

sf::Vector2u targetWindowSize(int resMode) {
    sf::Vector2u n = nativeSize();
    sf::Vector2u c = commonSize();
    sf::Vector2u s = resMode == 1 ? c : n;
    if (s.x > n.x) s.x = n.x;
    if (s.y > n.y) s.y = n.y;
    return s;
}

} // namespace

Game::Game(sf::RenderWindow& window, bool autotest) : win(window), test(autotest) {}

bool Game::init() {
    loadConfig();
    if (cfg.resMode == 1) applyWindowMode();

    loadAssets();
    buildTextures();

    rtReady = rt.resize({static_cast<unsigned>(VW), static_cast<unsigned>(VH)});
    if (rtReady) {
        rt.setSmooth(false);
        rt.setView(sf::View(sf::FloatRect({0.f, 0.f}, {VW, VH})));
    }
    win.setFramerateLimit(60);
    win.setMouseCursorVisible(true);

    lastSave.valid = readSave(lastSave);
    menuSel = lastSave.valid ? 0 : 1;

    if (!test) {
        applyAudio();
        if (A.musicOk) {
            A.music.setLooping(true);
            A.music.play();
        }
    } else {
        A.music.setVolume(0.f);
    }
    state = State::Menu;
    return rtReady;
}

int Game::run() {
    if (!init()) {
        std::cerr << "No se pudo iniciar el juego (RenderTexture).\n";
        return 1;
    }
    if (test) {
        startNewGame();
        A.music.pause();
    }

    sf::Clock clock;
    int testFrames = 0;
    int overFrames = 0;
    while (win.isOpen()) {
        float raw = clock.restart().asSeconds();
        float d = test ? (1.f / 60.f) : std::min(raw, 0.05f);
        dt = d;
        time += d;

        pollEvents();
        update(d);
        render();

        if (test) {
            ++testFrames;
            if (state == State::GameOver) ++overFrames;
            if (testFrames > 1800 || overFrames > 90) break;
        }
    }

    if (!test) {
        if (state == State::Playing || state == State::Paused) writeSave();
        saveConfig();
    } else {
        std::cout << "AUTOTEST frames=" << testFrames << " score=" << score
                  << " wave=" << waveNo << " hp=" << player.hp
                  << " zombies=" << zombies.size() << " state=" << int(state) << "\n";
    }
    return 0;
}

void Game::pollEvents() {
    while (const std::optional event = win.pollEvent()) {
        if (event->is<sf::Event::Closed>()) {
            if (!test && (state == State::Playing || state == State::Paused)) writeSave();
            if (!test) saveConfig();
            win.close();
            return;
        }
        if (const auto* r = event->getIf<sf::Event::Resized>()) {
            (void)r;
        }
        if (const auto* k = event->getIf<sf::Event::KeyPressed>()) {
            onKey(k->code);
        }
        if (const auto* m = event->getIf<sf::Event::MouseButtonPressed>()) {
            if (m->button == sf::Mouse::Button::Left) onMousePress(m->position);
        }
        if (const auto* m = event->getIf<sf::Event::MouseButtonReleased>()) {
            if (m->button == sf::Mouse::Button::Left) onMouseRelease();
        }
        if (event->is<sf::Event::FocusLost>()) {
            windowFocus = false;
            if (state == State::Playing) {
                state = State::Paused;
                pauseSel = 0;
                win.setMouseCursorVisible(true);
                if (!test) writeSave();
            }
        }
        if (event->is<sf::Event::FocusGained>()) windowFocus = true;
    }

    if (!test) {
        mouseV = toVirtual(sf::Mouse::getPosition(win));
        if (mouseV != hoverMouse || state != hoverState) {
            hoverMouse = mouseV;
            hoverState = state;
            updateHover();
        }
    }
}

sf::Vector2f Game::toVirtual(sf::Vector2i pixel) const {
    sf::Vector2u ws = win.getSize();
    if (ws.x == 0 || ws.y == 0) return {VW * 0.5f, VH * 0.5f};
    float sx = float(ws.x) / VW;
    float sy = float(ws.y) / VH;
    float s = std::min(sx, sy);
    float offx = (float(ws.x) - VW * s) * 0.5f;
    float offy = (float(ws.y) - VH * s) * 0.5f;
    sf::Vector2f v{(float(pixel.x) - offx) / s, (float(pixel.y) - offy) / s};
    v.x = std::clamp(v.x, 0.f, VW);
    v.y = std::clamp(v.y, 0.f, VH);
    return v;
}

void Game::updateHover() {
    if (state == State::Menu) {
        for (int i = 0; i < 4; ++i) {
            if (i == 0 && !lastSave.valid) continue;
            if (menuBtnRect(i).contains(mouseV)) menuSel = i;
        }
    } else if (state == State::Paused) {
        for (int i = 0; i < 3; ++i)
            if (pauseBtnRect(i).contains(mouseV)) pauseSel = i;
    } else if (state == State::GameOver && gameOverT > 0.6f) {
        for (int i = 0; i < 2; ++i)
            if (overBtnRect(i).contains(mouseV)) overSel = i;
    }
}

void Game::onKey(sf::Keyboard::Key key) {
    if (key == sf::Keyboard::Key::F10) {
        toggleResolution();
        return;
    }
    if (key == sf::Keyboard::Key::F11) {
        toggleFullscreen();
        return;
    }

    auto isUp = key == sf::Keyboard::Key::W || key == sf::Keyboard::Key::Up;
    auto isDown = key == sf::Keyboard::Key::S || key == sf::Keyboard::Key::Down;
    auto isLeft = key == sf::Keyboard::Key::A || key == sf::Keyboard::Key::Left;
    auto isRight = key == sf::Keyboard::Key::D || key == sf::Keyboard::Key::Right;
    auto isEnter = key == sf::Keyboard::Key::Enter || key == sf::Keyboard::Key::Space;

    if (state == State::Menu) {
        if (isUp || isDown) {
            int dir = isDown ? 1 : -1;
            for (int i = 0; i < 4; ++i) {
                menuSel = (menuSel + dir + 4) % 4;
                if (menuSel != 0 || lastSave.valid) break;
            }
            playSound(Sfx::Click, 1.4f, 0.25f);
        } else if (isEnter) {
            activateMenu(menuSel);
        } else if (key == sf::Keyboard::Key::Escape) {
            saveConfig();
            win.close();
        }
    } else if (state == State::Settings) {
        if (isUp || isDown) {
            setSel = (setSel + (isDown ? 1 : 3)) % 4;
            playSound(Sfx::Click, 1.4f, 0.2f);
        } else if (isLeft || isRight) {
            int delta = isRight ? 5 : -5;
            if (setSel == 0) {
                cfg.musicVol = std::clamp(cfg.musicVol + delta, 0, 100);
                applyAudio();
            } else if (setSel == 1) {
                cfg.sfxVol = std::clamp(cfg.sfxVol + delta, 0, 100);
            } else if (setSel == 2) {
                cfg.brightness = std::clamp(cfg.brightness + delta, 0, 100);
            }
            if (setSel <= 2) playSound(Sfx::Click, 1.1f, 0.2f);
        } else if (isEnter) {
            if (setSel == 3) activateSettings(3);
        } else if (key == sf::Keyboard::Key::Escape) {
            activateSettings(3);
        }
    } else if (state == State::Playing) {
        if (key == sf::Keyboard::Key::Escape) {
            state = State::Paused;
            pauseSel = 0;
            win.setMouseCursorVisible(true);
            if (!test) writeSave();
        } else if (key == sf::Keyboard::Key::R) {
            startReload();
        }
    } else if (state == State::Paused) {
        if (key == sf::Keyboard::Key::Escape) {
            state = State::Playing;
            win.setMouseCursorVisible(false);
            inputBlock = 0.25f;
        } else if (isUp || isDown) {
            pauseSel = (pauseSel + (isDown ? 1 : 2)) % 3;
            playSound(Sfx::Click, 1.4f, 0.2f);
        } else if (isEnter) {
            activatePause(pauseSel);
        }
    } else if (state == State::GameOver) {
        if (gameOverT < 0.6f) return;
        if (key == sf::Keyboard::Key::R) {
            startNewGame();
        } else if (isEnter) {
            activateOver(overSel);
        } else if (key == sf::Keyboard::Key::Escape) {
            exitToMenu();
        }
    }
}

void Game::onMousePress(sf::Vector2i pixel) {
    sf::Vector2f m = toVirtual(pixel);
    if (state == State::Menu) {
        for (int i = 0; i < 4; ++i) {
            if (i == 0 && !lastSave.valid) continue;
            if (menuBtnRect(i).contains(m)) {
                menuSel = i;
                activateMenu(i);
                return;
            }
        }
    } else if (state == State::Paused) {
        for (int i = 0; i < 3; ++i) {
            if (pauseBtnRect(i).contains(m)) {
                pauseSel = i;
                activatePause(i);
                return;
            }
        }
    } else if (state == State::GameOver && gameOverT > 0.6f) {
        for (int i = 0; i < 2; ++i) {
            if (overBtnRect(i).contains(m)) {
                overSel = i;
                activateOver(i);
                return;
            }
        }
    } else if (state == State::Settings) {
        for (int i = 0; i < 3; ++i) {
            if (sliderRect(i).contains(m)) {
                dragSlider = i;
                setSel = i;
                float t = std::clamp((m.x - sliderRect(i).position.x) / sliderRect(i).size.x, 0.f, 1.f);
                if (i == 0) {
                    cfg.musicVol = int(t * 100.f + 0.5f);
                    applyAudio();
                    playSound(Sfx::Click, 1.2f, 0.2f);
                } else if (i == 1) {
                    cfg.sfxVol = int(t * 100.f + 0.5f);
                    playSound(Sfx::Click, 1.2f, 0.2f);
                } else {
                    cfg.brightness = int(t * 100.f + 0.5f);
                }
                return;
            }
        }
        if (settingsBackRect().contains(m)) {
            setSel = 3;
            activateSettings(3);
        }
    }
}

void Game::onMouseRelease() { dragSlider = -1; }

void Game::activateMenu(int index) {
    if (index == 0) {
        if (lastSave.valid) {
            playSound(Sfx::Click);
            continueGame();
        } else {
            playSound(Sfx::Empty, 1.f, 0.4f);
        }
    } else if (index == 1) {
        playSound(Sfx::Click);
        startNewGame();
    } else if (index == 2) {
        playSound(Sfx::Click);
        settingsReturn = State::Menu;
        state = State::Settings;
        setSel = 0;
        dragSlider = -1;
        win.setMouseCursorVisible(true);
    } else if (index == 3) {
        saveConfig();
        win.close();
    }
}

void Game::activatePause(int index) {
    if (index == 0) {
        playSound(Sfx::Click);
        state = State::Playing;
        win.setMouseCursorVisible(false);
        inputBlock = 0.25f;
    } else if (index == 1) {
        playSound(Sfx::Click);
        settingsReturn = State::Paused;
        state = State::Settings;
        setSel = 0;
        dragSlider = -1;
    } else if (index == 2) {
        playSound(Sfx::Click);
        exitToMenu();
    }
}

void Game::activateOver(int index) {
    if (index == 0) {
        startNewGame();
    } else {
        exitToMenu();
    }
}

void Game::activateSettings(int index) {
    if (index == 3) {
        saveConfig();
        state = settingsReturn;
        dragSlider = -1;
        win.setMouseCursorVisible(true);
        if (state == State::Paused) {
            pauseSel = 0;
        } else {
            menuSel = lastSave.valid ? 0 : 1;
            updateHover();
        }
    }
}

void Game::toggleResolution() {
    cfg.resMode = cfg.resMode == 0 ? 1 : 0;
    applyWindowMode();
    saveConfig();
}

void Game::applyWindowMode() {
    if (fullscreen) return;
    sf::Vector2u size = targetWindowSize(cfg.resMode);
    sf::Vector2u desk = sf::VideoMode::getDesktopMode().size;
    win.setSize(size);
    win.setPosition({std::max(0, int(desk.x) / 2 - int(size.x) / 2),
                     std::max(0, int(desk.y) / 2 - int(size.y) / 2)});
    win.setFramerateLimit(60);
    win.setMouseCursorVisible(state != State::Playing);
}

void Game::toggleFullscreen() {
    fullscreen = !fullscreen;
    if (fullscreen) {
        win.create(sf::VideoMode::getDesktopMode(), "ULTIMA HORDA",
                   sf::Style::Default, sf::State::Fullscreen);
    } else {
        sf::Vector2u size = targetWindowSize(cfg.resMode);
        win.create(sf::VideoMode(size), "ULTIMA HORDA",
                   sf::Style::Default, sf::State::Windowed);
        sf::Vector2u desk = sf::VideoMode::getDesktopMode().size;
        win.setPosition({std::max(0, int(desk.x) / 2 - int(size.x) / 2),
                         std::max(0, int(desk.y) / 2 - int(size.y) / 2)});
    }
    win.setFramerateLimit(60);
    win.setMouseCursorVisible(state != State::Playing);
}

void Game::loadConfig() {
    std::ifstream f(baseDir() / "config.cfg");
    std::string line;
    int legacyVolume = -1;
    bool hasMusicVol = false, hasSfxVol = false;
    while (std::getline(f, line)) {
        auto p = line.find('=');
        if (p == std::string::npos) continue;
        std::string k = line.substr(0, p);
        int v = std::atoi(line.substr(p + 1).c_str());
        if (k == "volume") {
            legacyVolume = v;
        } else if (k == "musicvol") {
            cfg.musicVol = v;
            hasMusicVol = true;
        } else if (k == "sfxvol") {
            cfg.sfxVol = v;
            hasSfxVol = true;
        } else if (k == "brightness") {
            cfg.brightness = v;
        } else if (k == "resmode") {
            cfg.resMode = v;
        } else if (k == "best") {
            cfg.best = v;
        }
    }
    if (legacyVolume >= 0) {
        if (!hasMusicVol) cfg.musicVol = legacyVolume;
        if (!hasSfxVol) cfg.sfxVol = legacyVolume;
    }
    cfg.musicVol = std::clamp(cfg.musicVol, 0, 100);
    cfg.sfxVol = std::clamp(cfg.sfxVol, 0, 100);
    cfg.brightness = std::clamp(cfg.brightness, 0, 100);
    cfg.resMode = cfg.resMode == 1 ? 1 : 0;
    cfg.best = std::max(0, cfg.best);
}

void Game::saveConfig() {
    std::ofstream f(baseDir() / "config.cfg", std::ios::trunc);
    if (!f) return;
    f << "musicvol=" << cfg.musicVol << "\n"
      << "sfxvol=" << cfg.sfxVol << "\n"
      << "brightness=" << cfg.brightness << "\n"
      << "resmode=" << cfg.resMode << "\n"
      << "best=" << cfg.best << "\n";
}

void Game::applyAudio() {
    A.music.setVolume(float(cfg.musicVol));
}

void Game::playSound(Sfx id, float pitch, float gain) {
    if (cfg.sfxVol <= 0 || test) return;
    int idx = static_cast<int>(id);
    if (idx < 0 || idx >= static_cast<int>(Sfx::Count)) return;
    if (sounds.size() > 28) sounds.pop_front();
    sounds.emplace_back(A.sfx[size_t(idx)]);
    sf::Sound& s = sounds.back();
    s.setPitch(pitch);
    s.setVolume(std::clamp(gain * float(cfg.sfxVol), 0.f, 100.f));
    s.play();
}

void Game::playZombieGrowl(float dist) {
    if (cfg.sfxVol <= 0 || test) return;
    std::erase_if(growls, [](const sf::Sound& s) {
        return s.getStatus() != sf::SoundSource::Status::Playing;
    });
    if (growls.size() >= 3) return;
    growls.emplace_back(A.sfx[size_t(Sfx::Zombie)]);
    sf::Sound& s = growls.back();
    s.setPitch(rng.range(0.82f, 1.18f));
    float gain = std::clamp(0.9f - dist / 1000.f, 0.2f, 0.9f);
    s.setVolume(std::clamp(gain * float(cfg.sfxVol), 0.f, 100.f));
    s.play();
}

void Game::loadAssets() {
    fs::path base = baseDir();
    A.fontOk = A.font.openFromFile(base / "assets/fonts/PressStart2P-Regular.ttf");

    {
        fs::path p = base / "assets/sprites/terrain/ground_dirt.png";
        if (!A.ground.loadFromFile(p)) {
            std::cerr << "Falta textura: " << p << "\n";
        } else {
            A.ground.setRepeated(true);
            A.ground.setSmooth(false);
        }
    }

    {
        sf::Texture tex;
        fs::path p = base / "assets/sprites/trees/tree_dry.png";
        if (!tex.loadFromFile(p)) {
            std::cerr << "Falta sprite: " << p << "\n";
        } else {
            tex.setSmooth(false);
            A.trees.push_back(std::move(tex));
        }
    }

    static const char* names[6] = {"idle", "walk", "run", "attack", "hurt", "death"};
    static const int counts[6] = {4, 7, 7, 4, 3, 5};
    A.zOk = true;
    for (int a = 0; a < 6; ++a) {
        for (int i = 0; i < counts[a]; ++i) {
            sf::Texture tex;
            fs::path p = base / "assets/sprites/zombie" /
                         (std::string(names[a]) + "_" + std::to_string(i) + ".png");
            if (!tex.loadFromFile(p)) {
                std::cerr << "Falta sprite: " << p << "\n";
                A.zOk = false;
            }
            tex.setSmooth(false);
            A.zframes[size_t(a)].push_back(std::move(tex));
        }
    }

    static const char* snd[static_cast<int>(Sfx::Count)] = {
        "shot", "hit", "bite", "hurt", "death", "pickup", "reload", "empty", "wave", "click",
        "zombie"
    };
    for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) {
        fs::path p = base / "assets/sfx" / (std::string(snd[i]) + ".wav");
        if (!A.sfx[size_t(i)].loadFromFile(p)) std::cerr << "Falta sonido: " << p << "\n";
    }

    A.musicOk = A.music.openFromFile(base / "assets/controlled_chaos.mp3");
    if (!A.musicOk) std::cerr << "No se pudo abrir la musica.\n";
}

void Game::buildTextures() {
    Rng r(0xBADC0DEULL);

    // suelo (respaldo por si falta la textura de tierra)
    if (A.ground.getSize().x == 0) {
        sf::Image img(sf::Vector2u(128, 128), sf::Color(23, 25, 22));
        for (unsigned y = 0; y < 128; ++y) {
            for (unsigned x = 0; x < 128; ++x) {
                int n = int(r.range(-5.f, 5.f));
                int g = 23 + n;
                img.setPixel({x, y}, sf::Color(std::max(0, g - 2), std::max(0, g), std::max(0, g - 5)));
            }
        }
        for (int c = 0; c < 6; ++c) {
            float x = r.range(0.f, 127.f), y = r.range(0.f, 127.f);
            for (int s = 0; s < 18; ++s) {
                int ix = int(x) & 127, iy = int(y) & 127;
                img.setPixel({unsigned(ix), unsigned(iy)}, sf::Color(12, 13, 11));
                x += r.range(-1.f, 1.f);
                y += r.range(-0.4f, 1.f);
            }
        }
        (void)A.ground.loadFromImage(img);
        A.ground.setRepeated(true);
        A.ground.setSmooth(false);
    }

    // vignette
    {
        sf::Image img(sf::Vector2u(240, 135), sf::Color(0, 0, 0, 0));
        for (unsigned y = 0; y < 135; ++y) {
            for (unsigned x = 0; x < 240; ++x) {
                float nx = (float(x) / 119.5f) - 1.f;
                float ny = (float(y) / 66.5f) - 1.f;
                float rad = std::sqrt(nx * nx + ny * ny);
                float t = std::clamp((rad - 0.42f) / 0.62f, 0.f, 1.f);
                unsigned char a = static_cast<unsigned char>(t * t * 195.f);
                img.setPixel({x, y}, sf::Color(0, 0, 0, a));
            }
        }
        (void)A.vignette.loadFromImage(img);
        A.vignette.setSmooth(true);
    }

    // luz radial
    {
        sf::Image img(sf::Vector2u(128, 128), sf::Color(0, 0, 0, 0));
        for (unsigned y = 0; y < 128; ++y) {
            for (unsigned x = 0; x < 128; ++x) {
                float nx = (float(x) / 63.5f) - 1.f;
                float ny = (float(y) / 63.5f) - 1.f;
                float t = std::clamp(1.f - std::sqrt(nx * nx + ny * ny), 0.f, 1.f);
                unsigned char a = static_cast<unsigned char>(t * t * 52.f);
                img.setPixel({x, y}, sf::Color(210, 200, 170, a));
            }
        }
        (void)A.light.loadFromImage(img);
        A.light.setSmooth(true);
    }

    // barricada de sacos
    {
        sf::RenderTexture brt;
        (void)brt.resize({132u, 48u});
        brt.clear(sf::Color::Transparent);
        for (int row = 0; row < 3; ++row) {
            for (int i = 0; i < 4; ++i) {
                sf::CircleShape bag(11.f, 12);
                bag.setScale({1.3f, 0.62f});
                bag.setPosition({float(16 + i * 29 + (row % 2) * 14), float(32 - row * 10)});
                int shade = int(r.range(-8.f, 8.f));
                bag.setFillColor(sf::Color(84 + shade, 76 + shade, 56 + shade));
                bag.setOutlineColor(sf::Color(27, 23, 17));
                bag.setOutlineThickness(1.4f);
                brt.draw(bag);
            }
        }
        sf::RectangleShape stain({132.f, 48.f});
        stain.setFillColor(sf::Color(20, 16, 12, 40));
        brt.draw(stain);
        brt.display();
        sf::Image img = brt.getTexture().copyToImage();
        (void)A.barricade.loadFromImage(img);
        A.barricade.setSmooth(false);
    }
}

bool Game::readSave(SaveData& out) {
    std::ifstream f(baseDir() / "save.dat");
    if (!f) return false;
    std::unordered_map<std::string, std::string> kv;
    std::string line;
    while (std::getline(f, line)) {
        auto p = line.find(' ');
        if (p == std::string::npos) continue;
        kv[line.substr(0, p)] = line.substr(p + 1);
    }
    auto geti = [&](const char* k, int def) {
        auto it = kv.find(k);
        return it == kv.end() ? def : std::atoi(it->second.c_str());
    };
    auto getf = [&](const char* k, float def) {
        auto it = kv.find(k);
        return it == kv.end() ? def : float(std::atof(it->second.c_str()));
    };
    if (!kv.count("seed") || !kv.count("score") || !kv.count("wave") || !kv.count("px")) return false;

    SaveData d;
    d.seed = uint32_t(std::strtoul(kv["seed"].c_str(), nullptr, 10));
    d.score = std::max(0, geti("score", 0));
    d.wave = std::max(1, geti("wave", 1));
    d.time = std::max(0.f, getf("time", 0.f));
    d.px = getf("px", 0.f);
    d.py = getf("py", 0.f);
    d.hp = std::clamp(getf("hp", 100.f), 0.1f, 200.f);
    d.mag = std::clamp(geti("mag", MAG_SIZE), 0, MAG_SIZE);
    d.reload = std::clamp(getf("reload", 0.f), 0.f, RELOAD_TIME);
    d.mgTime = std::clamp(getf("mgtime", 0.f), 0.f, MG_DURATION);

    auto it = kv.find("medkits");
    if (it != kv.end() && !it->second.empty()) {
        std::stringstream ss(it->second);
        std::string token;
        while (std::getline(ss, token, ';')) {
            int cx = 0, cy = 0, idx = 0;
            if (std::sscanf(token.c_str(), "%d,%d,%d", &cx, &cy, &idx) == 3)
                d.collected.emplace_back(cx, cy, idx);
        }
    }
    auto wit = kv.find("weapons");
    if (wit != kv.end() && !wit->second.empty()) {
        std::stringstream ss(wit->second);
        std::string token;
        while (std::getline(ss, token, ';')) {
            int cx = 0, cy = 0, idx = 0;
            if (std::sscanf(token.c_str(), "%d,%d,%d", &cx, &cy, &idx) == 3)
                d.collectedWeapons.emplace_back(cx, cy, idx);
        }
    }
    d.valid = true;
    out = d;
    return true;
}

void Game::writeSave() {
    if (test || (state != State::Playing && state != State::Paused)) return;
    if (player.hp <= 0.f) return;

    std::ostringstream mk;
    bool first = true;
    for (const auto& t : collected) {
        if (!first) mk << ';';
        mk << std::get<0>(t) << ',' << std::get<1>(t) << ',' << std::get<2>(t);
        first = false;
    }
    std::ostringstream wg;
    first = true;
    for (const auto& t : collectedWeapons) {
        if (!first) wg << ';';
        wg << std::get<0>(t) << ',' << std::get<1>(t) << ',' << std::get<2>(t);
        first = false;
    }

    std::ofstream f(baseDir() / "save.dat", std::ios::trunc);
    if (!f) return;
    f << "version 2\n"
      << "seed " << worldSeed << "\n"
      << "score " << score << "\n"
      << "wave " << std::max(1, waveActive ? waveNo : waveNo + 1) << "\n"
      << "time " << runTime << "\n"
      << "px " << player.pos.x << "\n"
      << "py " << player.pos.y << "\n"
      << "hp " << player.hp << "\n"
      << "mag " << player.mag << "\n"
      << "reload " << player.reload << "\n"
      << "mgtime " << player.mgTime << "\n"
      << "medkits " << mk.str() << "\n"
      << "weapons " << wg.str() << "\n";

    SaveData d;
    d.valid = true;
    d.seed = worldSeed;
    d.score = score;
    d.wave = std::max(1, waveActive ? waveNo : waveNo + 1);
    d.time = runTime;
    d.px = player.pos.x;
    d.py = player.pos.y;
    d.hp = player.hp;
    d.mag = player.mag;
    d.reload = player.reload;
    d.mgTime = player.mgTime;
    for (const auto& t : collected) d.collected.push_back(t);
    for (const auto& t : collectedWeapons) d.collectedWeapons.push_back(t);
    lastSave = d;
    saveTimer = 6.f;
}

void Game::deleteSave() {
    std::error_code ec;
    fs::remove(baseDir() / "save.dat", ec);
    lastSave.valid = false;
}

void Game::notice(const std::string& text, sf::Color color, float dur) {
    banner = text;
    bannerCol = color;
    bannerT = dur;
    bannerMax = dur;
}

void Game::startNewGame() {
    std::random_device rd;
    worldSeed = uint32_t(rd());
    if (worldSeed == 0) worldSeed = 1;

    chunks.clear();
    collected.clear();
    collectedWeapons.clear();
    zombies.clear();
    particles.clear();
    tracers.clear();
    floaters.clear();
    splats.clear();
    sounds.clear();
    growls.clear();
    zombies.reserve(64);
    particles.reserve(512);
    spawnQueue.reserve(64);
    chunkWinValid = false;

    player = Player{};
    player.pos = {0.f, 0.f};
    player.hp = 100.f;
    player.mag = MAG_SIZE;
    score = 0;
    runTime = 0.f;
    waveNo = 0;
    waveActive = false;
    waveCleared = false;
    intermission = 3.f;
    pendingSpawn = 0;
    spawnQueue.clear();
    spawnTimer = 0.f;
    banner.clear();
    bannerT = 0.f;
    shake = 0.f;
    hurtFlash = 0.f;
    saveTimer = 0.5f;
    gameOverT = 0.f;
    overSel = 0;
    inputBlock = 0.15f;

    cam = player.pos - sf::Vector2f(VW * 0.5f, VH * 0.5f);
    state = State::Playing;
    win.setMouseCursorVisible(false);
    updateChunks();
    if (!test) writeSave();
    notice("SOBREVIVE", sf::Color(210, 190, 170), 2.2f);
}

void Game::continueGame() {
    SaveData d;
    if (!readSave(d)) {
        startNewGame();
        return;
    }
    worldSeed = d.seed;
    score = d.score;
    runTime = d.time;
    waveNo = std::max(0, d.wave - 1);
    chunks.clear();
    zombies.clear();
    particles.clear();
    tracers.clear();
    floaters.clear();
    splats.clear();
    sounds.clear();
    growls.clear();
    collected.clear();
    collectedWeapons.clear();
    zombies.reserve(64);
    particles.reserve(512);
    spawnQueue.reserve(64);
    chunkWinValid = false;
    for (const auto& t : d.collected) collected.insert(t);
    for (const auto& t : d.collectedWeapons) collectedWeapons.insert(t);

    player = Player{};
    player.pos = {d.px, d.py};
    player.hp = d.hp;
    player.mag = d.mag;
    player.reload = d.reload;
    player.mgTime = d.mgTime;
    waveActive = false;
    waveCleared = false;
    intermission = 3.f;
    pendingSpawn = 0;
    spawnQueue.clear();
    spawnTimer = 0.f;
    saveTimer = 6.f;
    gameOverT = 0.f;
    inputBlock = 0.2f;
    cam = player.pos - sf::Vector2f(VW * 0.5f, VH * 0.5f);
    state = State::Playing;
    win.setMouseCursorVisible(false);
    updateChunks();
    notice("PARTIDA CARGADA", sf::Color(200, 210, 190), 2.4f);
}

void Game::endGame() {
    player.hp = 0.f;
    state = State::GameOver;
    gameOverT = 0.f;
    overSel = 0;
    shake = std::max(shake, 12.f);
    hurtFlash = 0.6f;
    win.setMouseCursorVisible(true);
    cfg.best = std::max(cfg.best, score);
    saveConfig();
    deleteSave();
    playSound(Sfx::Death, 0.7f, 0.9f);
    notice("", sf::Color::White, 0.f);
}

void Game::exitToMenu() {
    if (state == State::Playing || state == State::Paused) writeSave();
    growls.clear();
    state = State::Menu;
    win.setMouseCursorVisible(true);
    menuSel = lastSave.valid ? 0 : 1;
    gameOverT = 0.f;
    applyAudio();
}
