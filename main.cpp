#include <Geode/Geode.hpp>
#include <Geode/modify/CommentCell.hpp>
#include <Geode/modify/InfoLayer.hpp>
#include <Geode/modify/ProfilePage.hpp>
#include "BotPopup.hpp"
#include "LikeBot.hpp"

using namespace geode::prelude;

// ======================== Comment Cells ========================
// Add a bot button to each comment cell (level comments and account comments)

class $modify(BotCommentCell, CommentCell) {
    void loadFromComment(GJComment* comment) {
        CommentCell::loadFromComment(comment);

        if (!comment) return;

        // Create a small bot button
        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        menu->setContentSize(this->getContentSize());
        this->addChild(menu, 10);

        auto spr = CCSprite::createWithSpriteFrameName("GJ_chatBtn_001.png");
        spr->setScale(0.35f);

        auto btn = CCMenuItemSpriteExtra::create(
            spr, this, menu_selector(BotCommentCell::onBotButton)
        );

        // Position at top-right of the cell
        btn->setPosition({this->getContentSize().width - 18, this->getContentSize().height - 14});
        menu->addChild(btn);

        // Store comment data as user data via node IDs
        // We'll use the comment's properties directly when clicked
        btn->setTag(comment->m_commentID);

        // Store the level ID (special field) and whether it's an account comment
        // We use node user data for this
        this->setID("bot-comment-cell"_spr);

        // Store comment info we need
        // For level comments: itemID = commentID, special = levelID, type = 2
        // For account comments: itemID = commentID, special = accountID, type = 3
    }

    void onBotButton(CCObject* sender) {
        auto btn = static_cast<CCMenuItemSpriteExtra*>(sender);
        int commentID = btn->getTag();

        // Try to get the comment from this cell
        // CommentCell stores the comment as m_comment (a GJComment*)
        auto comment = this->m_comment;
        if (!comment) return;

        int itemID = comment->m_commentID;
        int special;
        LikeType type;

        if (comment->m_accountComment) {
            // Account comment
            type = LikeType::AccountComment;
            special = comment->m_accountID;
        } else {
            // Level comment
            type = LikeType::LevelComment;
            special = comment->m_levelID;
        }

        auto popup = BotPopup::create(itemID, type, special);
        if (popup) {
            popup->show();
        }
    }
};

// ======================== Level Info Layer ========================
// Add a bot button to the level info page (for liking/disliking levels)

class $modify(BotInfoLayer, InfoLayer) {
    bool init(GJGameLevel* level, GJUserScore* score, GJLevelList* list) {
        if (!InfoLayer::init(level, score, list)) return false;

        if (!level) return true;

        // Find the existing menu or create one
        auto menu = this->getChildByID("left-side-menu");
        if (!menu) {
            // Create our own menu
            menu = CCMenu::create();
            menu->setPosition({0, 0});
            this->addChild(menu, 10);
        }

        // Create bot button
        auto spr = CircleButtonSprite::createWithSpriteFrameName(
            "GJ_chatBtn_001.png", 1.0f,
            CircleBaseColor::Green, CircleBaseSize::Small
        );
        spr->setScale(0.7f);

        auto btn = CCMenuItemSpriteExtra::create(
            spr, this, menu_selector(BotInfoLayer::onBotButton)
        );

        // Position near the like/dislike buttons
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        btn->setPosition({38, winSize.height / 2 - 60});
        static_cast<CCMenu*>(menu)->addChild(btn);

        // Store level ID
        btn->setTag(level->m_levelID);

        return true;
    }

    void onBotButton(CCObject* sender) {
        auto btn = static_cast<CCMenuItemSpriteExtra*>(sender);
        int levelID = btn->getTag();

        // For levels: itemID = levelID, special = 0, type = 1
        auto popup = BotPopup::create(levelID, LikeType::Level, 0);
        if (popup) {
            popup->show();
        }
    }
};

// ======================== Profile Page ========================
// Add bot button to profile pages for account comment liking

class $modify(BotProfilePage, ProfilePage) {
    void loadPageFromUserInfo(GJUserScore* score) {
        ProfilePage::loadPageFromUserInfo(score);

        if (!score) return;

        // We don't add per-comment buttons here (those are handled by CommentCell)
        // But we could add a general "bot all comments" button if needed
        // For now, the CommentCell hooks handle individual comment buttons
    }
};
