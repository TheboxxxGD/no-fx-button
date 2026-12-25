#include <Geode/Geode.hpp>
#include <Geode/modify/LevelSettingsLayer.hpp>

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
