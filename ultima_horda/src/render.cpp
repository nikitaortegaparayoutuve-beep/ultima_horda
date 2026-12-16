#include "game.hpp"

namespace {

void txt(sf::RenderTarget& t, const sf::Font& f, const std::string& s, unsigned size,
         sf::Color color, sf::Vector2f pos, int align = 0,
         sf::Color outline = sf::Color::Transparent, float outlineT = 0.f,
         float spacing = 1.f) {
    sf::Text tx(f, s, size);
    tx.setFillColor(color);
    tx.setLetterSpacing(spacing);
    if (outlineT > 0.f) {
        tx.setOutlineColor(outline);
        tx.setOutlineThickness(outlineT);
    }
    sf::FloatRect b = tx.getLocalBounds();
    if (align == 1) tx.setOrigin({b.position.x + b.size.x * 0.5f, b.position.y + b.size.y * 0.5f});
    else if (align == 2) tx.setOrigin({b.position.x + b.size.x, b.position.y + b.size.y * 0.5f});
    else tx.setOrigin({b.position.x, b.position.y + b.size.y * 0.5f});
    tx.setPosition({std::round(pos.x), std::round(pos.y)});
    t.draw(tx);
}

void panel(sf::RenderTarget& t, sf::FloatRect r, sf::Color fill, sf::Color border) {
    sf::RectangleShape bg(r.size);
    bg.setPosition(r.position);
    bg.setFillColor(fill);
    bg.setOutlineThickness(1.f);
    bg.setOutlineColor(border);
    t.draw(bg);

    sf::RectangleShape corner({10.f, 2.f});
    corner.setFillColor(border);
    corner.setPosition({r.position.x, r.position.y});
    t.draw(corner);
    corner.setPosition({r.position.x + r.size.x - 10.f, r.position.y});
    t.draw(corner);
    corner.setPosition({r.position.x, r.position.y + r.size.y - 2.f});
    t.draw(corner);
    corner.setPosition({r.position.x + r.size.x - 10.f, r.position.y + r.size.y - 2.f});
    t.draw(corner);
}

void button(sf::RenderTarget& t, const sf::Font& f, sf::FloatRect r, const std::string& label,
            bool selected, bool enabled) {
    sf::Color border = selected ? sf::Color(190, 60, 48) : sf::Color(78, 70, 62);
    sf::Color fill = enabled ? sf::Color(24, 23, 26, 238) : sf::Color(17, 17, 18, 225);
    if (selected && enabled) fill = sf::Color(38, 27, 26, 245);
    panel(t, r, fill, border);
    if (selected && enabled) {
        sf::RectangleShape accent({4.f, r.size.y - 10.f});
        accent.setPosition({r.position.x + 6.f, r.position.y + 5.f});
        accent.setFillColor(sf::Color(200, 65, 50));
        t.draw(accent);
    }
    sf::Color tc = enabled ? (selected ? sf::Color(255, 238, 215) : sf::Color(212, 205, 192))
                           : sf::Color(92, 90, 88);
    txt(t, f, label, 12, tc, {r.position.x + r.size.x * 0.5f, r.position.y + r.size.y * 0.5f},
        1, sf::Color(0, 0, 0, 120), 2.f);
}

void groundQuad(sf::RenderTarget& t, const sf::Texture& tex, sf::Vector2f camPos) {
    const float tw = std::max(1.f, float(tex.getSize().x));
    const float th = std::max(1.f, float(tex.getSize().y));
    sf::VertexArray va(sf::PrimitiveType::TriangleStrip, 4);
    va[0].position = {0.f, 0.f};
    va[0].texCoords = {camPos.x / tw, camPos.y / th};
    va[1].position = {VW, 0.f};
    va[1].texCoords = {(camPos.x + VW) / tw, camPos.y / th};
    va[2].position = {0.f, VH};
    va[2].texCoords = {camPos.x / tw, (camPos.y + VH) / th};
    va[3].position = {VW, VH};
    va[3].texCoords = {(camPos.x + VW) / tw, (camPos.y + VH) / th};
    sf::RenderStates rs;
    rs.texture = &tex;
    t.draw(va, rs);
}

void shadow(sf::RenderTarget& t, sf::Vector2f pos, float w, float h, unsigned char a = 110) {
    sf::CircleShape c(1.f, 18);
    c.setScale({w, h});
    c.setPosition(pos);
    c.setFillColor(sf::Color(0, 0, 0, a));
    t.draw(c);
}

} // namespace

void Game::render() {
    if (!rtReady) return;
    rt.clear(sf::Color(10, 11, 12));

    if (state == State::Menu) {
        drawMenu(rt);
    } else if (state == State::Settings) {
        if (settingsReturn == State::Paused) {
            drawWorld(rt);
            drawHUD(rt);
        } else {
            drawMenuBackground(rt);
        }
        sf::RectangleShape ov({VW, VH});
        ov.setFillColor(sf::Color(0, 0, 0, 150));
        rt.draw(ov);
        drawSettings(rt);
    } else if (state == State::Playing) {
        drawWorld(rt);
        drawHUD(rt);
        drawCrosshair(rt);
    } else if (state == State::Paused) {
        drawWorld(rt);
        drawHUD(rt);
        drawPause(rt);
    } else if (state == State::GameOver) {
        drawWorld(rt);
        drawHUD(rt);
        drawGameOver(rt);
    }

    if (state == State::Playing || state == State::Paused || state == State::GameOver) {
        if (hurtFlash > 0.f) {
            sf::RectangleShape red({VW, VH});
            red.setFillColor(sf::Color(120, 8, 8,
                                       static_cast<std::uint8_t>(std::min(1.f, hurtFlash) * 82.f)));
            rt.draw(red);
        }
        if (player.hp > 0.f && player.hp <= 30.f && state != State::GameOver) {
            float pulse = 0.5f + 0.5f * std::sin(time * 6.f);
            sf::RectangleShape red({VW, VH});
            red.setFillColor(sf::Color(110, 0, 0, static_cast<std::uint8_t>(26.f * pulse)));
            rt.draw(red);
        }
    }

    if (cfg.brightness < 100) {
        sf::RectangleShape dark({VW, VH});
        float a = float(100 - cfg.brightness) * 1.55f;
        dark.setFillColor(sf::Color(0, 0, 0, static_cast<std::uint8_t>(std::clamp(a, 0.f, 158.f))));
        rt.draw(dark);
    }

    rt.display();

    sf::Vector2u ws = win.getSize();
    win.clear(sf::Color(4, 4, 5));
    if (ws.x > 0 && ws.y > 0) {
        float s = std::min(float(ws.x) / VW, float(ws.y) / VH);
        sf::Sprite frame(rt.getTexture());
        frame.setScale({s, s});
        frame.setPosition({std::floor((float(ws.x) - VW * s) * 0.5f),
                           std::floor((float(ws.y) - VH * s) * 0.5f)});
        win.draw(frame);
    }
    win.display();
}

void Game::drawVignette(sf::RenderTarget& t) {
    sf::Sprite v(A.vignette);
    v.setScale({VW / 240.f, VH / 135.f});
    t.draw(v);
}

void Game::drawGround(sf::RenderTarget& t) {
    groundQuad(t, A.ground, cam);
}

void Game::drawMenuBackground(sf::RenderTarget& t) {
    groundQuad(t, A.ground, {time * 9.f + 120.f, time * 5.f + 80.f});

    sf::RectangleShape tint({VW, VH});
    tint.setFillColor(sf::Color(8, 10, 12, 112));
    t.draw(tint);

    sf::CircleShape moon(46.f, 40);
    moon.setPosition({760.f, 46.f});
    moon.setFillColor(sf::Color(168, 165, 145, 22));
    t.draw(moon);
    sf::CircleShape moon2(30.f, 40);
    moon2.setPosition({776.f, 62.f});
    moon2.setFillColor(sf::Color(190, 185, 160, 14));
    t.draw(moon2);

    if (!A.trees.empty()) {
        sf::Vector2f treeOrigin{float(A.trees[0].getSize().x) * 0.5f,
                                float(A.trees[0].getSize().y) - 1.f};
        sf::Sprite tree1(A.trees[0]);
        tree1.setOrigin(treeOrigin);
        tree1.setPosition({125.f, 565.f});
        tree1.setScale({3.2f, 3.2f});
        tree1.setColor(sf::Color(76, 72, 62, 235));
        tree1.setRotation(sf::degrees(std::sin(time * 0.5f) * 0.8f));
        t.draw(tree1);

        sf::Sprite tree2(A.trees[0]);
        tree2.setOrigin(treeOrigin);
        tree2.setPosition({862.f, 570.f});
        tree2.setScale({-3.6f, 3.6f});
        tree2.setColor(sf::Color(62, 59, 52, 230));
        tree2.setRotation(sf::degrees(std::sin(time * 0.44f + 2.f) * 0.7f));
        t.draw(tree2);
    }

    if (A.zOk) {
        int frame = int(time * 7.f) % 7;
        sf::Sprite z1(A.zframes[1][frame]);
        z1.setOrigin({80.f, 149.f});
        z1.setPosition({234.f + std::sin(time * 0.6f) * 7.f, 545.f});
        z1.setScale({1.55f, 1.55f});
        z1.setColor(sf::Color(43, 53, 43, 220));
        t.draw(z1);

        int frame2 = int(time * 5.f + 3.f) % 7;
        sf::Sprite z2(A.zframes[1][frame2]);
        z2.setOrigin({80.f, 149.f});
        z2.setScale({-1.35f, 1.35f});
        z2.setPosition({817.f + std::sin(time * 0.5f + 1.f) * 6.f, 533.f});
        z2.setColor(sf::Color(38, 46, 38, 200));
        t.draw(z2);
    }

    for (int i = 0; i < 7; ++i) {
        float x = float((i * 173 + 40) % 1000) + std::sin(time * 0.18f + i) * 30.f - 20.f;
        float y = float((i * 97 + 300) % 560) + std::cos(time * 0.15f + i * 2.f) * 12.f;
        sf::CircleShape fog(90.f, 24);
        fog.setScale({1.8f, 0.7f});
        fog.setPosition({x - 160.f, y - 60.f});
        fog.setFillColor(sf::Color(120, 126, 112, 7));
        t.draw(fog);
    }

    for (int i = 0; i < 22; ++i) {
        float x = float((i * 131 + 60) % 960);
        float y = 540.f - std::fmod(time * (7.f + i % 5) + i * 41.f, 620.f);
        sf::CircleShape ember(1.2f, 5);
        ember.setPosition({x, y});
        ember.setFillColor(sf::Color(190, 80, 45, static_cast<std::uint8_t>(25 + (i * 7) % 40)));
        t.draw(ember);
    }
    drawVignette(t);
}

void Game::drawMenu(sf::RenderTarget& t) {
    drawMenuBackground(t);

    txt(t, A.font, "ULTIMA", 34, sf::Color(196, 56, 45), {480.f, 82.f}, 1,
        sf::Color(8, 6, 6, 230), 5.f, 1.4f);
    txt(t, A.font, "HORDA", 46, sf::Color(226, 72, 55), {480.f, 128.f}, 1,
        sf::Color(8, 6, 6, 240), 5.f, 1.6f);
    txt(t, A.font, "SUPERVIVENCIA INFINITA", 9, sf::Color(150, 148, 138), {480.f, 170.f}, 1);

    sf::RectangleShape line({300.f, 1.f});
    line.setFillColor(sf::Color(120, 55, 45));
    line.setPosition({330.f, 192.f});
    t.draw(line);

    static const char* labels[4] = {"CONTINUAR", "NUEVA PARTIDA", "AJUSTES", "SALIR"};
    for (int i = 0; i < 4; ++i) {
        bool enabled = (i != 0) || lastSave.valid;
        button(t, A.font, menuBtnRect(i), labels[i], menuSel == i, enabled);
    }

    if (lastSave.valid) {
        std::string s = "PARTIDA GUARDADA: " + std::to_string(lastSave.score) +
                        " PTS - HORDA " + std::to_string(lastSave.wave);
        txt(t, A.font, s, 7, sf::Color(130, 160, 130), {480.f, 438.f}, 1);
    } else {
        txt(t, A.font, "SIN PARTIDA GUARDADA", 7, sf::Color(110, 104, 96), {480.f, 438.f}, 1);
    }

    txt(t, A.font, "WASD/FLECHAS MOVER   RATON APUNTAR", 7, sf::Color(150, 143, 130),
        {480.f, 486.f}, 1);
    txt(t, A.font, "CLICK IZQUIERDO DISPARAR   R RECARGA   ESC PAUSA",
        7, sf::Color(135, 130, 120), {480.f, 502.f}, 1);
    txt(t, A.font, "F10 RESOLUCION   F11 PANTALLA COMPLETA", 6, sf::Color(92, 88, 82),
        {480.f, 522.f}, 1);
    txt(t, A.font, "MEJOR " + std::to_string(cfg.best), 8, sf::Color(170, 150, 110),
        {936.f, 22.f}, 2);
    txt(t, A.font, "v1.0", 6, sf::Color(80, 78, 72), {936.f, 520.f}, 2);
}

void Game::drawSettings(sf::RenderTarget& t) {
    panel(t, {{250.f, 100.f}, {460.f, 340.f}}, sf::Color(20, 20, 22, 242),
          sf::Color(120, 72, 58));
    txt(t, A.font, "AJUSTES", 20, sf::Color(230, 215, 190), {480.f, 130.f}, 1);
    txt(t, A.font, "MUSICA, EFECTOS Y BRILLO", 7, sf::Color(130, 124, 112), {480.f, 153.f}, 1);

    static const char* labels[3] = {"MUSICA", "EFECTOS", "BRILLO"};
    int vals[3] = {cfg.musicVol, cfg.sfxVol, cfg.brightness};
    for (int i = 0; i < 3; ++i) {
        sf::FloatRect r = sliderRect(i);
        txt(t, A.font, labels[i], 10, setSel == i ? sf::Color(245, 225, 195)
                                                  : sf::Color(185, 178, 165),
            {290.f, r.position.y + 7.f});
        sf::RectangleShape bg(r.size);
        bg.setPosition(r.position);
        bg.setFillColor(sf::Color(10, 10, 11, 240));
        bg.setOutlineThickness(1.f);
        bg.setOutlineColor(setSel == i ? sf::Color(180, 75, 55) : sf::Color(75, 68, 60));
        t.draw(bg);

        sf::RectangleShape fill({r.size.x * float(vals[i]) / 100.f, r.size.y - 4.f});
        fill.setPosition({r.position.x + 2.f, r.position.y + 2.f});
        fill.setFillColor(i == 0 ? sf::Color(160, 115, 65)
                                 : (i == 1 ? sf::Color(145, 135, 100)
                                           : sf::Color(130, 125, 110)));
        t.draw(fill);

        sf::RectangleShape knob({7.f, 20.f});
        knob.setPosition({r.position.x + r.size.x * float(vals[i]) / 100.f - 3.5f,
                          r.position.y - 3.f});
        knob.setFillColor(setSel == i ? sf::Color(230, 200, 150) : sf::Color(175, 165, 145));
        knob.setOutlineThickness(1.f);
        knob.setOutlineColor(sf::Color(20, 18, 15));
        t.draw(knob);

        txt(t, A.font, std::to_string(vals[i]) + "%", 9, sf::Color(205, 195, 175),
            {r.position.x + r.size.x + 10.f, r.position.y + 7.f});
    }

    button(t, A.font, settingsBackRect(), "VOLVER", setSel == 3, true);
    txt(t, A.font, "FLECHAS IZQ/DER O CLICK PARA AJUSTAR", 7,
        sf::Color(120, 115, 105), {480.f, 410.f}, 1);
}

void Game::drawPause(sf::RenderTarget& t) {
    sf::RectangleShape ov({VW, VH});
    ov.setFillColor(sf::Color(0, 0, 0, 158));
    t.draw(ov);

    panel(t, {{330.f, 160.f}, {300.f, 260.f}}, sf::Color(18, 18, 20, 240),
          sf::Color(120, 72, 58));
    txt(t, A.font, "PAUSA", 26, sf::Color(230, 215, 190), {480.f, 196.f}, 1);
    static const char* labels[3] = {"REANUDAR", "AJUSTES", "GUARDAR Y SALIR"};
    for (int i = 0; i < 3; ++i)
        button(t, A.font, pauseBtnRect(i), labels[i], pauseSel == i, true);
    txt(t, A.font, "PARTIDA GUARDADA", 7, sf::Color(130, 150, 125), {480.f, 398.f}, 1);
    txt(t, A.font, "ESC PARA CONTINUAR", 7, sf::Color(105, 100, 92), {480.f, 468.f}, 1);
}

void Game::drawGameOver(sf::RenderTarget& t) {
    float k = std::min(1.f, gameOverT * 1.6f);
    sf::RectangleShape ov({VW, VH});
    ov.setFillColor(sf::Color(10, 0, 0, static_cast<std::uint8_t>(190.f * k)));
    t.draw(ov);

    panel(t, {{250.f, 90.f}, {460.f, 380.f}}, sf::Color(20, 14, 14, 240),
          sf::Color(140, 50, 40));

    txt(t, A.font, "HAS CAIDO", 30, sf::Color(205, 55, 45), {480.f, 140.f}, 1,
        sf::Color(0, 0, 0, 220), 4.f);
    txt(t, A.font, "LA HORDA TE HA ALCANZADO", 8, sf::Color(150, 120, 110), {480.f, 174.f}, 1);

    txt(t, A.font, "PUNTUACION", 8, sf::Color(145, 138, 125), {480.f, 214.f}, 1);
    txt(t, A.font, std::to_string(score), 24, sf::Color(235, 205, 140), {480.f, 238.f}, 1);

    int mins = int(runTime) / 60;
    int secs = int(runTime) % 60;
    char tb[32];
    std::snprintf(tb, sizeof(tb), "%02d:%02d", mins, secs);
    txt(t, A.font, "HORDA " + std::to_string(waveNo) + "   TIEMPO " + tb, 9,
        sf::Color(190, 180, 165), {480.f, 282.f}, 1);
    txt(t, A.font, "MEJOR PUNTUACION " + std::to_string(cfg.best), 9,
        sf::Color(160, 150, 120), {480.f, 308.f}, 1);

    bool active = gameOverT > 0.6f;
    button(t, A.font, overBtnRect(0), "REINTENTAR (R)", overSel == 0, active);
    button(t, A.font, overBtnRect(1), "MENU PRINCIPAL", overSel == 1, active);
    txt(t, A.font, "R REINTENTAR   ESC MENU", 7, sf::Color(135, 110, 100), {480.f, 500.f}, 1);
}

void Game::drawWorld(sf::RenderTarget& t) {
    drawGround(t);

    sf::Sprite light(A.light);
    light.setOrigin({64.f, 64.f});
    light.setPosition({player.pos.x - cam.x, player.pos.y - cam.y - 8.f});
    light.setScale({3.2f, 3.2f});
    t.draw(light, sf::BlendAdd);

    for (const auto& [key, chunk] : chunks) {
        (void)key;
        for (const auto& dc : chunk.decals) {
            sf::Vector2f sp = dc.pos - cam;
            if (sp.x < -60.f || sp.x > VW + 60.f || sp.y < -60.f || sp.y > VH + 60.f) continue;
            if (dc.type == 0) {
                sf::CircleShape rock(4.f * dc.scale, 6);
                rock.setOrigin({4.f * dc.scale, 4.f * dc.scale});
                rock.setPosition(sp);
                rock.setRotation(sf::degrees(dc.rot));
                rock.setFillColor(sf::Color(55, 54, 49, 170));
                rock.setOutlineThickness(1.f);
                rock.setOutlineColor(sf::Color(15, 15, 13, 160));
                t.draw(rock);
            } else if (dc.type == 1) {
                sf::RectangleShape bone({9.f * dc.scale, 1.6f});
                bone.setOrigin(bone.getSize() * 0.5f);
                bone.setPosition(sp);
                bone.setRotation(sf::degrees(dc.rot));
                bone.setFillColor(sf::Color(145, 140, 118, 70));
                t.draw(bone);
                bone.setRotation(sf::degrees(dc.rot + 55.f));
                bone.setSize({7.f * dc.scale, 1.4f});
                bone.setOrigin(bone.getSize() * 0.5f);
                t.draw(bone);
            } else {
                sf::RectangleShape grass({1.4f, 8.f * dc.scale});
                grass.setOrigin({0.7f, 8.f * dc.scale});
                grass.setPosition(sp);
                for (int i = 0; i < 3; ++i) {
                    grass.setRotation(sf::degrees(dc.rot + i * 17.f - 17.f));
                    grass.setFillColor(sf::Color(53, 64, 43, 125));
                    t.draw(grass);
                }
            }
        }
        for (const auto& mk : chunk.medkits) {
            if (collected.count({chunk.cx, chunk.cy, mk.index})) continue;
            sf::Vector2f sp = mk.pos - cam;
            if (sp.x < -40.f || sp.x > VW + 40.f || sp.y < -40.f || sp.y > VH + 40.f) continue;

            float pulse = 0.5f + 0.5f * std::sin(time * 3.f + mk.pos.x * 0.01f);
            sf::CircleShape glow(18.f);
            glow.setOrigin({18.f, 18.f});
            glow.setPosition({sp.x, sp.y - 6.f});
            glow.setScale({1.f, 0.55f});
            glow.setFillColor(sf::Color(120, 210, 130, static_cast<std::uint8_t>(22.f + 18.f * pulse)));
            t.draw(glow);

            shadow(t, {sp.x, sp.y + 4.f}, 14.f, 4.5f, 90);
            sf::RectangleShape box({24.f, 17.f});
            box.setOrigin({12.f, 8.5f});
            box.setPosition({sp.x, sp.y - 7.f - std::sin(time * 2.f + mk.pos.y) * 2.f});
            box.setFillColor(sf::Color(208, 210, 200));
            box.setOutlineThickness(1.5f);
            box.setOutlineColor(sf::Color(25, 28, 24));
            t.draw(box);
            sf::RectangleShape cross1({12.f, 4.f});
            cross1.setOrigin({6.f, 2.f});
            cross1.setPosition(box.getPosition());
            cross1.setFillColor(sf::Color(180, 40, 38));
            t.draw(cross1);
            sf::RectangleShape cross2({4.f, 11.f});
            cross2.setOrigin({2.f, 5.5f});
            cross2.setPosition(box.getPosition());
            cross2.setFillColor(sf::Color(180, 40, 38));
            t.draw(cross2);
        }
        for (const auto& wp : chunk.weapons) {
            if (collectedWeapons.count({chunk.cx, chunk.cy, wp.index})) continue;
            sf::Vector2f sp = wp.pos - cam;
            if (sp.x < -50.f || sp.x > VW + 50.f || sp.y < -50.f || sp.y > VH + 50.f) continue;

            float pulse = 0.5f + 0.5f * std::sin(time * 3.f + wp.pos.x * 0.01f);
            sf::CircleShape glow(20.f);
            glow.setOrigin({20.f, 20.f});
            glow.setPosition({sp.x, sp.y - 6.f});
            glow.setScale({1.f, 0.55f});
            glow.setFillColor(sf::Color(235, 185, 70, static_cast<std::uint8_t>(24.f + 20.f * pulse)));
            t.draw(glow);

            shadow(t, {sp.x, sp.y + 4.f}, 16.f, 5.f, 90);
            sf::Vector2f c{sp.x, sp.y - 8.f - std::sin(time * 2.f + wp.pos.y) * 2.f};
            auto part = [&](sf::Vector2f off, sf::Vector2f sz, sf::Color col, float rot = 0.f) {
                sf::RectangleShape r(sz);
                r.setOrigin(sz * 0.5f);
                r.setPosition(c + off);
                r.setRotation(sf::degrees(rot));
                r.setFillColor(col);
                r.setOutlineThickness(1.1f);
                r.setOutlineColor(sf::Color(18, 17, 14));
                t.draw(r);
            };
            part({-14.f, 1.5f}, {10.f, 5.f}, sf::Color(86, 60, 36), -8.f);
            part({-2.f, 0.f}, {20.f, 6.5f}, sf::Color(54, 57, 53));
            part({12.f, -1.f}, {14.f, 3.2f}, sf::Color(72, 75, 70));
            part({19.5f, -1.f}, {2.6f, 3.8f}, sf::Color(34, 35, 33));
            part({2.f, 7.f}, {6.f, 10.f}, sf::Color(64, 63, 48), -10.f);
            part({-9.f, 6.f}, {4.f, 7.f}, sf::Color(58, 45, 30), 18.f);
            part({-3.f, -4.6f}, {8.f, 2.f}, sf::Color(46, 48, 45));
        }
    }

    for (const auto& s : splats) {
        sf::Vector2f sp = s.pos - cam;
        if (sp.x < -40.f || sp.x > VW + 40.f || sp.y < -40.f || sp.y > VH + 40.f) continue;
        float a = std::clamp(s.life / s.maxLife, 0.f, 1.f);
        sf::CircleShape c(1.f, 14);
        c.setScale({s.radius, s.radius * 0.55f});
        c.setPosition(sp);
        c.setFillColor(sf::Color(70, 10, 12, static_cast<std::uint8_t>(120.f * a)));
        t.draw(c);
    }

    struct Item {
        float y;
        int kind;
        const void* a;
        const void* b;
    };
    static std::vector<Item> items;
    items.clear();
    for (const auto& [key, chunk] : chunks) {
        (void)key;
        for (const auto& tr : chunk.trees) {
            sf::Vector2f sp = tr.pos - cam;
            if (sp.x < -160.f || sp.x > VW + 160.f || sp.y < -240.f || sp.y > VH + 40.f) continue;
            items.push_back({tr.pos.y, 0, &tr, nullptr});
        }
        for (const auto& b : chunk.barriers) {
            sf::Vector2f sp{b.rect.position.x + b.rect.size.x * 0.5f - cam.x,
                            b.rect.position.y + b.rect.size.y * 0.5f - cam.y};
            if (sp.x < -100.f || sp.x > VW + 100.f || sp.y < -100.f || sp.y > VH + 100.f) continue;
            items.push_back({b.rect.position.y + b.rect.size.y, 1, &b, nullptr});
        }
    }
    for (const auto& z : zombies) {
        sf::Vector2f sp = z.pos - cam;
        if (sp.x < -160.f || sp.x > VW + 160.f || sp.y < -180.f || sp.y > VH + 80.f) continue;
        items.push_back({z.pos.y, 2, &z, nullptr});
    }
    bool drawHero = (state != State::GameOver && player.hp > 0.f);
    if (drawHero) items.push_back({player.pos.y, 3, nullptr, nullptr});
    std::sort(items.begin(), items.end(), [](const Item& x, const Item& y) { return x.y < y.y; });

    for (const auto& it : items) {
        if (it.kind == 0) {
            if (A.trees.empty()) continue;
            const Tree& tr = *static_cast<const Tree*>(it.a);
            sf::Vector2f sp = tr.pos - cam;
            shadow(t, sp, 22.f * tr.scale, 7.5f * tr.scale, 80);
            const sf::Texture& treeTex = A.trees[size_t(tr.variant) % A.trees.size()];
            sf::Vector2f treeOrigin{float(treeTex.getSize().x) * 0.5f,
                                    float(treeTex.getSize().y) - 1.f};
            sf::Sprite s(treeTex);
            s.setOrigin(treeOrigin);
            s.setPosition({std::round(sp.x), std::round(sp.y)});
            s.setScale({tr.scale * (tr.flip ? -1.f : 1.f), tr.scale});
            s.setRotation(sf::degrees(std::sin(time * 0.7f + tr.phase) * 1.1f));
            t.draw(s);
        } else if (it.kind == 1) {
            const Barrier& b = *static_cast<const Barrier*>(it.a);
            sf::Vector2f center{b.rect.position.x + b.rect.size.x * 0.5f - cam.x,
                                b.rect.position.y + b.rect.size.y * 0.5f - cam.y};
            shadow(t, {center.x, center.y + b.rect.size.y * 0.28f},
                   b.rect.size.x * 0.46f, 8.f, 85);
            sf::Sprite s(A.barricade);
            sf::Vector2f texSize = {float(A.barricade.getSize().x), float(A.barricade.getSize().y)};
            s.setOrigin(texSize * 0.5f);
            s.setPosition(center);
            sf::Vector2f scale;
            if (b.vertical) {
                s.setRotation(sf::degrees(90.f));
                scale = {b.rect.size.y / texSize.x, b.rect.size.x / texSize.y};
            } else {
                scale = {b.rect.size.x / texSize.x, b.rect.size.y / texSize.y};
            }
            s.setScale(scale);
            t.draw(s);
        } else if (it.kind == 2) {
            drawZombieSprite(t, *static_cast<const Zombie*>(it.a));
        } else {
            drawPlayerCharacter(t);
        }
    }

    for (const auto& z : zombies) {
        if (z.dying) continue;
        if (!(z.hp < z.maxHp) && z.type != ZType::Tank) continue;
        sf::Vector2f sp = z.pos - cam;
        float w = 38.f * z.scale;
        float y = sp.y - 108.f * z.scale;
        sf::RectangleShape bg({w, 4.f});
        bg.setPosition({sp.x - w * 0.5f, y});
        bg.setFillColor(sf::Color(8, 8, 8, 190));
        t.draw(bg);
        float p = std::clamp(z.hp / z.maxHp, 0.f, 1.f);
        sf::RectangleShape fill({w * p, 4.f});
        fill.setPosition({sp.x - w * 0.5f, y});
        fill.setFillColor(z.type == ZType::Tank ? sf::Color(200, 120, 60)
                                                 : sf::Color(170, 45, 40));
        t.draw(fill);
    }

    for (const auto& tr : tracers) {
        float a = std::clamp(tr.life / tr.maxLife, 0.f, 1.f);
        sf::VertexArray line(sf::PrimitiveType::Lines, 2);
        line[0].position = tr.a - cam;
        line[0].color = sf::Color(255, 225, 160, static_cast<std::uint8_t>(200.f * a));
        line[1].position = tr.b - cam;
        line[1].color = sf::Color(255, 190, 90, static_cast<std::uint8_t>(30.f * a));
        t.draw(line, sf::BlendAdd);
    }

    for (const auto& p : particles) {
        sf::Vector2f sp = p.pos - cam;
        if (sp.x < -30.f || sp.x > VW + 30.f || sp.y < -30.f || sp.y > VH + 30.f) continue;
        float a = std::clamp(p.life / p.maxLife, 0.f, 1.f);
        sf::Color col = p.color;
        col.a = static_cast<std::uint8_t>(float(col.a) * a);

        if (p.kind == 3) {
            sf::RectangleShape shell({3.f, 1.6f});
            shell.setOrigin({1.5f, 0.8f});
            shell.setPosition(sp);
            shell.setRotation(sf::degrees(float(int(p.pos.x * 3.f) % 360)));
            shell.setFillColor(col);
            t.draw(shell);
        } else {
            sf::CircleShape c(p.size, 6);
            c.setOrigin({p.size, p.size});
            c.setPosition(sp);
            c.setFillColor(col);
            if (p.kind == 1) t.draw(c, sf::BlendAdd);
            else t.draw(c);
        }
    }

    drawVignette(t);

    for (const auto& f : floaters) {
        float a = std::clamp(f.life / f.maxLife, 0.f, 1.f);
        sf::Color col = f.color;
        col.a = static_cast<std::uint8_t>(255.f * std::min(1.f, a * 1.6f));
        txt(t, A.font, f.text, 8, col, {f.pos.x - cam.x, f.pos.y - cam.y}, 1,
            sf::Color(0, 0, 0, 180), 2.f);
    }
}

void Game::drawZombieSprite(sf::RenderTarget& t, const Zombie& z) {
    sf::Vector2f sp = z.pos - cam;
    shadow(t, sp, 20.f * z.scale, 7.f * z.scale, 105);

    int anim = 1, frame = 0;
    if (z.dying) {
        anim = 5;
        frame = std::clamp(int(z.deathTime / 0.12f), 0, 4);
    } else if (z.hurtFlash > 0.f) {
        anim = 4;
        frame = std::clamp(int((0.12f - z.hurtFlash) / 0.04f), 0, 2);
    } else if (z.attackAnim > 0.f) {
        anim = 3;
        frame = std::clamp(int((0.45f - z.attackAnim) / 0.1125f), 0, 3);
    } else if (z.speed > 100.f) {
        anim = 2;
        frame = int(z.animTime / 0.055f) % 7;
    } else {
        anim = 1;
        frame = int(z.animTime / 0.10f) % 7;
    }
    const auto& frames = A.zframes[size_t(anim)];
    if (frames.empty()) return;
    frame %= int(frames.size());

    sf::Sprite s(frames[size_t(frame)]);
    s.setOrigin({80.f, 149.f});
    float flip = (player.pos.x < z.pos.x) ? 1.f : -1.f;
    s.setScale({z.scale * flip, z.scale});
    s.setPosition({std::round(sp.x), std::round(sp.y)});

    sf::Color tint = z.tint;
    if (z.hurtFlash > 0.f) tint = sf::Color(255, 150, 140);
    if (z.dying && z.deathTime > 5.f) {
        float a = std::clamp(1.f - (z.deathTime - 5.f) / 1.5f, 0.f, 1.f);
        tint.a = static_cast<std::uint8_t>(255.f * a);
    }
    s.setColor(tint);
    t.draw(s);
}

void Game::drawPlayerCharacter(sf::RenderTarget& t) {
    sf::Vector2f sp = player.pos - cam;
    float bob = std::sin(player.walkPhase) * 0.7f;
    sf::Vector2f base{std::round(sp.x), std::round(sp.y + bob)};
    shadow(t, sp, 17.f, 6.f, 120);

    sf::Transform T;
    T.translate(base);
    T.rotate(sf::degrees(player.aimAngle));
    sf::RenderStates rs;
    rs.transform = T;

    auto box = [&](sf::Vector2f c, sf::Vector2f sz, sf::Color fill, float rot = 0.f) {
        sf::RectangleShape r(sz);
        r.setOrigin(sz * 0.5f);
        r.setPosition(c);
        r.setRotation(sf::degrees(rot));
        r.setFillColor(fill);
        r.setOutlineThickness(1.2f);
        r.setOutlineColor(sf::Color(12, 12, 10));
        t.draw(r, rs);
    };
    auto seg = [&](sf::Vector2f a, sf::Vector2f b, float w, sf::Color fill) {
        sf::Vector2f d = b - a;
        float l = vlen(d);
        sf::RectangleShape r({l, w});
        r.setOrigin({0.f, w * 0.5f});
        r.setPosition(a);
        r.setRotation(sf::degrees(angleDeg(d)));
        r.setFillColor(fill);
        r.setOutlineThickness(1.f);
        r.setOutlineColor(sf::Color(15, 14, 11));
        t.draw(r, rs);
    };
    auto circ = [&](sf::Vector2f c, float rad, sf::Color fill) {
        sf::CircleShape s(rad, 14);
        s.setOrigin({rad, rad});
        s.setPosition(c);
        s.setFillColor(fill);
        s.setOutlineThickness(1.2f);
        s.setOutlineColor(sf::Color(12, 12, 10));
        t.draw(s, rs);
    };

    float swing = std::sin(player.walkPhase) * 3.5f;
    box({-6.f + swing, -6.f}, {10.f, 5.5f}, sf::Color(48, 43, 34));
    box({-6.f - swing, 6.f}, {10.f, 5.5f}, sf::Color(41, 37, 30));

    circ({0.f, 0.f}, 10.5f, sf::Color(63, 73, 52));
    box({-1.5f, 0.f}, {13.f, 15.f}, sf::Color(39, 46, 34));
    box({-8.f, 0.f}, {6.f, 11.f}, sf::Color(52, 58, 42));

    float recoil = player.recoil * 2.2f;
    float gx = -recoil;
    bool mg = player.mgTime > 0.f;
    sf::Vector2f grip{mg ? 11.f + gx : 11.f - recoil, 4.f};
    sf::Vector2f fore{mg ? 27.f + gx : 21.f - recoil, 4.5f};
    seg({0.f, -7.f}, grip, 3.2f, sf::Color(105, 96, 80));
    seg({0.f, 7.f}, fore, 3.2f, sf::Color(100, 91, 76));

    if (mg) {
        box({3.f + gx, 4.5f}, {15.f, 5.f}, sf::Color(92, 65, 38));
        box({14.f + gx, 4.f}, {22.f, 6.f}, sf::Color(43, 45, 42));
        box({34.f + gx, 3.8f}, {16.f, 3.4f}, sf::Color(55, 57, 54));
        box({44.f + gx, 3.8f}, {2.f, 4.2f}, sf::Color(28, 29, 27));
        box({18.f + gx, 0.5f}, {12.f, 2.f}, sf::Color(35, 36, 34));
        box({21.f + gx, 10.5f}, {10.f, 9.f}, sf::Color(64, 63, 48), 8.f);
        box({12.f + gx, 8.f}, {4.f, 7.f}, sf::Color(52, 42, 30), 20.f);
        box({31.f + gx, 7.5f}, {4.f, 5.f}, sf::Color(40, 42, 39), -8.f);

        circ({12.f + gx, 4.1f}, 2.8f, sf::Color(148, 130, 104));
        circ({27.f + gx, 4.3f}, 2.6f, sf::Color(148, 130, 104));
    } else {
        box({4.f + gx, 4.f}, {15.f, 4.2f}, sf::Color(92, 65, 38));
        box({16.f + gx, 4.f}, {16.f, 4.4f}, sf::Color(43, 45, 42));
        box({27.f + gx, 4.f}, {11.f, 2.6f}, sf::Color(55, 57, 54));
        box({35.5f + gx, 4.f}, {3.f, 3.2f}, sf::Color(28, 29, 27));
        box({24.f + gx, 4.1f}, {9.f, 3.4f}, sf::Color(110, 76, 42));
        box({30.f + gx, 2.2f}, {1.6f, 3.4f}, sf::Color(35, 36, 34));
        box({17.5f + gx, 8.f}, {4.6f, 7.5f}, sf::Color(40, 42, 39), 22.f);
        box({11.f + gx, 7.5f}, {3.8f, 6.f}, sf::Color(52, 42, 30), 24.f);

        circ({12.f + gx, 3.7f}, 2.8f, sf::Color(148, 130, 104));
        circ({23.f + gx, 4.4f}, 2.6f, sf::Color(148, 130, 104));
    }

    circ({4.f, 0.f}, 6.6f, sf::Color(47, 53, 40));
    circ({6.5f, 0.f}, 3.4f, sf::Color(151, 133, 106));
    box({3.5f, 0.f}, {2.f, 10.f}, sf::Color(28, 32, 25));

    if (player.muzzle > 0.f) {
        float m = player.muzzle;
        sf::Vector2f mp{(mg ? 46.f : 38.f) + gx, 4.f};
        float fr = mg ? 7.f : 6.f;
        sf::CircleShape flash(fr * m, 6);
        flash.setOrigin({fr * m, fr * m});
        flash.setPosition(mp);
        flash.setFillColor(sf::Color(255, 220, 130, static_cast<std::uint8_t>(220.f * m)));
        t.draw(flash, rs);
        sf::CircleShape glow((fr + 5.f) * m, 10);
        glow.setOrigin({(fr + 5.f) * m, (fr + 5.f) * m});
        glow.setPosition(mp);
        glow.setFillColor(sf::Color(255, 160, 60, static_cast<std::uint8_t>(80.f * m)));
        sf::RenderStates add = rs;
        add.blendMode = sf::BlendAdd;
        t.draw(glow, add);
    }
}

void Game::drawHUD(sf::RenderTarget& t) {
    sf::FloatRect hpPanel{{14.f, 12.f}, {300.f, 56.f}};
    panel(t, hpPanel, sf::Color(10, 10, 11, 190), sf::Color(80, 67, 58));
    txt(t, A.font, "VIDA", 7, sf::Color(200, 185, 160), {24.f, 22.f});

    int hp = int(std::ceil(player.hp));
    if (player.hp > 100.f)
        txt(t, A.font, "+" + std::to_string(hp - 100), 7, sf::Color(120, 220, 130), {24.f, 34.f});
    txt(t, A.font, std::to_string(hp), 10, sf::Color(240, 225, 200), {300.f, 22.f}, 2);

    sf::RectangleShape barBg({266.f, 12.f});
    barBg.setPosition({24.f, 46.f});
    barBg.setFillColor(sf::Color(6, 6, 6, 220));
    barBg.setOutlineThickness(1.f);
    barBg.setOutlineColor(sf::Color(70, 58, 50));
    t.draw(barBg);

    float hpFrac = std::clamp(player.hp / 200.f, 0.f, 1.f);
    sf::RectangleShape hpFill({264.f * hpFrac, 8.f});
    hpFill.setPosition({25.f, 48.f});
    sf::Color hc = player.hp > 100.f ? sf::Color(95, 180, 85)
                                     : (player.hp <= 30.f ? sf::Color(190, 55, 35)
                                                          : sf::Color(165, 45, 40));
    hpFill.setFillColor(hc);
    t.draw(hpFill);

    sf::RectangleShape marker({1.f, 12.f});
    marker.setPosition({24.f + 266.f * 0.5f, 46.f});
    marker.setFillColor(sf::Color(200, 190, 170, 120));
    t.draw(marker);

    // puntuacion / horda
    panel(t, {{370.f, 10.f}, {220.f, 68.f}}, sf::Color(10, 10, 11, 175), sf::Color(70, 60, 52));
    txt(t, A.font, "PUNTOS", 6, sf::Color(150, 140, 125), {480.f, 20.f}, 1);
    txt(t, A.font, std::to_string(score), 17, sf::Color(235, 205, 140), {480.f, 38.f}, 1);
    std::string waveLine = waveActive ? ("HORDA " + std::to_string(waveNo))
                                      : ("HORDA " + std::to_string(waveNo + 1) + " EN " +
                                         std::to_string(std::max(1, int(std::ceil(intermission)))));
    txt(t, A.font, waveLine, 7, sf::Color(190, 130, 110), {480.f, 64.f}, 1);

    // municion
    sf::FloatRect ammoPanel{{686.f, 446.f}, {260.f, 82.f}};
    bool mg = player.mgTime > 0.f;
    panel(t, ammoPanel, sf::Color(10, 10, 11, 190),
          mg ? sf::Color(150, 112, 55) : sf::Color(80, 67, 58));

    if (mg) {
        txt(t, A.font, "AMETRALLADORA", 7, sf::Color(240, 198, 100), {700.f, 458.f});
        txt(t, A.font, "MUNICION INFINITA", 6, sf::Color(150, 132, 102), {700.f, 472.f});
        char tb[32];
        std::snprintf(tb, sizeof(tb), "%.1fs", player.mgTime);
        txt(t, A.font, tb, 11, sf::Color(255, 225, 150), {932.f, 462.f}, 2);

        for (int i = 0; i < MAG_SIZE; ++i) {
            sf::RectangleShape bullet({5.f, 11.f});
            bullet.setPosition({702.f + i * 9.f, 490.f});
            bullet.setFillColor(sf::Color(235, 195, 95));
            bullet.setOutlineThickness(1.f);
            bullet.setOutlineColor(sf::Color(140, 100, 40));
            t.draw(bullet);
        }

        float p = std::clamp(player.mgTime / MG_DURATION, 0.f, 1.f);
        sf::RectangleShape rb({226.f, 7.f});
        rb.setPosition({703.f, 512.f});
        rb.setFillColor(sf::Color(10, 10, 10, 220));
        t.draw(rb);
        sf::RectangleShape rf({226.f * p, 7.f});
        rf.setPosition({703.f, 512.f});
        rf.setFillColor(sf::Color(235, 180, 70));
        t.draw(rf);
    } else {
        txt(t, A.font, "AK-47", 7, sf::Color(170, 150, 120), {700.f, 458.f});
        txt(t, A.font, "MUNICION", 6, sf::Color(130, 122, 110), {700.f, 472.f});
        txt(t, A.font, std::to_string(player.mag) + "/" + std::to_string(MAG_SIZE), 12,
            player.reload > 0.f ? sf::Color(190, 140, 70) : sf::Color(235, 220, 195),
            {932.f, 462.f}, 2);

        for (int i = 0; i < MAG_SIZE; ++i) {
            sf::RectangleShape bullet({5.f, 11.f});
            bullet.setPosition({702.f + i * 9.f, 490.f});
            bool have = i < player.mag;
            bullet.setFillColor(have ? sf::Color(220, 185, 100) : sf::Color(55, 52, 46));
            if (have) bullet.setOutlineThickness(1.f), bullet.setOutlineColor(sf::Color(120, 90, 40));
            t.draw(bullet);
        }

        if (player.reload > 0.f) {
            float p = 1.f - player.reload / RELOAD_TIME;
            sf::RectangleShape rb({226.f, 7.f});
            rb.setPosition({703.f, 512.f});
            rb.setFillColor(sf::Color(10, 10, 10, 220));
            t.draw(rb);
            sf::RectangleShape rf({226.f * p, 7.f});
            rf.setPosition({703.f, 512.f});
            rf.setFillColor(sf::Color(200, 135, 55));
            t.draw(rf);
            char buf[48];
            std::snprintf(buf, sizeof(buf), "RECARGANDO %.1f", player.reload);
            txt(t, A.font, buf, 6, sf::Color(220, 180, 120), {816.f, 505.f}, 1);
        }
    }

    txt(t, A.font, "WASD/FLECHAS MOVER   RATON APUNTAR",
        7, sf::Color(165, 158, 146), {20.f, 510.f});
    txt(t, A.font, "CLICK DISPARAR   R RECARGAR   ESC PAUSA",
        7, sf::Color(145, 140, 130), {20.f, 524.f});

    if (waveActive) {
        int alive = int(std::count_if(zombies.begin(), zombies.end(),
                                      [](const Zombie& z) { return !z.dying; }));
        txt(t, A.font, "ENEMIGOS " + std::to_string(alive + pendingSpawn), 7,
            sf::Color(170, 120, 105), {932.f, 26.f}, 2);
    } else if (state == State::Playing) {
        txt(t, A.font, "PREPARATE", 7, sf::Color(150, 130, 115), {932.f, 26.f}, 2);
    }

    if (bannerT > 0.f && !banner.empty()) {
        float a = std::clamp(bannerT / std::min(0.6f, bannerMax), 0.f, 1.f);
        sf::Color col = bannerCol;
        col.a = static_cast<std::uint8_t>(255.f * a);
        txt(t, A.font, banner, 22, col, {480.f, 170.f}, 1, sf::Color(0, 0, 0, 200), 4.f);
    }
}

void Game::drawCrosshair(sf::RenderTarget& t) {
    sf::Vector2f m{std::round(mouseV.x), std::round(mouseV.y)};
    sf::Color c(235, 228, 210, 210);
    sf::Color dark(0, 0, 0, 130);

    sf::CircleShape outer(9.f, 24);
    outer.setOrigin({9.f, 9.f});
    outer.setPosition(m);
    outer.setFillColor(sf::Color::Transparent);
    outer.setOutlineThickness(1.2f);
    outer.setOutlineColor(c);
    t.draw(outer);

    sf::CircleShape dot(1.5f, 8);
    dot.setOrigin({1.5f, 1.5f});
    dot.setPosition(m);
    dot.setFillColor(sf::Color(220, 80, 60));
    t.draw(dot);

    for (int i = 0; i < 4; ++i) {
        float ang = float(i) * 90.f;
        sf::Vector2f d = vrot({1.f, 0.f}, ang);
        sf::Vector2f a = m + d * 12.f;
        sf::Vector2f b = m + d * 18.f;
        sf::VertexArray line(sf::PrimitiveType::Lines, 2);
        line[0].position = a;
        line[0].color = dark;
        line[1].position = b;
        line[1].color = dark;
        t.draw(line);
        line[0].position = a;
        line[0].color = c;
        line[1].position = b;
        line[1].color = c;
        t.draw(line);
    }
}
