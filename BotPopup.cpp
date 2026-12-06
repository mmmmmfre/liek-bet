#include "BotPopup.hpp"

bool BotPopup::setup(int itemID, LikeType type, int special) {
    m_itemID = itemID;
    m_likeType = type;
    m_special = special;

    this->setTitle("Like Bot");
    auto winSize = m_mainLayer->getContentSize();

    // Info label
    std::string typeStr;
    switch (type) {
        case LikeType::Level: typeStr = "Level"; break;
        case LikeType::LevelComment: typeStr = "Comment"; break;
        case LikeType::AccountComment: typeStr = "Account Comment"; break;
        case LikeType::List: typeStr = "List"; break;
    }

    auto infoLabel = CCLabelBMFont::create(
        fmt::format("{} ID: {}", typeStr, itemID).c_str(),
        "bigFont.fnt"
    );
    infoLabel->setScale(0.4f);
    infoLabel->setPosition({winSize.width / 2, winSize.height - 50});
    m_mainLayer->addChild(infoLabel);

    // Load accounts/proxies info
    auto bot = LikeBot::get();
    bot->loadAccounts();
    bot->loadProxies();

    auto accountsLabel = CCLabelBMFont::create(
        fmt::format("Accounts: {}  Proxies: {}",
            bot->getAccountCount(), bot->getProxyCount()).c_str(),
        "goldFont.fnt"
    );
    accountsLabel->setScale(0.45f);
    accountsLabel->setPosition({winSize.width / 2, winSize.height - 72});
    m_mainLayer->addChild(accountsLabel);

    // Desired likes label
    int desired = Mod::get()->getSettingValue<int64_t>("desired-likes");
    auto desiredLabel = CCLabelBMFont::create(
        fmt::format("Target: {} (change in mod settings)", desired).c_str(),
        "chatFont.fnt"
    );
    desiredLabel->setScale(0.65f);
    desiredLabel->setPosition({winSize.width / 2, winSize.height - 92});
    desiredLabel->setColor({200, 200, 200});
    m_mainLayer->addChild(desiredLabel);

    // Status label
    m_statusLabel = CCLabelBMFont::create("Ready", "chatFont.fnt");
    m_statusLabel->setScale(0.7f);
    m_statusLabel->setPosition({winSize.width / 2, winSize.height - 130});
    m_mainLayer->addChild(m_statusLabel);

    // Count label
    m_countLabel = CCLabelBMFont::create("0/0", "bigFont.fnt");
    m_countLabel->setScale(0.6f);
    m_countLabel->setPosition({winSize.width / 2, winSize.height - 155});
    m_countLabel->setVisible(false);
    m_mainLayer->addChild(m_countLabel);

    // Buttons menu
    auto menu = CCMenu::create();
    menu->setPosition({winSize.width / 2, 45});
    m_mainLayer->addChild(menu);

    // Like button
    auto likeSpr = CCSprite::createWithSpriteFrameName("GJ_likesIcon_001.png");
    likeSpr->setScale(0.8f);
    m_likeBtn = CCMenuItemSpriteExtra::create(
        likeSpr, this, menu_selector(BotPopup::onLike)
    );
    m_likeBtn->setPosition({-50, 0});
    menu->addChild(m_likeBtn);

    auto likeLabel = CCLabelBMFont::create("Like", "bigFont.fnt");
    likeLabel->setScale(0.35f);
    likeLabel->setPosition({-50, -22});
    menu->addChild(likeLabel);

    // Dislike button
    auto dislikeSpr = CCSprite::createWithSpriteFrameName("GJ_dislikesIcon_001.png");
    dislikeSpr->setScale(0.8f);
    m_dislikeBtn = CCMenuItemSpriteExtra::create(
        dislikeSpr, this, menu_selector(BotPopup::onDislike)
    );
    m_dislikeBtn->setPosition({50, 0});
    menu->addChild(m_dislikeBtn);

    auto dislikeLabel = CCLabelBMFont::create("Dislike", "bigFont.fnt");
    dislikeLabel->setScale(0.35f);
    dislikeLabel->setPosition({50, -22});
    menu->addChild(dislikeLabel);

    // Stop button (hidden initially)
    auto stopSpr = ButtonSprite::create("Stop", "goldFont.fnt", "GJ_button_06.png", 0.8f);
    m_stopBtn = CCMenuItemSpriteExtra::create(
        stopSpr, this, menu_selector(BotPopup::onStop)
    );
    m_stopBtn->setPosition({0, 0});
    m_stopBtn->setVisible(false);
    menu->addChild(m_stopBtn);

    return true;
}

BotPopup* BotPopup::create(int itemID, LikeType type, int special) {
    auto ret = new BotPopup();
    if (ret->initAnchored(300, 220, itemID, type, special)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

void BotPopup::onLike(CCObject*) {
    startAction(true);
}

void BotPopup::onDislike(CCObject*) {
    startAction(false);
}

void BotPopup::onStop(CCObject*) {
    LikeBot::get()->stop();
    setStatus("Stopping...");
}

void BotPopup::startAction(bool like) {
    auto bot = LikeBot::get();
    if (bot->isRunning()) {
        setStatus("Already running!");
        return;
    }

    int desired = Mod::get()->getSettingValue<int64_t>("desired-likes");

    updateUI(true);
    setStatus(like ? "Sending likes..." : "Sending dislikes...");

    // Prevent popup from being closed while running
    // (user can still stop via the Stop button)

    bot->startBot(
        m_itemID, m_likeType, like, m_special, desired,
        // Progress callback (called on main thread by the bot)
        [this, desired](int current, int total, const std::string& msg) {
            if (m_countLabel) {
                m_countLabel->setString(
                    fmt::format("{}/{}", current, total).c_str()
                );
                m_countLabel->setVisible(true);
            }
            if (m_statusLabel) {
                // Truncate message if too long
                std::string display = msg;
                if (display.size() > 50) {
                    display = display.substr(0, 47) + "...";
                }
                m_statusLabel->setString(display.c_str());
            }
        },
        // Completion callback (called on main thread by the bot)
        [this](bool success, const std::string& msg) {
            updateUI(false);
            setStatus(msg);
            if (m_countLabel) {
                m_countLabel->setColor(success ? ccColor3B{100, 255, 100} : ccColor3B{255, 100, 100});
            }
        }
    );
}

void BotPopup::updateUI(bool running) {
    m_likeBtn->setVisible(!running);
    m_dislikeBtn->setVisible(!running);
    m_stopBtn->setVisible(running);
}

void BotPopup::setStatus(const std::string& text) {
    if (m_statusLabel) {
        m_statusLabel->setString(text.c_str());
    }
}
