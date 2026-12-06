#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include <string>
#include <vector>
#include <set>
#include <mutex>
#include <functional>
#include <random>
#include <thread>
#include <atomic>
#include <fstream>
#include <sstream>
#include <deque>
#include <condition_variable>
#include <chrono>
#include <memory>

using namespace geode::prelude;

// Item types for likeGJItem211
enum class LikeType {
    Level = 1,
    LevelComment = 2,
    AccountComment = 3,
    List = 4
};

// Account data parsed from accounts.txt
struct GDAccount {
    std::string username;
    std::string password;
    std::string accountID;
    std::string playerID;
};

class LikeBot {
public:
    static LikeBot* get();

    // Load accounts and proxies from files
    bool loadAccounts();
    bool loadProxies();

    // Start the bot
    void startBot(
        int itemID,
        LikeType type,
        bool like,       // true = like, false = dislike
        int special,     // usually 0 for levels, levelID for comments
        int desiredLikes,
        std::function<void(int current, int total, const std::string& msg)> progressCallback,
        std::function<void(bool success, const std::string& msg)> completionCallback
    );

    // Stop the bot
    void stop();

    // Check if running
    bool isRunning() const { return m_running; }

    // Get counts
    int getAccountCount() const { return static_cast<int>(m_accounts.size()); }
    int getProxyCount() const { return static_cast<int>(m_proxies.size()); }

private:
    LikeBot() = default;

    // Crypto helpers
    static std::string generateGJP2(const std::string& password);
    static std::string generateRS();
    static std::string generateUDID();
    static std::string generateCHK(const std::vector<std::string>& values);
    static std::string sha1Hash(const std::string& input);
    static std::string xorCipher(const std::string& str, const std::string& key);
    static std::string base64UrlEncode(const std::string& input);

    // Proxy helpers
    static std::string normalizeProxy(const std::string& proxy);
    std::string pickProxy(const std::string& accountID);

    // Worker function
    void workerThread(
        int itemID, LikeType type, bool like, int special, int desiredLikes,
        std::vector<GDAccount> accounts,
        std::function<void(int, int, const std::string&)> progressCb,
        std::function<void(bool, const std::string&)> completionCb
    );

    // Send a single like request
    bool sendLikeRequest(
        const GDAccount& account, int itemID, LikeType type,
        bool like, int special, const std::string& proxyUrl
    );

    // Parse account line
    static bool parseAccountLine(const std::string& line, GDAccount& out);

    // Data
    std::vector<GDAccount> m_accounts;
    std::vector<std::string> m_proxies;

    // Tracking sets
    std::set<std::string> m_seenAccounts;
    std::set<std::string> m_successfulProxies;  // never reuse
    std::set<std::pair<std::string, std::string>> m_triedCombos;  // (accountID, proxyKey)

    // State
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_stopRequested{false};
    std::atomic<int> m_likesCompleted{0};
    std::mutex m_mutex;

    // RNG
    static thread_local std::mt19937 s_rng;
};
