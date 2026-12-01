#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

using namespace geode::prelude;

struct Obs {
    float cx;
    CCRect r;
    GameObjectType t;
};

static bool isRing(GameObjectType t) {
    return t == GameObjectType::YellowJumpRing ||
           t == GameObjectType::PinkJumpRing ||
           t == GameObjectType::RedJumpRing ||
           t == GameObjectType::GravityRing ||
           t == GameObjectType::GreenRing;
}

class $modify(AutoPlayLayer, PlayLayer) {
    struct Fields {
        std::vector<Obs> obs;
        bool built = false;
        bool pressed = false;
        float lastX = 0.f;
        float lastY = 0.f;
        float cooldown = 0.f;
    };

    void buildCache() {
        auto& f = *m_fields;
        f.obs.clear();
        CCObject* o;
        CCARRAY_FOREACH(m_objects, o) {
            auto g = static_cast<GameObject*>(o);
            auto t = g->m_objectType;
            if (t == GameObjectType::Hazard || t == GameObjectType::Solid || isRing(t)) {
                CCRect r = g->getObjectRect();
                f.obs.push_back({r.origin.x + r.size.width / 2.f, r, t});
            }
        }
        std::sort(f.obs.begin(), f.obs.end(),
                  [](const Obs& a, const Obs& b) { return a.cx < b.cx; });
        f.built = true;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (Mod::get()->getSettingValue<std::string>("mode") != "auto") return;

        auto p = m_player1;
        if (!p || p->m_isDead || dt <= 0.f) return;

        auto& f = *m_fields;
        if (!f.built) {
            if (m_objects && m_objects->count() > 0) buildCache();
            else return;
        }

        float px = p->getPositionX();
        float py = p->getPositionY();

        // Level resetlendiyse durumu sifirla
        if (px < f.lastX - 50.f) {
            if (f.pressed) this->releaseButton(1, true);
            f.pressed = false;
            f.cooldown = 0.f;
            f.lastY = py;
        }
        float vy = (py - f.lastY) / dt;
        f.lastY = py;
        f.lastX = px;
        f.cooldown -= dt;

        float half = 15.f * (p->m_vehicleSize > 0.f ? p->m_vehicleSize : 1.f);
        float spd = std::max(0.5f, (float)p->m_playerSpeed) * 311.58f;
        float lead = spd * (float)Mod::get()->getSettingValue<double>("jump-lead");

        auto lo = std::lower_bound(f.obs.begin(), f.obs.end(), px - 120.f,
            [](const Obs& o, float v) { return o.cx < v; });

        // Oyuncuya gore [a,b] x araliginda, [ymin,ymax] y araliginda engel var mi
        auto hit = [&](float a, float b, float ymin, float ymax, bool haz, bool sol) {
            for (auto it = lo; it != f.obs.end() && it->cx < px + b + 60.f; ++it) {
                bool isH = it->t == GameObjectType::Hazard;
                bool isS = it->t == GameObjectType::Solid;
                if (!((haz && isH) || (sol && isS))) continue;
                float x0 = it->r.origin.x - px;
                float x1 = x0 + it->r.size.width;
                float y0 = it->r.origin.y;
                float y1 = y0 + it->r.size.height;
                if (x1 < a || x0 > b) continue;
                if (y1 < ymin || y0 > ymax) continue;
                return true;
            }
            return false;
        };

        bool ship = p->m_isShip, wave = p->m_isDart, ufo = p->m_isBird;
        bool ball = p->m_isBall, spider = p->m_isSpider, swing = p->m_isSwing;
        bool upside = p->m_isUpsideDown;

        bool want = false;
        bool tap = false;
        bool holdMode = true;

        if (ship || wave || ufo || swing) {
            // Onumuzdeki en yakin bos koridoru bul
            float look = spd * 0.45f;
            auto blocked = [&](float yc) {
                return hit(-half, look, yc - half - 4.f, yc + half + 4.f, true, true);
            };
            float target = py;
            if (blocked(py)) {
                for (int k = 1; k <= 10; k++) {
                    if (!blocked(py + k * 15.f)) { target = py + k * 15.f; break; }
                    if (!blocked(py - k * 15.f)) { target = py - k * 15.f; break; }
                }
            }
            float pred = py + vy * 0.10f;
            bool dirUp = pred < target;
            float err = std::abs(target - pred);

            if (ship || wave) {
                want = (dirUp == !upside);
            } else if (ufo) {
                holdMode = false;
                tap = (dirUp == !upside) && err > 6.f;
            } else {
                holdMode = false;
                bool movingUp = vy > 0.f;
                tap = (dirUp != movingUp) && err > 6.f;
            }
        } else if (ball || spider) {
            holdMode = false;
            bool need = hit(-half, lead + half, py - half - 2.f, py + half + 2.f, true, false) ||
                        hit(half - 2.f, lead + half, py - half + 6.f, py + half - 6.f, false, true);
            tap = need && p->m_isOnGround;
        } else {
            // Kup ve robot
            bool need = hit(-half, lead + half, py - half - 2.f, py + half + 2.f, true, false);
            bool wall = hit(half - 2.f, lead + half, py - half + 6.f, py + half - 6.f, false, true);
            bool ring = false;
            for (auto it = lo; it != f.obs.end() && it->cx < px + 60.f; ++it) {
                if (!isRing(it->t)) continue;
                float dx = it->cx - px;
                float cy = it->r.origin.y + it->r.size.height / 2.f;
                if (std::abs(dx) < 14.f && std::abs(cy - py) < 45.f &&
                    hit(-half, 200.f, py - 60.f, py + 80.f, true, false)) {
                    ring = true;
                    break;
                }
            }
            want = need || wall || ring;
        }

        if (holdMode) {
            if (want && !f.pressed) { this->pushButton(1, true); f.pressed = true; }
            else if (!want && f.pressed) { this->releaseButton(1, true); f.pressed = false; }
        } else {
            if (f.pressed) {
                this->releaseButton(1, true);
                f.pressed = false;
            } else if (tap && f.cooldown <= 0.f) {
                this->pushButton(1, true);
                f.pressed = true;
                f.cooldown = ufo ? 0.12f : (ball || spider ? 0.25f : 0.15f);
            }
        }
    }
};
