#pragma once
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace IPNQuestie
{
constexpr std::string_view Prefix = "NQIP1";
constexpr std::size_t TokenLength = 24;
constexpr std::uint32_t MaxRequest = 2147483647u;
constexpr std::uint32_t MaxRewardMask = (1u << 18) - 1;
constexpr std::uint32_t MaxCompoundMask = (1u << 20) - 1;

inline bool Reserved(std::string_view wire)
{
    return wire == Prefix || (wire.size() > Prefix.size() &&
        wire.substr(0, Prefix.size()) == Prefix && wire[Prefix.size()] == '\t');
}

inline bool ValidToken(std::string_view token)
{
    if (token.size() != TokenLength) return false;
    for (char c : token)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}

inline std::optional<std::uint32_t> RequestNumber(std::string_view text)
{
    if (text.empty() || text.size() > 10 || text.front() == '0') return std::nullopt;
    std::uint32_t n = 0;
    for (char c : text)
    {
        if (c < '0' || c > '9') return std::nullopt;
        auto digit = static_cast<std::uint32_t>(c - '0');
        if (n > (MaxRequest - digit) / 10) return std::nullopt;
        n = n * 10 + digit;
    }
    return n;
}

struct Request
{
    std::string token;
    std::uint32_t number;
    bool rewards = false;
    bool compound = false;
};

inline std::optional<Request> ParseRequest(std::string_view wire)
{
    constexpr std::string_view basic = "NQIP1\tQ\t", extended = "NQIP1\tQ2\t", compoundHead = "NQIP1\tQ3\t";
    bool compound = wire.substr(0, compoundHead.size()) == compoundHead;
    bool rewards = compound || wire.substr(0, extended.size()) == extended;
    auto head = compound ? compoundHead : (rewards ? extended : basic);
    if (wire.size() > 64 || wire.substr(0, head.size()) != head) return std::nullopt;
    wire.remove_prefix(head.size());
    auto split = wire.find('\t');
    if (split == std::string_view::npos) return std::nullopt;
    auto token = wire.substr(0, split);
    auto number = RequestNumber(wire.substr(split + 1));
    if (!ValidToken(token) || !number) return std::nullopt;
    return Request{std::string(token), *number, rewards, compound};
}

inline bool ValidName(std::string_view name)
{
    if (name.empty() || name.size() > 48) return false;
    for (unsigned char c : name)
        if (c < 32 || c == 127) return false;
    return true;
}

struct State
{
    int raw, effective, limit;
    bool enabled;
    std::uint32_t rewardMask = 0;
};

inline bool SameState(State const& a, State const& b)
{
    return a.raw == b.raw && a.effective == b.effective && a.limit == b.limit && a.enabled == b.enabled && a.rewardMask == b.rewardMask;
}

inline std::optional<std::string> BuildHint(std::string_view token, std::string_view name)
{
    if (!ValidToken(token) || !ValidName(name)) return std::nullopt;
    return std::string(Prefix) + "\tH\t" + std::string(token) + "\t" + std::string(name);
}

inline std::optional<std::string> BuildReply(Request const& request, std::string_view name, State state)
{
    if (!ValidToken(request.token) || request.number == 0 || request.number > MaxRequest ||
        !ValidName(name) || state.raw < 0 || state.raw > 18 || state.effective < 0 ||
        state.effective > state.raw || state.limit < 0 || state.limit > 18 ||
        (request.compound && !request.rewards) ||
        (request.rewards && state.rewardMask > (request.compound ? MaxCompoundMask : MaxRewardMask)))
        return std::nullopt;
    auto result = std::string(Prefix) + (request.compound ? "\tR3\t" : (request.rewards ? "\tR2\t" : "\tR\t")) + std::string(request.token) + "\t" +
        std::to_string(request.number) + "\t" + std::string(name) + "\t" +
        std::to_string(state.raw) + "\t" + std::to_string(state.effective) + "\t" +
        std::to_string(state.limit) + "\t" + (state.enabled ? "1" : "0");
    if (request.rewards) result += "\t" + std::to_string(state.rewardMask);
    return result;
}

// Bounded per-character rate limit. No per-query allocation for invalid messages.
// Time supplied from a steady clock; release on logout, prune idle keys if full.
class RateGate
{
    std::mutex mutex;
    std::unordered_map<std::uint64_t, std::uint64_t> last;
    static constexpr std::size_t MaxEntries = 16384;
public:
    bool Allow(std::uint64_t key, std::uint64_t now)
    {
        if (!key) return false;
        std::lock_guard<std::mutex> lock(mutex);
        auto it = last.find(key);
        if (it != last.end())
        {
            if (now < it->second || now - it->second < 2) return false;
            it->second = now;
            return true;
        }
        if (last.size() >= MaxEntries)
        {
            for (auto p = last.begin(); p != last.end();)
                if (now >= p->second && now - p->second >= 120) p = last.erase(p);
                else ++p;
            if (last.size() >= MaxEntries) return false;
        }
        last.emplace(key, now);
        return true;
    }
    void Forget(std::uint64_t key)
    {
        std::lock_guard<std::mutex> lock(mutex);
        last.erase(key);
    }
};
}
