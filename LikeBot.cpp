#include "LikeBot.hpp"
#include <Geode/utils/web.hpp>
#include <algorithm>
#include <numeric>
#include <cstring>

// SHA-1 implementation (minimal, for GJP2 and CHK)
// We use a simple public-domain SHA-1 since Geode doesn't expose one directly
namespace {
    struct SHA1Context {
        uint32_t state[5];
        uint64_t count;
        uint8_t buffer[64];
    };

    void sha1Init(SHA1Context* ctx) {
        ctx->state[0] = 0x67452301;
        ctx->state[1] = 0xEFCDAB89;
        ctx->state[2] = 0x98BADCFE;
        ctx->state[3] = 0x10325476;
        ctx->state[4] = 0xC3D2E1F0;
        ctx->count = 0;
    }

    #define ROL(value, bits) (((value) << (bits)) | ((value) >> (32 - (bits))))

    void sha1Transform(uint32_t state[5], const uint8_t buffer[64]) {
        uint32_t a, b, c, d, e;
        uint32_t w[80];

        for (int i = 0; i < 16; i++) {
            w[i] = (uint32_t)buffer[i * 4] << 24
                 | (uint32_t)buffer[i * 4 + 1] << 16
                 | (uint32_t)buffer[i * 4 + 2] << 8
                 | (uint32_t)buffer[i * 4 + 3];
        }
        for (int i = 16; i < 80; i++) {
            w[i] = ROL(w[i-3] ^ w[i-8] ^ w[i-14] ^ w[i-16], 1);
        }

        a = state[0]; b = state[1]; c = state[2]; d = state[3]; e = state[4];

        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20)      { f = (b & c) | ((~b) & d); k = 0x5A827999; }
            else if (i < 40) { f = b ^ c ^ d;             k = 0x6ED9EBA1; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
            else              { f = b ^ c ^ d;             k = 0xCA62C1D6; }

            uint32_t temp = ROL(a, 5) + f + e + k + w[i];
            e = d; d = c; c = ROL(b, 30); b = a; a = temp;
        }

        state[0] += a; state[1] += b; state[2] += c; state[3] += d; state[4] += e;
    }

    void sha1Update(SHA1Context* ctx, const uint8_t* data, size_t len) {
        size_t i = 0;
        size_t j = (size_t)(ctx->count % 64);
        ctx->count += len;

        if (j + len >= 64) {
            size_t fill = 64 - j;
            memcpy(ctx->buffer + j, data, fill);
            sha1Transform(ctx->state, ctx->buffer);
            i = fill;
            for (; i + 63 < len; i += 64) {
                sha1Transform(ctx->state, data + i);
            }
            j = 0;
        }
        memcpy(ctx->buffer + j, data + i, len - i);
    }

    void sha1Final(SHA1Context* ctx, uint8_t digest[20]) {
        uint8_t finalcount[8];
        uint64_t bits = ctx->count * 8;
        for (int i = 7; i >= 0; i--) {
            finalcount[i] = (uint8_t)(bits & 0xFF);
            bits >>= 8;
        }
        uint8_t pad = 0x80;
        sha1Update(ctx, &pad, 1);
        while (ctx->count % 64 != 56) {
            pad = 0;
            sha1Update(ctx, &pad, 1);
        }
        sha1Update(ctx, finalcount, 8);
        for (int i = 0; i < 5; i++) {
            digest[i * 4]     = (uint8_t)(ctx->state[i] >> 24);
            digest[i * 4 + 1] = (uint8_t)(ctx->state[i] >> 16);
            digest[i * 4 + 2] = (uint8_t)(ctx->state[i] >> 8);
            digest[i * 4 + 3] = (uint8_t)(ctx->state[i]);
        }
    }

    // Base64 URL-safe encoding
    static const char b64chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

    std::string b64UrlEncode(const std::string& input) {
        std::string out;
        int val = 0, valb = -6;
        for (unsigned char c : input) {
            val = (val << 8) + c;
            valb += 8;
            while (valb >= 0) {
                out.push_back(b64chars[(val >> valb) & 0x3F]);
                valb -= 6;
            }
        }
        if (valb > -6) {
            out.push_back(b64chars[((val << 8) >> (valb + 8)) & 0x3F]);
        }
        // Match Python's urlsafe_b64encode: pad with '='
        while (out.size() % 4 != 0) out.push_back('=');
        return out;
    }
}

// Thread-local RNG
thread_local std::mt19937 LikeBot::s_rng{std::random_device{}()};

static const std::string POSSIBLE_LETTERS =
    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890";

static const std::string BASE_URL = "https://www.boomlings.com/database/";
static const std::string GJP2_SALT = "mI29fmAnxgTs";
static const std::string CHK_SALT = "ysg6pUrtjn0J";
static const std::string CHK_XOR_KEY = "58281";
static const std::string SECRET = "Wmfd2893gb7";

LikeBot* LikeBot::get() {
    static LikeBot instance;
    return &instance;
}

// ======================== Crypto ========================

std::string LikeBot::sha1Hash(const std::string& input) {
    SHA1Context ctx;
    sha1Init(&ctx);
    sha1Update(&ctx, (const uint8_t*)input.data(), input.size());
    uint8_t digest[20];
    sha1Final(&ctx, digest);

    char hex[41];
    for (int i = 0; i < 20; i++) {
        sprintf(hex + i * 2, "%02x", digest[i]);
    }
    hex[40] = '\0';
    return std::string(hex);
}

std::string LikeBot::generateGJP2(const std::string& password) {
    return sha1Hash(password + GJP2_SALT);
}

std::string LikeBot::generateRS() {
    std::string rs;
    rs.reserve(10);
    std::uniform_int_distribution<int> dist(0, (int)POSSIBLE_LETTERS.size() - 1);
    for (int i = 0; i < 10; i++) {
        rs += POSSIBLE_LETTERS[dist(s_rng)];
    }
    return rs;
}

std::string LikeBot::generateUDID() {
    std::string udid = "S15";
    std::uniform_int_distribution<int> dist(100000, 100000000);
    for (int i = 0; i < 4; i++) {
        udid += std::to_string(dist(s_rng));
    }
    return udid;
}

std::string LikeBot::xorCipher(const std::string& str, const std::string& key) {
    std::string result;
    result.reserve(str.size());
    for (size_t i = 0; i < str.size(); i++) {
        result += (char)(str[i] ^ key[i % key.size()]);
    }
    return result;
}

std::string LikeBot::base64UrlEncode(const std::string& input) {
    return b64UrlEncode(input);
}

std::string LikeBot::generateCHK(const std::vector<std::string>& values) {
    // Concatenate all values + salt
    std::string combined;
    for (auto& v : values) {
        combined += v;
    }
    combined += CHK_SALT;

    // SHA1 hash
    std::string hashed = sha1Hash(combined);

    // XOR cipher with key
    std::string xored = xorCipher(hashed, CHK_XOR_KEY);

    // Base64 URL-safe encode
    return base64UrlEncode(xored);
}

// ======================== Proxy helpers ========================

std::string LikeBot::normalizeProxy(const std::string& proxy) {
    std::string p = proxy;
    // Trim whitespace
    while (!p.empty() && (p.front() == ' ' || p.front() == '\t' || p.front() == '\r' || p.front() == '\n'))
        p.erase(p.begin());
    while (!p.empty() && (p.back() == ' ' || p.back() == '\t' || p.back() == '\r' || p.back() == '\n'))
        p.pop_back();

    // Add scheme if missing
    if (p.find("://") == std::string::npos) {
        p = "http://" + p;
    }

    // Lowercase
    std::transform(p.begin(), p.end(), p.begin(), ::tolower);
    return p;
}

std::string LikeBot::pickProxy(const std::string& accountID) {
    // Pick a proxy that hasn't been successful and hasn't been tried with this account
    std::vector<std::string> available;
    std::vector<std::string> retryable;

    for (auto& p : m_proxies) {
        std::string key = normalizeProxy(p);
        if (m_successfulProxies.count(key)) {
            continue;  // permanently retired
        }
        if (m_triedCombos.count({accountID, key})) {
            retryable.push_back(p);  // failed before, can retry later
        } else {
            available.push_back(p);  // fresh combo
        }
    }

    if (!available.empty()) {
        std::uniform_int_distribution<int> dist(0, (int)available.size() - 1);
        return available[dist(s_rng)];
    }

    // Every non-successful proxy was already tried with this account
    // Clear those combos so they become available again
    if (!retryable.empty()) {
        for (auto& p : retryable) {
            m_triedCombos.erase({accountID, normalizeProxy(p)});
        }
        std::uniform_int_distribution<int> dist(0, (int)retryable.size() - 1);
        return retryable[dist(s_rng)];
    }

    return "";  // all proxies successful, nothing left
}

// ======================== File loading ========================

bool LikeBot::parseAccountLine(const std::string& line, GDAccount& out) {
    if (line.empty()) return false;

    // Simple CSV parse (handles basic comma-separated)
    std::vector<std::string> fields;
    std::stringstream ss(line);
    std::string field;
    while (std::getline(ss, field, ',')) {
        // Trim whitespace
        while (!field.empty() && field.front() == ' ') field.erase(field.begin());
        while (!field.empty() && field.back() == ' ') field.pop_back();
        fields.push_back(field);
    }

    if (fields.size() == 2) {
        out.username = fields[0];
        out.password = fields[1];
        out.accountID = "";
        out.playerID = "";
        return !out.username.empty() && !out.password.empty();
    } else if (fields.size() >= 4) {
        out.username = fields[0];
        out.password = fields[1];
        out.accountID = fields[2];
        out.playerID = fields[3];
        return !out.username.empty() && !out.password.empty()
            && !out.accountID.empty() && !out.playerID.empty();
    }

    return false;
}

bool LikeBot::loadAccounts() {
    m_accounts.clear();

    auto path = Mod::get()->getSettingValue<std::filesystem::path>("accounts-path");
    if (path.empty()) {
        // Default: look in GD save dir
        path = dirs::getGameDir() / "accounts.txt";
    }

    std::ifstream file(path);
    if (!file.is_open()) {
        log::error("Could not open accounts file: {}", path.string());
        return false;
    }

    std::string line;
    while (std::getline(file, line)) {
        // Remove BOM if present
        if (line.size() >= 3 && (unsigned char)line[0] == 0xEF
            && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF) {
            line = line.substr(3);
        }
        // Trim
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' '))
            line.pop_back();

        GDAccount acc;
        if (parseAccountLine(line, acc)) {
            m_accounts.push_back(acc);
        }
    }

    log::info("Loaded {} accounts", m_accounts.size());
    return !m_accounts.empty();
}

bool LikeBot::loadProxies() {
    m_proxies.clear();

    auto path = Mod::get()->getSettingValue<std::filesystem::path>("proxies-path");
    if (path.empty()) {
        path = dirs::getGameDir() / "proxiesworking.txt";
    }

    std::ifstream file(path);
    if (!file.is_open()) {
        log::warn("No proxies file found at: {} (will send without proxy)", path.string());
        return true;  // proxies are optional
    }

    std::string line;
    while (std::getline(file, line)) {
        // Remove BOM
        if (line.size() >= 3 && (unsigned char)line[0] == 0xEF
            && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF) {
            line = line.substr(3);
        }
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' '))
            line.pop_back();
        if (!line.empty()) {
            m_proxies.push_back(line);
        }
    }

    log::info("Loaded {} proxies", m_proxies.size());
    return true;
}

// ======================== Bot logic ========================

bool LikeBot::sendLikeRequest(
    const GDAccount& account, int itemID, LikeType type,
    bool like, int special, const std::string& proxyUrl
) {
    std::string gjp2 = generateGJP2(account.password);
    std::string rs = generateRS();
    std::string udid = generateUDID();

    std::string specialStr = std::to_string(special);
    std::string itemIDStr = std::to_string(itemID);
    std::string likeStr = like ? "1" : "0";
    std::string typeStr = std::to_string(static_cast<int>(type));

    // Generate CHK: special, itemID, like, type, rs, accountID, udid, uuid
    std::string chk = generateCHK({
        specialStr, itemIDStr, likeStr, typeStr,
        rs, account.accountID, udid, account.playerID
    });

    // Build form body
    std::string body;
    auto addField = [&](const std::string& key, const std::string& val) {
        if (!body.empty()) body += "&";
        std::string enc;
        for (unsigned char c : val) {
            if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') enc += (char)c;
            else { char buf[4]; snprintf(buf, sizeof(buf), "%%%02X", c); enc += buf; }
        }
        body += key + "=" + enc;
    };

    addField("gameVersion", "22");
    addField("binaryVersion", "51");
    addField("dvs", "3");
    addField("gdw", "0");
    addField("itemID", itemIDStr);
    addField("accountID", account.accountID);
    addField("gjp2", gjp2);
    addField("special", specialStr);
    addField("rs", rs);
    addField("type", typeStr);
    addField("like", likeStr);
    addField("udid", udid);
    addField("uuid", account.playerID);
    addField("secret", SECRET);
    addField("chk", chk);

    // Build and send request using Geode's web API
    // We schedule the WebRequest on the main thread and wait for the result,
    // since Geode's web API is tied to the main thread's event loop.

    std::string responseBody;
    bool success = false;
    std::mutex waitMtx;
    std::condition_variable waitCv;
    bool done = false;

    int timeoutSec = static_cast<int>(Mod::get()->getSettingValue<int64_t>("request-timeout"));

    // Queue the request to run on the main thread
    Loader::get()->queueInMainThread([&, body, proxyUrl, timeoutSec]() {
        auto req = web::WebRequest();
        req.userAgent("");
        req.timeout(std::chrono::seconds(timeoutSec));
        req.header("Content-Type", "application/x-www-form-urlencoded");
        req.bodyString(body);
        req.followRedirects(false);
        req.certVerification(false);

        if (!proxyUrl.empty()) {
            web::ProxyOpts proxy;
            proxy.address = proxyUrl;
            req.proxyOpts(proxy);
        }

        auto task = req.post(BASE_URL + "likeGJItem211.php");

        // We need to keep the listener alive, so we store it in a shared_ptr
        // that the closures capture
        struct ListenerHolder {
            EventListener<web::WebTask> listener;
        };
        auto holder = std::make_shared<ListenerHolder>();

        holder->listener.bind([&, holder](web::WebTask::Event* e) {
            if (auto resp = e->getValue()) {
                std::string respBody = resp->string().unwrapOr("");
                // Trim whitespace
                while (!respBody.empty() && (respBody.back() == '\r'
                    || respBody.back() == '\n' || respBody.back() == ' '))
                    respBody.pop_back();
                while (!respBody.empty() && (respBody.front() == '\r'
                    || respBody.front() == '\n' || respBody.front() == ' '))
                    respBody.erase(respBody.begin());

                {
                    std::lock_guard lock(waitMtx);
                    responseBody = respBody;
                    success = (respBody == "1");
                    done = true;
                }
                waitCv.notify_one();
            } else if (e->isCancelled()) {
                {
                    std::lock_guard lock(waitMtx);
                    done = true;
                }
                waitCv.notify_one();
            }
        });

        holder->listener.setFilter(task);
    });

    // Wait for response with timeout
    {
        std::unique_lock lock(waitMtx);
        waitCv.wait_for(lock, std::chrono::seconds(timeoutSec + 10), [&] { return done; });
    }

    return success;
}

void LikeBot::startBot(
    int itemID, LikeType type, bool like, int special, int desiredLikes,
    std::function<void(int, int, const std::string&)> progressCallback,
    std::function<void(bool, const std::string&)> completionCallback
) {
    if (m_running) {
        completionCallback(false, "Bot is already running!");
        return;
    }

    // Reset state
    m_seenAccounts.clear();
    m_successfulProxies.clear();
    m_triedCombos.clear();
    m_likesCompleted = 0;
    m_stopRequested = false;
    m_running = true;

    // Load accounts and proxies
    if (!loadAccounts()) {
        m_running = false;
        completionCallback(false, "Failed to load accounts! Check accounts file path in settings.");
        return;
    }

    loadProxies();

    if (m_accounts.empty()) {
        m_running = false;
        completionCallback(false, "No valid accounts found!");
        return;
    }

    progressCallback(0, desiredLikes, fmt::format(
        "Starting with {} accounts, {} proxies...",
        m_accounts.size(), m_proxies.size()
    ));

    // Copy accounts for the worker
    auto accountsCopy = m_accounts;

    // Start worker thread
    std::thread([this, itemID, type, like, special, desiredLikes,
                 accounts = std::move(accountsCopy),
                 progressCb = std::move(progressCallback),
                 completionCb = std::move(completionCallback)]() mutable {
        workerThread(itemID, type, like, special, desiredLikes,
                     std::move(accounts), std::move(progressCb), std::move(completionCb));
    }).detach();
}

void LikeBot::workerThread(
    int itemID, LikeType type, bool like, int special, int desiredLikes,
    std::vector<GDAccount> accounts,
    std::function<void(int, int, const std::string&)> progressCb,
    std::function<void(bool, const std::string&)> completionCb
) {
    int completed = 0;
    int failed = 0;

    // Queue of accounts to process (accounts that fail proxy can be re-queued)
    std::deque<GDAccount> pending(accounts.begin(), accounts.end());

    while (!pending.empty() && completed < desiredLikes && !m_stopRequested) {
        GDAccount account = pending.front();
        pending.pop_front();

        // Skip if no accountID (would need lookup which we can't do easily in C++)
        if (account.accountID.empty() || account.playerID.empty()) {
            // For 2-field accounts, we'd need to call getGJUsers20 to look up IDs
            // For now, skip accounts without IDs pre-filled
            log::warn("Skipping account {} - no accountID/playerID (use 4-field format)", account.username);
            continue;
        }

        // Skip duplicate accounts
        {
            std::lock_guard lock(m_mutex);
            if (m_seenAccounts.count(account.accountID)) {
                continue;
            }
            m_seenAccounts.insert(account.accountID);
        }

        // Pick proxy
        std::string proxyUrl;
        std::string proxyKey;
        if (!m_proxies.empty()) {
            std::lock_guard lock(m_mutex);
            std::string picked = pickProxy(account.accountID);
            if (picked.empty()) {
                log::info("All proxies exhausted for account {}", account.accountID);
                continue;
            }
            proxyKey = normalizeProxy(picked);
            m_triedCombos.insert({account.accountID, proxyKey});

            // Format proxy URL
            proxyUrl = picked;
            if (proxyUrl.find("://") == std::string::npos) {
                proxyUrl = "http://" + proxyUrl;
            }
        }

        // Send the request
        bool success = sendLikeRequest(account, itemID, type, like, special, proxyUrl);

        if (success) {
            completed++;
            m_likesCompleted = completed;

            // Mark proxy as successful (never reuse)
            if (!proxyKey.empty()) {
                std::lock_guard lock(m_mutex);
                m_successfulProxies.insert(proxyKey);
            }

            // Update progress on main thread
            Loader::get()->queueInMainThread([=, &progressCb]() {
                progressCb(completed, desiredLikes, fmt::format(
                    "{}/{} {} sent (account: {})",
                    completed, desiredLikes,
                    like ? "likes" : "dislikes",
                    account.username
                ));
            });

            log::info("Like {}/{} sent via account {} {}",
                completed, desiredLikes, account.username,
                proxyUrl.empty() ? "(direct)" : "(proxy: " + proxyUrl + ")");
        } else {
            failed++;

            // If proxy failed, allow the account to be retried with a different proxy
            if (!proxyUrl.empty()) {
                std::lock_guard lock(m_mutex);
                m_seenAccounts.erase(account.accountID);
                pending.push_back(account);  // re-queue
            }

            log::warn("Like failed for account {} {}", account.username,
                proxyUrl.empty() ? "(direct)" : "(proxy: " + proxyUrl + ")");
        }

        // Small delay between requests
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    m_running = false;

    // Report completion on main thread
    bool success = completed > 0;
    std::string msg = fmt::format(
        "Done! Sent {}/{} {} ({} failed)",
        completed, desiredLikes,
        like ? "likes" : "dislikes",
        failed
    );

    Loader::get()->queueInMainThread([=, &completionCb]() {
        completionCb(success, msg);
    });
}

void LikeBot::stop() {
    m_stopRequested = true;
}
