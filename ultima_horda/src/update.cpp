#include "game.hpp"

namespace {

float rayCircle(const sf::Vector2f& o, const sf::Vector2f& d,
                const sf::Vector2f& c, float r) {
    sf::Vector2f oc = c - o;
    float tca = vdot(oc, d);
    if (tca < 0.f) return -1.f;
    float d2 = vdot(oc, oc) - tca * tca;
    float r2 = r * r;
    if (d2 > r2) return -1.f;
    float thc = std::sqrt(r2 - d2);
    float t = tca - thc;
    if (t < 0.f) t = tca + thc;
    return t > 0.f ? t : -1.f;
}

bool zombieOnScreen(const Zombie& z, const sf::Vector2f& cam) {
    float halfW = 80.f * z.scale;
    float top = z.pos.y - 149.f * z.scale;
    float bottom = z.pos.y + 11.f * z.scale;
    return z.pos.x + halfW >= cam.x && z.pos.x - halfW <= cam.x + VW &&
           bottom >= cam.y && top <= cam.y + VH;
}

float rayRect(const sf::Vector2f& o, const sf::Vector2f& d, const sf::FloatRect& rect) {
    float tmin = 0.f, tmax = 1e9f;
    float ox[2] = {o.x, o.y};
    float dx[2] = {d.x, d.y};
    float mn[2] = {rect.position.x, rect.position.y};
    float mx[2] = {rect.position.x + rect.size.x, rect.position.y + rect.size.y};
    for (int i = 0; i < 2; ++i) {
        if (std::abs(dx[i]) < 1e-7f) {
            if (ox[i] < mn[i] || ox[i] > mx[i]) return -1.f;
        } else {
            float t1 = (mn[i] - ox[i]) / dx[i];
            float t2 = (mx[i] - ox[i]) / dx[i];
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return -1.f;
        }
    }
    return tmin > 0.f ? tmin : -1.f;
}

} // namespace

void Game::update(float d) {
    if (state == State::Playing) {
        updatePlaying(d);
    } else if (state == State::GameOver) {
        gameOverT += d;
        updateEffects(d);
        hurtFlash = std::max(0.f, hurtFlash - d);
    } else if (state == State::Settings) {
        if (dragSlider >= 0 && sf::Mouse::isButtonPressed(sf::Mouse::Button::Left)) {
            sf::FloatRect r = sliderRect(dragSlider);
            float t = std::clamp((mouseV.x - r.position.x) / r.size.x, 0.f, 1.f);
            if (dragSlider == 0) {
                cfg.musicVol = int(t * 100.f + 0.5f);
                applyAudio();
            } else if (dragSlider == 1) {
                cfg.sfxVol = int(t * 100.f + 0.5f);
            } else {
                cfg.brightness = int(t * 100.f + 0.5f);
            }
        }
    }
}

void Game::updatePlaying(float d) {
    runTime += d;

    if (test) {
        Zombie* z = nearestZombie(false);
        if (z) {
            sf::Vector2f body = z->pos - sf::Vector2f(0.f, 44.f * z->scale);
            mouseV = body - cam;
            mouseV.x = std::clamp(mouseV.x, 0.f, VW);
            mouseV.y = std::clamp(mouseV.y, 0.f, VH);
        } else {
            mouseV = {VW * 0.5f, VH * 0.35f};
        }
    }

    updateChunks();
    updatePlayer(d);
    updateShooting(d);
    if (state == State::Playing) updateZombies(d);
    if (state == State::Playing) updateWaves(d);
    if (state == State::Playing) updateMedkits();
    if (state == State::Playing) updateWeaponPickups();
    updateEffects(d);

    sf::Vector2f target = player.pos - sf::Vector2f(VW * 0.5f, VH * 0.5f);
    float k = std::min(1.f, d * 9.f);
    cam += (target - cam) * k;

    inputBlock = std::max(0.f, inputBlock - d);
    hurtFlash = std::max(0.f, hurtFlash - d);
    bannerT = std::max(0.f, bannerT - d);
    shake = std::max(0.f, shake - d * 20.f);

    if (!test) {
        saveTimer -= d;
        if (saveTimer <= 0.f && state == State::Playing) writeSave();
    }
}

void Game::updatePlayer(float d) {
    sf::Vector2f aimWorld = cam + mouseV;
    sf::Vector2f to = aimWorld - player.pos;
    float dist = vlen(to);
    if (dist > 1.f) {
        player.aimDir = to / dist;
        player.aimAngle = angleDeg(player.aimDir);
    }

    bool moving = false;
    sf::Vector2f mv{0.f, 0.f};
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W) ||
        sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up)) mv.y -= 1.f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S) ||
        sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down)) mv.y += 1.f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A) ||
        sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left)) mv.x -= 1.f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D) ||
        sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) mv.x += 1.f;
    if (test) mv = {std::sin(time * 0.7f), std::cos(time * 0.9f)};

    if (vlen(mv) > 0.01f) {
        player.pos += vnorm(mv) * PLAYER_SPEED * d;
        player.walkPhase += d * 10.f;
        moving = true;
    }
    if (!moving) player.walkPhase += d * 2.f;
    resolveBarriers(player.pos, PLAYER_RADIUS);

    player.recoil = std::max(0.f, player.recoil - d * 8.f);
    player.muzzle = std::max(0.f, player.muzzle - d * 22.f);
}

void Game::updateShooting(float d) {
    player.fireCd = std::max(0.f, player.fireCd - d);

    if (player.mgTime > 0.f) {
        player.mgTime -= d;
        if (player.mgTime <= 0.f) {
            player.mgTime = 0.f;
            // Al volver a la AK-47, si estaba recargando queda totalmente cargada.
            if (player.reload > 0.f || player.mag <= 0) {
                player.reload = 0.f;
                player.mag = MAG_SIZE;
            }
        }
    }

    bool held = test || (sf::Mouse::isButtonPressed(sf::Mouse::Button::Left) && inputBlock <= 0.f);

    if (player.mgTime > 0.f) {
        if (held && player.fireCd <= 0.f) shoot();
        return;
    }

    if (player.reload > 0.f) {
        player.reload -= d;
        if (player.reload <= 0.f) {
            player.reload = 0.f;
            player.mag = MAG_SIZE;
            playSound(Sfx::Reload, 1.05f, 0.7f);
        }
        return;
    }

    if (!held || player.fireCd > 0.f) return;

    if (player.mag <= 0) {
        startReload();
        return;
    }
    shoot();
}

void Game::shoot() {
    bool mg = player.mgTime > 0.f;
    sf::Vector2f dir = vnorm(player.aimDir);
    if (vlen(dir) < 0.5f) dir = {1.f, 0.f};
    sf::Vector2f origin = player.pos;

    float bestT = 900.f;
    Zombie* target = nullptr;
    for (auto& z : zombies) {
        if (z.dying) continue;
        sf::Vector2f center = z.pos - sf::Vector2f(0.f, 44.f * z.scale);
        float radius = std::max(12.f, 25.f * z.scale);
        float t = rayCircle(origin, dir, center, radius);
        if (t > 0.f && t < bestT) {
            bestT = t;
            target = &z;
        }
    }

    float wallT = 1e9f;
    for (const auto& [key, chunk] : chunks) {
        (void)key;
        for (const auto& b : chunk.barriers) {
            float t = rayRect(origin, dir, b.rect);
            if (t > 0.f && t < wallT) wallT = t;
        }
    }

    sf::Vector2f end = origin + dir * 900.f;
    if (target && bestT < wallT) {
        end = origin + dir * bestT;
        target->hp -= 10.f;
        target->hurtFlash = 0.12f;
        sf::Vector2f hitPos = end;
        for (int i = 0; i < 6; ++i) {
            particles.push_back({{hitPos}, rng.unit() * rng.range(30.f, 140.f),
                                 rng.range(0.25f, 0.5f), 0.5f, rng.range(1.2f, 3.2f),
                                 sf::Color(120, 14, 18), 0});
            particles.back().pos += rng.unit() * rng.range(0.f, 8.f);
        }
        playSound(Sfx::Hit, rng.range(0.9f, 1.15f), 0.45f);
        if (target->hp <= 0.f) killZombie(*target);
    } else if (wallT < 899.f) {
        end = origin + dir * wallT;
        for (int i = 0; i < 5; ++i) {
            particles.push_back({end, rng.unit() * rng.range(20.f, 90.f),
                                 rng.range(0.15f, 0.35f), 0.35f, rng.range(1.f, 2.4f),
                                 sf::Color(180, 160, 110), 1});
        }
    }

    sf::Vector2f muzzle = origin + vrot({24.f, 4.f}, player.aimAngle);
    tracers.push_back({muzzle, end, 0.05f, 0.05f});
    player.muzzle = 1.f;
    player.recoil = 1.f;
    player.fireCd = FIRE_INTERVAL;
    player.walkPhase += 0.4f;
    shake = std::max(shake, 2.2f);
    if (mg)
        playSound(Sfx::Shot, rng.range(0.8f, 0.95f), 0.75f);
    else
        playSound(Sfx::Shot, rng.range(0.9f, 1.1f), 0.75f);

    sf::Vector2f perp = vrot(dir, 90.f);
    particles.push_back({player.pos + vrot({18.f, 6.f}, player.aimAngle),
                         perp * rng.range(40.f, 90.f) + dir * rng.range(10.f, 40.f),
                         0.8f, 0.8f, 2.f, sf::Color(190, 150, 70), 3});

    if (!mg) {
        --player.mag;
        if (player.mag <= 0) startReload();
    }
}

void Game::startReload() {
    if (player.mgTime > 0.f) return;
    if (player.reload > 0.f || player.mag >= MAG_SIZE) return;
    player.reload = RELOAD_TIME;
    playSound(Sfx::Reload, 0.8f, 0.6f);
}

void Game::updateZombies(float d) {
    for (auto& z : zombies) {
        if (z.dying) {
            z.deathTime += d;
            if (z.deathTime > 6.5f) z.remove = true;
            continue;
        }

        z.animTime += d;
        z.hurtFlash = std::max(0.f, z.hurtFlash - d);
        z.attackAnim = std::max(0.f, z.attackAnim - d);
        z.biteCd = std::max(0.f, z.biteCd - d);

        if (zombieOnScreen(z, cam)) {
            z.growlCd -= d;
            if (z.growlCd <= 0.f) {
                playZombieGrowl(vdist(z.pos, player.pos));
                z.growlCd = rng.range(4.f, 8.f);
            }
        }

        float dPlayer = vdist(z.pos, player.pos);
        if (dPlayer > 1700.f) {
            z.remove = true;
            continue;
        }

        sf::Vector2f dir = vnorm(player.pos - z.pos);
        sf::Vector2f sep{0.f, 0.f};
        for (const auto& o : zombies) {
            if (&o == &z || o.dying) continue;
            sf::Vector2f diff = z.pos - o.pos;
            float od2 = vdot(diff, diff);
            if (od2 > 0.0001f && od2 < 2304.f) {
                float od = std::sqrt(od2);
                sep += vnorm(diff) * (1.f - od / 48.f);
            }
        }
        sf::Vector2f perp{-dir.y, dir.x};
        sf::Vector2f move = vnorm(dir + sep * 1.1f + perp * (std::sin(time * 2.f + z.seed) * 0.10f));
        z.pos += move * z.speed * d;
        resolveBarriers(z.pos, z.radius * 0.7f);

        bool inRange = vdist(z.pos, player.pos) < z.radius + PLAYER_RADIUS + 8.f;
        if (inRange && z.biteCd <= 0.f && z.burstLeft == 0) {
            z.burstLeft = z.bites;
            z.burstTimer = 0.f;
            z.biteCd = z.biteInterval;
            z.attackAnim = 0.45f;
            playSound(Sfx::Bite, rng.range(0.75f, 1.05f), 0.32f);
        }
        if (z.burstLeft > 0) {
            z.burstTimer -= d;
            if (z.burstTimer <= 0.f) {
                if (inRange && state == State::Playing) damagePlayer(z.damage);
                --z.burstLeft;
                z.burstTimer = 0.16f;
                z.attackAnim = 0.45f;
                if (state != State::Playing) break;
            }
        }
    }

    zombies.erase(std::remove_if(zombies.begin(), zombies.end(),
                                 [](const Zombie& z) { return z.remove; }),
                  zombies.end());
}

void Game::updateWaves(float d) {
    if (!waveActive) {
        intermission -= d;
        if (intermission <= 0.f) startWave(waveNo + 1);
        return;
    }

    if (pendingSpawn > 0) {
        spawnTimer -= d;
        int alive = int(std::count_if(zombies.begin(), zombies.end(),
                                      [](const Zombie& z) { return !z.dying; }));
        if (spawnTimer <= 0.f && alive < MAX_ALIVE) {
            spawnOne();
            spawnTimer = std::max(0.16f, 0.55f - float(waveNo) * 0.02f);
        }
    }

    int alive = int(std::count_if(zombies.begin(), zombies.end(),
                                  [](const Zombie& z) { return !z.dying; }));
    if (pendingSpawn == 0 && alive == 0) {
        waveActive = false;
        waveCleared = true;
        intermission = 4.5f;
        notice("HORDA " + std::to_string(waveNo) + " SUPERADA",
               sf::Color(150, 210, 150), 2.5f);
        playSound(Sfx::Wave, 0.75f, 0.55f);
        saveTimer = std::min(saveTimer, 0.3f);
    }
}

void Game::startWave(int n) {
    waveNo = std::max(1, n);
    waveActive = true;
    waveCleared = false;
    pendingSpawn = 0;
    spawnTimer = 0.35f;
    spawnQueue.clear();

    int total = std::min(MAX_ALIVE, 7 + (waveNo - 1) * 3);
    float pTank = waveNo >= 3 ? std::min(0.22f, 0.06f + 0.012f * float(waveNo)) : 0.f;
    float pFast = waveNo >= 2 ? std::min(0.38f, 0.15f + 0.015f * float(waveNo)) : 0.f;

    for (int i = 0; i < total; ++i) {
        float roll = rng.f();
        ZType t = ZType::Normal;
        if (roll < pTank) t = ZType::Tank;
        else if (roll < pTank + pFast) t = ZType::Speedster;
        spawnQueue.push_back(t);
    }
    pendingSpawn = int(spawnQueue.size());
    notice("HORDA " + std::to_string(waveNo), sf::Color(220, 100, 85), 2.4f);
    playSound(Sfx::Wave, 1.f, 0.7f);
}

void Game::spawnOne() {
    if (spawnQueue.empty()) return;
    ZType t = spawnQueue.back();
    spawnQueue.pop_back();
    --pendingSpawn;

    sf::Vector2f pos = player.pos;
    for (int attempt = 0; attempt < 10; ++attempt) {
        float ang = rng.range(0.f, 2.f * PI);
        float rad = rng.range(620.f, 820.f);
        pos = player.pos + sf::Vector2f(std::cos(ang), std::sin(ang)) * rad;
        bool blocked = false;
        for (const auto& [key, chunk] : chunks) {
            (void)key;
            for (const auto& b : chunk.barriers) {
                sf::FloatRect grown = b.rect;
                grown.position -= sf::Vector2f(20.f, 20.f);
                grown.size += sf::Vector2f(40.f, 40.f);
                if (grown.contains(pos)) { blocked = true; break; }
            }
            if (blocked) break;
        }
        if (!blocked) break;
    }
    addZombie(t, pos);

    for (int i = 0; i < 5; ++i) {
        particles.push_back({pos + sf::Vector2f(0.f, -6.f),
                             rng.unit() * rng.range(10.f, 45.f),
                             rng.range(0.3f, 0.6f), 0.6f, rng.range(1.5f, 3.5f),
                             sf::Color(70, 66, 58, 180), 2});
    }
}

void Game::addZombie(ZType type, sf::Vector2f pos) {
    Zombie z;
    z.type = type;
    z.pos = pos;
    z.seed = rng.range(0.f, 100.f);
    z.animTime = rng.range(0.f, 1.f);
    z.biteCd = 0.35f;
    z.growlCd = rng.range(1.5f, 5.f);
    switch (type) {
    case ZType::Normal:
        z.hp = z.maxHp = 100.f;
        z.speed = 50.f;
        z.damage = 10.f;
        z.biteInterval = 1.f;
        z.bites = 1;
        z.radius = 18.f;
        z.scale = 0.62f;
        z.points = 10;
        z.tint = sf::Color(245, 245, 245);
        break;
    case ZType::Speedster:
        z.hp = z.maxHp = 50.f;
        z.speed = 150.f;
        z.damage = 5.f;
        z.biteInterval = 2.f;
        z.bites = 3;
        z.radius = 14.f;
        z.scale = 0.52f;
        z.points = 20;
        z.tint = sf::Color(175, 255, 190);
        break;
    case ZType::Tank:
        z.hp = z.maxHp = 200.f;
        z.speed = 25.f;
        z.damage = 50.f;
        z.biteInterval = 3.f;
        z.bites = 1;
        z.radius = 30.f;
        z.scale = 1.05f;
        z.points = 50;
        z.tint = sf::Color(235, 175, 165);
        break;
    }
    zombies.push_back(z);
}

void Game::updateEffects(float d) {
    for (auto& p : particles) {
        p.life -= d;
        p.pos += p.vel * d;
        if (p.kind == 3) {
            p.vel.y += 260.f * d;
            p.vel.x *= 0.985f;
        } else if (p.kind == 0) {
            p.vel *= (1.f - std::min(1.f, 3.5f * d));
        } else {
            p.vel *= (1.f - std::min(1.f, 2.2f * d));
        }
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(),
                                   [](const Particle& p) { return p.life <= 0.f; }),
                    particles.end());

    for (auto& t : tracers) t.life -= d;
    tracers.erase(std::remove_if(tracers.begin(), tracers.end(),
                                 [](const Tracer& t) { return t.life <= 0.f; }),
                  tracers.end());

    for (auto& f : floaters) {
        f.life -= d;
        f.pos.y -= 22.f * d;
    }
    floaters.erase(std::remove_if(floaters.begin(), floaters.end(),
                                  [](const FloatText& f) { return f.life <= 0.f; }),
                   floaters.end());

    for (auto& s : splats) s.life -= d;
    splats.erase(std::remove_if(splats.begin(), splats.end(),
                                [](const Splat& s) { return s.life <= 0.f; }),
                 splats.end());
}

void Game::updateMedkits() {
    if (player.hp >= 200.f) return;
    for (auto& [key, chunk] : chunks) {
        for (const auto& mk : chunk.medkits) {
            if (collected.count({chunk.cx, chunk.cy, mk.index})) continue;
            if (vdist(player.pos, mk.pos) < 30.f) {
                collected.insert({chunk.cx, chunk.cy, mk.index});
                float healed = std::min(50.f, 200.f - player.hp);
                player.hp = std::min(200.f, player.hp + 50.f);
                floaters.push_back({mk.pos, "+" + std::to_string(int(healed)) + " VIDA",
                                    1.4f, 1.4f, sf::Color(120, 240, 140)});
                for (int i = 0; i < 10; ++i) {
                    particles.push_back({mk.pos, rng.unit() * rng.range(20.f, 80.f),
                                         0.5f, 0.5f, rng.range(1.5f, 3.f),
                                         sf::Color(120, 220, 140), 1});
                }
                playSound(Sfx::Pickup, 1.f, 0.6f);
                saveTimer = std::min(saveTimer, 1.2f);
            }
        }
    }
}

void Game::updateWeaponPickups() {
    for (auto& [key, chunk] : chunks) {
        for (const auto& wp : chunk.weapons) {
            if (collectedWeapons.count({chunk.cx, chunk.cy, wp.index})) continue;
            if (vdist(player.pos, wp.pos) < 30.f) {
                collectedWeapons.insert({chunk.cx, chunk.cy, wp.index});
                player.mgTime = MG_DURATION;
                floaters.push_back({wp.pos, "AMETRALLADORA 10s",
                                    1.4f, 1.4f, sf::Color(245, 200, 95)});
                for (int i = 0; i < 12; ++i) {
                    particles.push_back({wp.pos, rng.unit() * rng.range(20.f, 85.f),
                                         0.5f, 0.5f, rng.range(1.4f, 3.f),
                                         sf::Color(235, 190, 85), 1});
                }
                playSound(Sfx::Pickup, 1.15f, 0.65f);
                saveTimer = std::min(saveTimer, 1.2f);
            }
        }
    }
}

void Game::updateChunks() {
    int cx0 = int(std::floor((player.pos.x - VW * 0.5f) / CHUNK)) - 1;
    int cx1 = int(std::floor((player.pos.x + VW * 0.5f) / CHUNK)) + 1;
    int cy0 = int(std::floor((player.pos.y - VH * 0.5f) / CHUNK)) - 1;
    int cy1 = int(std::floor((player.pos.y + VH * 0.5f) / CHUNK)) + 1;

    if (chunkWinValid && cx0 == chunkWinCx0 && cx1 == chunkWinCx1 &&
        cy0 == chunkWinCy0 && cy1 == chunkWinCy1)
        return;

    std::set<uint64_t> keep;
    for (int cy = cy0; cy <= cy1; ++cy) {
        for (int cx = cx0; cx <= cx1; ++cx) {
            uint64_t key = chunkKey(cx, cy);
            keep.insert(key);
            if (!chunks.count(key)) chunks.emplace(key, generateChunk(cx, cy));
        }
    }

    std::vector<uint64_t> drop;
    for (const auto& [key, chunk] : chunks) {
        (void)chunk;
        if (!keep.count(key)) drop.push_back(key);
    }
    for (uint64_t key : drop) chunks.erase(key);
    chunkWinCx0 = cx0; chunkWinCx1 = cx1; chunkWinCy0 = cy0; chunkWinCy1 = cy1;
    chunkWinValid = true;
}

Chunk Game::generateChunk(int cx, int cy) const {
    Chunk c;
    c.cx = cx;
    c.cy = cy;
    uint64_t s = mix64(uint64_t(worldSeed) ^
                       (uint64_t(static_cast<uint32_t>(cx)) * 0x9E3779B97F4A7C15ULL) ^
                       (uint64_t(static_cast<uint32_t>(cy)) * 0xC2B2AE3D27D4EB4FULL));
    Rng r(s);
    sf::Vector2f origin{float(cx * CHUNK), float(cy * CHUNK)};

    int trees = r.i(3, 6);
    for (int i = 0; i < trees; ++i) {
        Tree t;
        t.pos = origin + sf::Vector2f(r.range(22.f, CHUNK - 22.f),
                                      r.range(30.f, CHUNK - 22.f));
        t.scale = r.range(0.75f, 1.4f);
        t.variant = 0;
        t.flip = r.chance(0.5f);
        t.phase = r.range(0.f, 6.28f);
        c.trees.push_back(t);
    }

    int nb = 1 + (r.chance(0.45f) ? 1 : 0);
    for (int i = 0; i < nb; ++i) {
        for (int attempt = 0; attempt < 12; ++attempt) {
            bool vertical = r.chance(0.42f);
            sf::Vector2f size = vertical ? sf::Vector2f(34.f, 112.f) : sf::Vector2f(112.f, 34.f);
            sf::Vector2f center = origin + sf::Vector2f(r.range(60.f, CHUNK - 60.f),
                                                        r.range(60.f, CHUNK - 60.f));
            if (vlen(center) < 150.f) continue;
            sf::FloatRect rect(center - size * 0.5f, size);

            bool overlap = false;
            for (const auto& b : c.barriers) {
                sf::FloatRect grown = b.rect;
                grown.position -= sf::Vector2f(22.f, 22.f);
                grown.size += sf::Vector2f(44.f, 44.f);
                if (grown.findIntersection(rect)) { overlap = true; break; }
            }
            if (overlap) continue;
            for (const auto& t : c.trees) {
                if (vdist(t.pos, center) < 55.f) { overlap = true; break; }
            }
            if (overlap) continue;

            c.barriers.push_back({rect, vertical});
            break;
        }
    }

    if (r.chance(0.40f)) {
        for (int attempt = 0; attempt < 14; ++attempt) {
            sf::Vector2f p = origin + sf::Vector2f(r.range(46.f, CHUNK - 46.f),
                                                   r.range(46.f, CHUNK - 46.f));
            bool bad = false;
            for (const auto& b : c.barriers) {
                sf::FloatRect grown = b.rect;
                grown.position -= sf::Vector2f(24.f, 24.f);
                grown.size += sf::Vector2f(48.f, 48.f);
                if (grown.contains(p)) { bad = true; break; }
            }
            if (!bad) {
                for (const auto& t : c.trees)
                    if (vdist(t.pos, p) < 34.f) { bad = true; break; }
            }
            if (bad) continue;
            c.medkits.push_back({p, 0});
            break;
        }
    }

    if (r.chance(0.20f)) {
        for (int attempt = 0; attempt < 14; ++attempt) {
            sf::Vector2f p = origin + sf::Vector2f(r.range(46.f, CHUNK - 46.f),
                                                   r.range(46.f, CHUNK - 46.f));
            bool bad = false;
            for (const auto& b : c.barriers) {
                sf::FloatRect grown = b.rect;
                grown.position -= sf::Vector2f(24.f, 24.f);
                grown.size += sf::Vector2f(48.f, 48.f);
                if (grown.contains(p)) { bad = true; break; }
            }
            if (!bad) {
                for (const auto& t : c.trees)
                    if (vdist(t.pos, p) < 34.f) { bad = true; break; }
            }
            if (!bad) {
                for (const auto& mk : c.medkits)
                    if (vdist(mk.pos, p) < 70.f) { bad = true; break; }
            }
            if (bad) continue;
            c.weapons.push_back({p, 0});
            break;
        }
    }

    int decals = r.i(5, 9);
    for (int i = 0; i < decals; ++i) {
        Decal dc;
        dc.pos = origin + sf::Vector2f(r.range(12.f, CHUNK - 12.f),
                                       r.range(12.f, CHUNK - 12.f));
        dc.type = r.i(0, 2);
        dc.scale = r.range(0.7f, 1.4f);
        dc.rot = r.range(0.f, 360.f);
        c.decals.push_back(dc);
    }
    return c;
}

void Game::resolveBarriers(sf::Vector2f& pos, float radius) const {
    for (const auto& [key, chunk] : chunks) {
        (void)key;
        for (const auto& b : chunk.barriers) {
            const sf::FloatRect& r = b.rect;
            if (pos.x + radius < r.position.x || pos.x - radius > r.position.x + r.size.x ||
                pos.y + radius < r.position.y || pos.y - radius > r.position.y + r.size.y)
                continue;
            sf::Vector2f closest{std::clamp(pos.x, r.position.x, r.position.x + r.size.x),
                                 std::clamp(pos.y, r.position.y, r.position.y + r.size.y)};
            sf::Vector2f delta = pos - closest;
            float d2 = vdot(delta, delta);
            if (d2 >= radius * radius) continue;
            if (d2 > 1e-6f) {
                pos = closest + vnorm(delta) * radius;
            } else {
                float left = pos.x - r.position.x;
                float right = r.position.x + r.size.x - pos.x;
                float top = pos.y - r.position.y;
                float bottom = r.position.y + r.size.y - pos.y;
                float m = std::min({left, right, top, bottom});
                if (m == left) pos.x = r.position.x - radius;
                else if (m == right) pos.x = r.position.x + r.size.x + radius;
                else if (m == top) pos.y = r.position.y - radius;
                else pos.y = r.position.y + r.size.y + radius;
            }
        }
    }
}

void Game::damagePlayer(float dmg) {
    if (state != State::Playing || player.hp <= 0.f) return;
    player.hp -= dmg;
    hurtFlash = std::min(1.f, hurtFlash + 0.55f);
    shake = std::max(shake, 4.f + std::min(8.f, dmg * 0.12f));
    playSound(Sfx::Hurt, rng.range(0.85f, 1.1f), 0.55f);

    for (int i = 0; i < 7; ++i) {
        particles.push_back({player.pos - sf::Vector2f(0.f, 10.f),
                             rng.unit() * rng.range(25.f, 110.f),
                             rng.range(0.25f, 0.55f), 0.55f, rng.range(1.f, 2.8f),
                             sf::Color(140, 18, 22), 0});
    }
    splats.push_back({player.pos + rng.unit() * rng.range(4.f, 16.f),
                      rng.range(6.f, 13.f), 8.f, 8.f});

    if (player.hp <= 0.f) {
        player.hp = 0.f;
        endGame();
    }
}

void Game::killZombie(Zombie& z) {
    if (z.dying) return;
    z.dying = true;
    z.deathTime = 0.f;
    z.burstLeft = 0;
    z.attackAnim = 0.f;
    score += z.points;
    if (score > cfg.best) cfg.best = score;

    floaters.push_back({z.pos - sf::Vector2f(0.f, 45.f * z.scale),
                        "+" + std::to_string(z.points) + " PTS",
                        0.9f, 0.9f, sf::Color(240, 205, 120)});

    for (int i = 0; i < 14; ++i) {
        particles.push_back({z.pos - sf::Vector2f(0.f, 26.f * z.scale),
                             rng.unit() * rng.range(30.f, 160.f),
                             rng.range(0.35f, 0.75f), 0.75f, rng.range(1.2f, 3.8f),
                             sf::Color(105, 12, 16), 0});
    }
    splats.push_back({z.pos + sf::Vector2f(0.f, 2.f), rng.range(9.f, 18.f), 10.f, 10.f});
    playSound(Sfx::Death, rng.range(0.8f, 1.05f), 0.5f);
}

Zombie* Game::nearestZombie(bool includeDying) {
    Zombie* best = nullptr;
    float bestD = 1e9f;
    for (auto& z : zombies) {
        if (z.dying && !includeDying) continue;
        float d = vdist(z.pos, player.pos);
        if (d < bestD) {
            bestD = d;
            best = &z;
        }
    }
    return best;
}
