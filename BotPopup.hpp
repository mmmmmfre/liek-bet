#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include "LikeBot.hpp"

using namespace geode::prelude;

class BotPopup : public Popup<int, LikeType, int> {
protected:
    int m_itemID;
    LikeType m_likeType;
    int m_special;

    CCLabelBMFont* m_statusLabel = nullptr;
    CCLabelBMFont* m_countLabel = nullptr;
    CCMenuItemSpriteExtra* m_likeBtn = nullptr;
    CCMenuItemSpriteExtra* m_dislikeBtn = nullptr;
    CCMenuItemSpriteExtra* m_stopBtn = nullptr;
    LoadingCircle* m_loadingCircle = nullptr;

    bool setup(int itemID, LikeType type, int special) override;
    void onLike(CCObject*);
    void onDislike(CCObject*);
    void onStop(CCObject*);

    void startAction(bool like);
    void updateUI(bool running);
    void setStatus(const std::string& text);

public:
    static BotPopup* create(int itemID, LikeType type, int special);
};
