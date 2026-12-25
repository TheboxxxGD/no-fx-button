#include <Geode/Geode.hpp>
#include <Geode/modify/LevelSettingsLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

class $modify(NoFxSettingsLayer, LevelSettingsLayer) {
    struct Fields {
        LevelEditorLayer* editor = nullptr;
    };

    bool init(LevelSettingsObject* object, LevelEditorLayer* editor) {
        if (!LevelSettingsLayer::init(object, editor)) return false;
        if (!editor || !m_buttonMenu) return true;
        m_fields->editor = editor;

        auto button = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("No FX All"),
            this,
            menu_selector(NoFxSettingsLayer::onNoFx)
        );
        button->setScale(.6f);
        button->m_baseScale = .6f;

        // bottom right corner of the screen
        auto win = CCDirector::get()->getWinSize();
        button->setPosition(m_buttonMenu->convertToNodeSpace({ win.width - 50.f, 22.f }));
        m_buttonMenu->addChild(button);
        return true;
    }

    void onNoFx(CCObject*) {
        auto editor = m_fields->editor;
        createQuickPopup(
            "No FX All",
            "Turn on No Glow, No Audio Scale and No Particles for <cy>every object</c>? This can't be undone.",
            "Cancel", "Apply",
            [editor](auto, bool apply) {
                if (!apply) return;
                int count = 0;
                for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
                    obj->m_hasNoGlow = true;
                    obj->m_hasNoAudioScale = true;
                    obj->m_hasNoParticles = true;
                    ++count;
                }
                Notification::create(
                    fmt::format("Updated {} objects. Save and reopen the level.", count),
                    NotificationIcon::Success
                )->show();
            }
        );
    }
};

// height of each gamemode's zone in editor units (30 = 1 block), 0 = no walls
static float zoneHeight(int id) {
    switch (id) {
        case 13: case 111: case 660: case 1933: return 300.f; // ship, ufo, wave, swing
        case 47: return 240.f;   // ball
        case 1331: return 270.f; // spider
        default: return 0.f;
    }
}

static bool isGamemodePortal(int id) {
    return zoneHeight(id) > 0.f || id == 12 || id == 745; // also cube, robot
}

class ZoneLines : public CCDrawNode {
public:
    LevelEditorLayer* m_editor = nullptr;
    std::vector<Ref<GameObject>> m_portals;

    static ZoneLines* create(LevelEditorLayer* editor) {
        auto node = new ZoneLines();
        if (node->init()) {
            node->autorelease();
            node->m_editor = editor;
            node->schedule(schedule_selector(ZoneLines::redraw), .1f);
            return node;
        }
        delete node;
        return nullptr;
    }

    bool has(GameObject* obj) {
        for (auto& p : m_portals) if (p.data() == obj) return true;
        return false;
    }

    void toggle(GameObject* obj) {
        for (auto it = m_portals.begin(); it != m_portals.end(); ++it) {
            if (it->data() == obj) {
                m_portals.erase(it);
                redraw(0.f);
                return;
            }
        }
        m_portals.push_back(obj);
        redraw(0.f);
    }

    ccColor4F color() {
        if (Mod::get()->getSettingValue<bool>("rainbow")) {
            float t = CCDirector::get()->getTotalFrames() / 30.f;
            return {
                .5f + .5f * std::sin(t),
                .5f + .5f * std::sin(t + 2.094f),
                .5f + .5f * std::sin(t + 4.189f),
                1.f
            };
        }
        auto c = Mod::get()->getSettingValue<ccColor3B>("line-color");
        return { c.r / 255.f, c.g / 255.f, c.b / 255.f, 1.f };
    }

    void redraw(float) {
        this->clear();
        if (m_portals.empty()) return;
        auto col = color();
        for (auto& portal : m_portals) {
            if (!m_editor->m_objects->containsObject(portal.data())) continue; // deleted
            float height = zoneHeight(portal->m_objectID);
            if (height <= 0.f) continue;
            auto pos = portal->getPosition();

            // zone snaps to the block grid and can't go below the ground (y = 90)
            float bottom = std::max(90.f, std::floor((pos.y - height / 2.f) / 30.f) * 30.f);

            // lines run until the next gamemode portal
            float end = 0.f;
            float furthest = pos.x + 600.f;
            for (auto obj : CCArrayExt<GameObject*>(m_editor->m_objects)) {
                float x = obj->getPositionX();
                furthest = std::max(furthest, x);
                if (x > pos.x && isGamemodePortal(obj->m_objectID) && (end == 0.f || x < end)) end = x;
            }
            if (end == 0.f) end = furthest;

            this->drawSegment({ pos.x, bottom }, { end, bottom }, 1.f, col);
            this->drawSegment({ pos.x, bottom + height }, { end, bottom + height }, 1.f, col);
        }
    }
};

class $modify(ZoneEditorLayer, LevelEditorLayer) {
    struct Fields {
        ZoneLines* lines = nullptr;
    };

    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;
        m_fields->lines = ZoneLines::create(this);
        if (m_fields->lines) m_objectLayer->addChild(m_fields->lines, 10000);
        return true;
    }
};

class $modify(ZoneEditorUI, EditorUI) {
    struct Fields {
        Ref<GameObject> portal;
    };

    void editObjectSpecial(int type) {
        auto selected = m_selectedObject;
        auto scene = CCScene::get();
        int before = scene->getChildrenCount();

        EditorUI::editObjectSpecial(type);

        if (!selected || zoneHeight(selected->m_objectID) <= 0.f) return;
        auto children = scene->getChildren();
        for (int i = before; i < scene->getChildrenCount(); ++i) {
            auto popup = typeinfo_cast<FLAlertLayer*>(children->objectAtIndex(i));
            if (!popup || !popup->m_buttonMenu) continue;
            m_fields->portal = selected;
            auto win = CCDirector::get()->getWinSize();
            auto menu = popup->m_buttonMenu;

            auto show = CCMenuItemSpriteExtra::create(
                ButtonSprite::create("Show Zone Lines"), this,
                menu_selector(ZoneEditorUI::onZoneLines)
            );
            show->setScale(.55f);
            show->m_baseScale = .55f;
            show->setPosition(menu->convertToNodeSpace({ win.width - 70.f, 22.f }));
            menu->addChild(show);

            auto pick = CCMenuItemSpriteExtra::create(
                ButtonSprite::create("Color"), this,
                menu_selector(ZoneEditorUI::onColor)
            );
            pick->setScale(.55f);
            pick->m_baseScale = .55f;
            pick->setPosition(menu->convertToNodeSpace({ 40.f, 22.f }));
            menu->addChild(pick);
            break;
        }
    }

    void onZoneLines(CCObject*) {
        auto editor = static_cast<ZoneEditorLayer*>(m_editorLayer);
        auto lines = editor->m_fields->lines;
        if (!lines || !m_fields->portal) return;
        lines->toggle(m_fields->portal);
        Notification::create(
            lines->has(m_fields->portal) ? "Zone lines on" : "Zone lines off",
            NotificationIcon::Success
        )->show();
    }

    void onColor(CCObject*) {
        openSettingsPopup(Mod::get());
    }
};
